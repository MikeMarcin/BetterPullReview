#include "bpr/adapters/sqlite/storage_root.hpp"
#include "bpr/app/command_line.hpp"
#include "bpr/app/github_application.hpp"
#include "bpr/app/native_filesystem_path.hpp"
#include "bpr/app/profile_desktop.hpp"
#include "bpr/qt/agent_configuration_dialogs.hpp"
#include "bpr/qt/agent_entry_dialog.hpp"
#include "bpr/qt/agent_setup_settings.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/application_menu_wording.hpp"
#include "bpr/qt/author_worktree_dialog.hpp"
#include "bpr/qt/bundled_code_font.hpp"
#include "bpr/qt/conversation_finder.hpp"
#include "bpr/qt/destructive_question.hpp"
#include "bpr/qt/device_authorization_panel.hpp"
#include "bpr/qt/diff_link_map.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/document_tab_strip.hpp"
#include "bpr/qt/epoch_comparison_control.hpp"
#include "bpr/qt/epoch_history_model.hpp"
#include "bpr/qt/github_conversation_model.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/line_details_pane.hpp"
#include "bpr/qt/local_changes_panel.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/local_draft_workflow_area.hpp"
#include "bpr/qt/nested_scroll_latch.hpp"
#include "bpr/qt/profile_data_reset_views.hpp"
#include "bpr/qt/profiles_settings_panel.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/review_draft_editor.hpp"
#include "bpr/qt/review_landing_model.hpp"
#include "bpr/qt/review_submission_editor.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/suggestion_mark.hpp"
#include "bpr/qt/tour_agent_panel.hpp"
#include "bpr/qt/tour_side_chat.hpp"
#include "bpr/qt/update_lifetime_refusal_dialog.hpp"
#include "bpr/qt/workbench_drawer.hpp"
#include "src/attended_source_identity.hpp"
#include "src/installed_resources.hpp"
#include "src/installed_runtime.hpp"
#include "src/terminal_diagnostics.hpp"
#include <QListWidget>
#include <QTabBar>
#if defined(__linux__)
	#include "src/xcb_activation_host.hpp"
#endif

#if defined(BPR_BUILD_TESTING)
	#include "bpr/application/babysitting_host.hpp"
	#include "bpr/core/local_presentation.hpp"
	#include "bpr/core/review_tour_markdown.hpp"
	#include "bpr/core/tour_head_update.hpp"
	#include "bpr/core/tour_stop_acceptance.hpp"
	#include "bpr/qt/agent_feature.hpp"
	#include "bpr/qt/agent_footer.hpp"
	#include "bpr/qt/agent_launch_panel.hpp"
	#include "bpr/qt/agent_report_view.hpp"
	#include "bpr/qt/agent_setup_view.hpp"
	#include "bpr/qt/agent_tab_view.hpp"
	#include "bpr/qt/dif_runtime.hpp"
	#include "bpr/qt/files_tree.hpp"
	#include "bpr/qt/finding_queue_view.hpp"
	#include "bpr/qt/flow_prompt_editor.hpp"
	#include "bpr/qt/home_babysitting_section.hpp"
	#include "bpr/qt/home_panel.hpp"
	#include "bpr/qt/overview_status_drawer.hpp"
	#include "bpr/qt/quiet_tool_button.hpp"
	#include "bpr/qt/side_chat_panel.hpp"
	#include "bpr/qt/suggest_change_control.hpp"
	#include "bpr/qt/workshop_candidate_line.hpp"
	#include "github_application_fixture_access.hpp"
	#include "src/discuss_busy_fixture.hpp"
	#include "src/private_review_fixture_course.hpp"
	#include "src/review_submission_fixture.hpp"
	#include "src/startup_diagnostic.hpp"
	#include "test_font_stretch.hpp"
#endif

#if defined(__APPLE__)
	// Outside the tests-enabled guard because the unguarded evidence block
	// reports the running process's bundle identity, so both configurations
	// compile a CoreFoundation call. Both also link the framework.
	#include <CoreFoundation/CoreFoundation.h>
#endif

#if defined(__APPLE__) && !defined(BPR_BUILD_TESTING)
	#include "designated_live_macos_provenance.hpp"
#endif

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QColor>
#include <QComboBox>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDialog>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QFontInfo>
#include <QIcon>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QPushButton>
#include <QScrollArea>
#include <QSize>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTemporaryDir>
#include <QTextBrowser>
#include <QTextStream>
#include <QTimer>
#include <QToolButton>
#include <QWindow>

#if defined(BPR_BUILD_TESTING)
	#include "bpr/qt/appearance_settings_panel.hpp"
	#include "bpr/qt/colour_role_list.hpp"
	#include "bpr/qt/settings_window.hpp"
	#include <QFont>
	#include <QGuiApplication>
	#include <QImage>
	#include <QItemSelectionModel>
	#include <QKeyEvent>
	#include <QListView>
	#include <QMessageBox>
	#include <QMouseEvent>
	#include <QPalette>
	#include <QPersistentModelIndex>
	#include <QPlainTextEdit>
	#include <QRegularExpression>
	#include <QScrollArea>
	#include <QScrollBar>
	#include <QSplitter>
	#include <QStyle>
	#include <QStyleHints>
	#include <QSystemTrayIcon>
	#include <QTextBlock>
	#include <QTextCursor>
	#include <QTreeView>
	#include <QWheelEvent>
#endif

#include <algorithm>
#include <array>
#include <cerrno>
#include <charconv>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <numeric>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#if defined(__APPLE__) && !defined(BPR_BUILD_TESTING)
	#include <unistd.h>
#endif

#if defined(BPR_BUILD_TESTING)
	#include <cstring>
#endif

namespace {
	/// \brief [[BPR-1334]]. Whether Line details shows the selection's line.
	[[maybe_unused]] [[nodiscard]] auto line_details_show_selection(const bpr::qt::diff_workbench& aWorkbench) -> bool
	{
		const auto& selection = aWorkbench.selection();
		if (!selection.has_value() || aWorkbench.line_details() == nullptr) {
			return false;
		}
		return std::ranges::any_of(aWorkbench.line_details()->projection().Rows, [&selection](const bpr::core::line_details_row& aRow) {
			return aRow.Side == selection->PreferredLine.Side && aRow.Line == std::optional{ selection->PreferredLine.Line };
		});
	}

	/// \brief Every option the desktop application reads ([[BPR-1437]]).
	///
	/// \details Read once by the shared reader, after QApplication has taken
	/// its own options (`-platform` and the rest). An option nothing here
	/// reads is refused at startup instead of being ignored, and a value is
	/// never another option, so `--ghes-host --new-window` names no host.
	/// Tests-only options exist only in a tests-enabled build, so a released
	/// binary carries none of their names; the attended designated-live
	/// options exist only where that path is compiled.
	constexpr auto shipped_launch_options = std::array{
		bpr::app::command_line_option{ .Name = "new-window" },
		bpr::app::command_line_option{ .Name = "bpr-profile", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "ghes-host", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "self-test" },
		bpr::app::command_line_option{ .Name = "render-evidence", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "render-evidence-collapse-files" },
		bpr::app::command_line_option{ .Name = "automated-run-budget-ms", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "device-authorization-probe" },
		bpr::app::command_line_option{ .Name = "public-preview-probe" },
		// [[BPR-1602]]. Opens the reset dialog before the profile loads.
		bpr::app::command_line_option{ .Name = "reset-profile-data" },
		// [[BPR-1602]]. Runs one named reset before the profile loads:
		// caches, settings, review-data, connections or everything; naming a destructive
		// one on the command line is its acknowledgement.
		bpr::app::command_line_option{ .Name = "reset-profile-data-scope", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "reset-profile-data-copy" },
	};
#if defined(BPR_BUILD_TESTING)
	constexpr auto testing_launch_options = std::array{
		bpr::app::command_line_option{ .Name = "github-fixture", .TakesValue = true },
		// [[BPR-1602]]. Answers the recovery dialog without a person: quit,
		// caches, everything or everything-copy.
		bpr::app::command_line_option{ .Name = "profile-recovery-answer", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "test-application-data-root", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "code-font-probe" },
		bpr::app::command_line_option{ .Name = "application-icon-probe" },
		bpr::app::command_line_option{ .Name = "network-isolation-probe" },
		bpr::app::command_line_option{ .Name = "network-denied" },
		bpr::app::command_line_option{ .Name = "device-authorization-registered-course" },
		bpr::app::command_line_option{ .Name = "device-authorization-refresh-course" },
		bpr::app::command_line_option{ .Name = "device-authorization-orphan-course" },
		bpr::app::command_line_option{ .Name = "threaded-reply-probe" },
		bpr::app::command_line_option{ .Name = "reaction-probe" },
		bpr::app::command_line_option{ .Name = "description-edit-probe" },
		bpr::app::command_line_option{ .Name = "comment-edit-probe" },
		bpr::app::command_line_option{ .Name = "reviewer-request-probe" },
		bpr::app::command_line_option{ .Name = "draft-state-probe" },
		bpr::app::command_line_option{ .Name = "attended-launch" },
		bpr::app::command_line_option{ .Name = "public-preview-enabled-course" },
		bpr::app::command_line_option{ .Name = "public-preview-ghes-course" },
		bpr::app::command_line_option{ .Name = "public-preview-history-course", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "public-preview-empty-timeline-course" },
		bpr::app::command_line_option{ .Name = "public-preview-unfetchable-first-head-course" },
		bpr::app::command_line_option{ .Name = "label-authoring-probe" },
		bpr::app::command_line_option{ .Name = "label-helper" },
		bpr::app::command_line_option{ .Name = "review-progress-push-probe", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "published-file-switch-probe" },
		bpr::app::command_line_option{ .Name = "published-file-switch-timing", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "start-review-course", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "reply-draft-course", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "feedback-response-course" },
		bpr::app::command_line_option{ .Name = "refresh-pick-course", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "draft-delete-course", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "device-authorization-browser-absent" },
		bpr::app::command_line_option{ .Name = "device-authorization-panel-absent" },
		bpr::app::command_line_option{ .Name = "epoch-fixture-root", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "epoch-fixture-phase", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "epoch-maintenance-probe", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "device-authorization-browser-probe" },
		bpr::app::command_line_option{ .Name = "composition-capability-probe" },
		bpr::app::command_line_option{ .Name = "device-authorization-panel-course" },
		bpr::app::command_line_option{ .Name = "device-authorization-ghes-course" },
		bpr::app::command_line_option{ .Name = "public-preview-historical-course" },
		bpr::app::command_line_option{ .Name = "public-preview-handle-drag-course" },
		bpr::app::command_line_option{ .Name = "public-preview-live-candidate-dry-run" },
		bpr::app::command_line_option{ .Name = "public-preview-live-candidate", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "public-preview-selection-enabled-probe" },
		bpr::app::command_line_option{ .Name = "automated-stall-probe" },
		bpr::app::command_line_option{ .Name = "native-appearance-probe" },
		bpr::app::command_line_option{ .Name = "native-appearance-cut-selection-wire" },
		bpr::app::command_line_option{ .Name = "native-notification-probe" },
		bpr::app::command_line_option{ .Name = "native-notification-attended" },
		bpr::app::command_line_option{ .Name = "native-notification-cut-request-wire" },
		bpr::app::command_line_option{ .Name = "native-notification-cut-activation-wire" },
		bpr::app::command_line_option{ .Name = "native-notification-cut-signal-observation" },
		bpr::app::command_line_option{ .Name = "diff-workbench-probe" },
		bpr::app::command_line_option{ .Name = "diff-workbench-shutdown-probe" },
		bpr::app::command_line_option{ .Name = "workbench-composition-probe" },
		bpr::app::command_line_option{ .Name = "workbench-composition-cut-selection-wire" },
		bpr::app::command_line_option{ .Name = "uiforetw-selected-diff-evidence", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "uiforetw-selected-diff-cut-selection-wire" },
		bpr::app::command_line_option{ .Name = "review-ledger-composition-probe", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "private-review-course", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "private-review-representation", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "private-review-agent", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "review-round-trip-composition-probe" },
		bpr::app::command_line_option{ .Name = "defect-composition-probe", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "private-review-lose-first-result" },
		bpr::app::command_line_option{ .Name = "appearance-gesture-probe" },
		bpr::app::command_line_option{ .Name = "overview-since-review" },
		bpr::app::command_line_option{ .Name = "review-behaviour" },
		bpr::app::command_line_option{ .Name = "saved-server" },
		bpr::app::command_line_option{ .Name = "appearance-theme-customization-probe", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "diff-evidence-appearance", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "diff-interaction-evidence", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "changed-render-evidence", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "attended-open-file", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "attended-open-pull-request" },
		bpr::app::command_line_option{ .Name = "attended-update-conflict" },
		bpr::app::command_line_option{ .Name = "attended-review-samples" },
		bpr::app::command_line_option{ .Name = "attended-author-worktree" },
		bpr::app::command_line_option{ .Name = "author-worktree-clone", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "author-clone-folder", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "author-worktree-open" },
		bpr::app::command_line_option{ .Name = "author-worktree-progress" },
		bpr::app::command_line_option{ .Name = "address-feedback-worktree", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "attended-open-on-github" },
		bpr::app::command_line_option{ .Name = "attended-open-settings" },
		bpr::app::command_line_option{ .Name = "attended-saved-prompts" },
		bpr::app::command_line_option{ .Name = "attended-preflight-look", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "attended-unknown-review-look" },
		bpr::app::command_line_option{ .Name = "attended-finish-review-look" },
		bpr::app::command_line_option{ .Name = "attended-drafts-look" },
		bpr::app::command_line_option{ .Name = "attended-local-comments-look" },
		bpr::app::command_line_option{ .Name = "attended-local-draft", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "attended-local-draft-tour" },
		bpr::app::command_line_option{ .Name = "attended-local-draft-author" },
		bpr::app::command_line_option{ .Name = "attended-local-draft-check" },
		bpr::app::command_line_option{ .Name = "attended-local-draft-edit", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "attended-local-draft-workflow", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "attended-local-draft-pull-request", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "attended-tour-look" },
		bpr::app::command_line_option{ .Name = "attended-tour-moved-look" },
		bpr::app::command_line_option{ .Name = "attended-tour-leftover-look" },
		bpr::app::command_line_option{ .Name = "attended-drawer-context-look" },
		bpr::app::command_line_option{ .Name = "attended-tour-follower-look" },
		bpr::app::command_line_option{ .Name = "attended-tour-authoring", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "attended-tour-agent-failure" },
		bpr::app::command_line_option{ .Name = "attended-tour-drafting" },
		bpr::app::command_line_option{ .Name = "attended-tour-conversation" },
		bpr::app::command_line_option{ .Name = "attended-tour-revision" },
		bpr::app::command_line_option{ .Name = "attended-tour-prompts" },
		bpr::app::command_line_option{ .Name = "attended-tour-cards" },
		bpr::app::command_line_option{ .Name = "attended-tour-chat-status" },
		bpr::app::command_line_option{ .Name = "attended-agent-picker" },
		bpr::app::command_line_option{ .Name = "attended-conversation-look" },
		bpr::app::command_line_option{ .Name = "attended-busy-discuss-look" },
		bpr::app::command_line_option{ .Name = "attended-agent-look", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "attended-session-titles", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "attended-agent-draft-first" },
		bpr::app::command_line_option{ .Name = "attended-agent-draft-all-check" },
		bpr::app::command_line_option{ .Name = "attended-agent-helpers", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "attended-repository-look" },
		bpr::app::command_line_option{ .Name = "attended-skill-home", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "attended-prompt-editor" },
		bpr::app::command_line_option{ .Name = "attended-prompt-examples" },
		bpr::app::command_line_option{ .Name = "attended-feature-blocks" },
		bpr::app::command_line_option{ .Name = "attended-queue-windows" },
		bpr::app::command_line_option{ .Name = "attended-share-look" },
		bpr::app::command_line_option{ .Name = "attended-profiles-look" },
		bpr::app::command_line_option{ .Name = "attended-launch-options-look", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "attended-launch-fix-look", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "attended-read-state" },
		bpr::app::command_line_option{ .Name = "attended-tour-stop" },
		bpr::app::command_line_option{ .Name = "attended-workshop-agent", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "attended-home-look" },
		bpr::app::command_line_option{ .Name = "attended-account-setup-look" },
		bpr::app::command_line_option{ .Name = "attended-home-rows" },
		bpr::app::command_line_option{ .Name = "attended-home-moves" },
		bpr::app::command_line_option{ .Name = "attended-home-babysitting" },
		bpr::app::command_line_option{ .Name = "attended-home-approvals" },
		bpr::app::command_line_option{ .Name = "attended-babysat-update" },
		bpr::app::command_line_option{ .Name = "fixture-read-delay-ms", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "fixture-read-fail-number", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "fixture-refresh-delay-ms", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "fixture-page-delay-ms", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "fixture-discovery-delay-ms", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "fixture-clone-delay-ms", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "fixture-refresh-script", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "label-authoring-evidence", .TakesValue = true },
		bpr::app::command_line_option{ .Name = "line-draft-course" },
		bpr::app::command_line_option{ .Name = "cancel-first-base-numbering" },
		bpr::app::command_line_option{ .Name = "stale-base-numbering" },
	};
#else
	constexpr auto attended_launch_options = std::array{
		bpr::app::command_line_option{ .Name = "initialize-or-reset-designated-live-replay-state" },
		bpr::app::command_line_option{ .Name = "attended-designated-live-approval", .TakesValue = true },
	#if defined(__APPLE__)
		bpr::app::command_line_option{ .Name = "attended-designated-live-inventory-sha256", .TakesValue = true },
	#endif
	};
#endif

	[[nodiscard]] auto launch_options() -> std::vector<bpr::app::command_line_option>
	{
		auto options = std::vector<bpr::app::command_line_option>{ shipped_launch_options.begin(), shipped_launch_options.end() };
#if defined(BPR_BUILD_TESTING)
		options.insert(options.end(), testing_launch_options.begin(), testing_launch_options.end());
#else
		options.insert(options.end(), attended_launch_options.begin(), attended_launch_options.end());
#endif
#if defined(__APPLE__)
		// [[BPR-0983]]. Read by the profile desktop when an update relaunches it.
		options.push_back({ .Name = "bpr-update-transaction", .TakesValue = true });
#endif
		return options;
	}

	/// \brief The launch options as UTF-8, kept for the whole run so the
	/// readers below may hold views of them.
	class launch_arguments
	{
	public:
		explicit launch_arguments(const bpr::app::command_line& aLine)
		{
			for (auto option = aLine.options().cbegin(); option != aLine.options().cend(); ++option) {
				Values.emplace(option.key().toStdString(), option.value().toStdString());
			}
		}

		[[nodiscard]] auto has(const std::string_view aOption) const -> bool
		{
			return Values.contains(aOption);
		}

		[[nodiscard]] auto value(const std::string_view aOption) const -> std::optional<std::string_view>
		{
			const auto found = Values.find(aOption);
			return found == Values.end() ? std::nullopt : std::optional<std::string_view>{ found->second };
		}

	private:
		std::map<std::string, std::string, std::less<>> Values;
	};

	/// \brief The two profile options are refused under the profile marker.
	[[nodiscard]] auto profile_launch_option(const QString& aOption) -> bool
	{
		return aOption == QStringLiteral("--bpr-profile") || aOption == QStringLiteral("--new-window");
	}

	struct profile_launch_arguments
	{
		bpr::core::bpr_profile_id        Profile = bpr::core::default_bpr_profile_id;
		bpr::core::profile_launch_intent Intent  = bpr::core::profile_launch_intent::activate;
	};

	[[nodiscard]] auto profile_launch_from(const launch_arguments& aLaunch) -> std::optional<profile_launch_arguments>
	{
		auto result = profile_launch_arguments{ };
		if (aLaunch.has("--new-window")) {
			result.Intent = bpr::core::profile_launch_intent::new_window;
		}
		if (const auto value = aLaunch.value("--bpr-profile"); value.has_value()) {
			auto id = std::uint64_t{ };
			if (value->empty() || !std::ranges::all_of(*value, [](char aDigit) { return aDigit >= '0' && aDigit <= '9'; })) {
				return std::nullopt;
			}
			const auto parsed = std::from_chars(value->data(), value->data() + value->size(), id);
			if (parsed.ec != std::errc{ } || parsed.ptr != value->data() + value->size() || id == 0) {
				return std::nullopt;
			}
			result.Profile = bpr::core::bpr_profile_id{ id };
		}
		return result;
	}
	using bpr::app::native_filesystem_path;

#if defined(__APPLE__) && !defined(BPR_BUILD_TESTING)
	constexpr auto designated_live_child_channel = 3;
	constexpr auto designated_live_probe_argument
		= std::string_view{ "--designated-live-preflight-probe" };
	constexpr auto designated_live_probe_acknowledgement
		= std::string_view{ "BPR_DESIGNATED_LIVE_PREFLIGHT_OK\n" };

	[[nodiscard]] auto run_designated_live_preflight_probe(
		const int argc, char** argv) noexcept -> std::optional<int>
	{
		if (argc != 2 || argv == nullptr || argv[1] == nullptr
			|| std::string_view{ argv[1] } != designated_live_probe_argument) {
			return std::nullopt;
		}
		auto challenge = std::array<char, 65>{ };
		auto received  = std::size_t{ 0U };
		while (received != challenge.size()) {
			const auto count = ::read(
				designated_live_child_channel,
				challenge.data() + received,
				challenge.size() - received);
			if (count < 0 && errno == EINTR) {
				continue;
			}
			if (count <= 0) {
				return EXIT_FAILURE;
			}
			received += static_cast<std::size_t>(count);
		}
		const auto expected = std::string{ bpr::app::attended_source_sha256 } + "\n";
		if (std::string_view{ challenge.data(), challenge.size() } != expected) {
			return EXIT_FAILURE;
		}
		auto written = std::size_t{ 0U };
		while (written != designated_live_probe_acknowledgement.size()) {
			const auto count = ::write(
				designated_live_child_channel,
				designated_live_probe_acknowledgement.data() + written,
				designated_live_probe_acknowledgement.size() - written);
			if (count < 0 && errno == EINTR) {
				continue;
			}
			if (count <= 0) {
				return EXIT_FAILURE;
			}
			written += static_cast<std::size_t>(count);
		}
		return EXIT_SUCCESS;
	}
#endif

	// Defined outside the tests-enabled guard because the evidence block that
	// prints NOTIFICATION_PERMISSION is itself unguarded: a Release build with
	// tests disabled still reports it. It lived inside the guard, so that build
	// did not compile — unnoticed, because the contract that would have caught
	// it could not fail.
	[[nodiscard]] auto notification_permission_name(
		const bpr::application::notification_permission aPermission) -> QString
	{
		switch (aPermission) {
		case bpr::application::notification_permission::not_determined:
			return QStringLiteral("not-determined");
		case bpr::application::notification_permission::granted:
			return QStringLiteral("granted");
		case bpr::application::notification_permission::platform_managed:
			return QStringLiteral("platform-managed");
		case bpr::application::notification_permission::refused:
			return QStringLiteral("refused");
		}
		return QStringLiteral("unknown");
	}

	/// \brief The bundle identifier of the running process, or why there is none.
	/// \details macOS Notification Center registers applications by bundle
	/// identity: a process without one cannot request authorization, never gains
	/// a System Settings entry, and its delivery requests go nowhere. The
	/// permission above is therefore not the whole precondition, and reporting it
	/// alone hid an entire attended course behind a plausible
	/// `not-determined` (BPR-0392). Reported rather than asserted, because the
	/// deterministic course substitutes the display boundary and so cannot
	/// notice. Unguarded for the same reason as `notification_permission_name`,
	/// and answered on every platform so a contract can match it without
	/// branching: `not-applicable` where the question does not arise.
	[[nodiscard]] auto notification_bundle_identity() -> QString
	{
#if defined(__APPLE__)
		const auto bundle = CFBundleGetMainBundle();
		if (bundle == nullptr) {
			return QStringLiteral("none");
		}
		// Non-null for an unbundled executable too - CoreFoundation synthesizes a
		// main bundle from the executable's directory - but with no identifier,
		// which is exactly the condition that cannot reach Notification Center.
		const auto identifier = CFBundleGetIdentifier(bundle);
		if (identifier == nullptr) {
			return QStringLiteral("none");
		}
		// The direct pointer is an optimization CoreFoundation may decline for
		// any internal representation, so the bounded copy is a normal path and
		// not a malformed-input fallback.
		if (const auto* const borrowed
			= CFStringGetCStringPtr(identifier, kCFStringEncodingUTF8);
			borrowed != nullptr) {
			return QString::fromUtf8(borrowed);
		}
		auto buffer = std::array<char, 512>{ };
		if (CFStringGetCString(
				identifier,
				buffer.data(),
				static_cast<CFIndex>(buffer.size()),
				kCFStringEncodingUTF8)
			== 0) {
			return QStringLiteral("none");
		}
		return QString::fromUtf8(buffer.data());
#else
		return QStringLiteral("not-applicable");
#endif
	}

	// How long an automated run may take before it stops waiting, records why,
	// and shuts itself down.
	//
	// Every harness that starts this process bounds it with a CTest `TIMEOUT`,
	// and a run killed by that timeout reports nothing at all: no stage, no
	// verdict, no evidence. The run therefore has to reach its own limit first,
	// which means the limit has to be measured in the same units the harness
	// uses. Wall clock, not ticks: a tick budget is only comparable to a
	// timeout if every tick costs what it costs on an idle machine, and under
	// load the event loop stretches exactly when the harness clock does not.
	//
	// Tests state their own budget next to their `TIMEOUT` so the two numbers
	// are read together. This default is only for a run started without one,
	// and fits inside the shortest timeout in the suite (15 s) with room left
	// for process start, shutdown, and writing evidence.
	using automated_clock = std::chrono::steady_clock;

	constexpr auto default_automated_run_budget = std::chrono::milliseconds{ 8'000 };

	[[nodiscard]] auto application_icon() -> QIcon
	{
		struct icon_resource
		{
			const char* Path;
			int         Size;
		};
		constexpr auto resources = std::array{
			icon_resource{ ":/icons/16x16/better_pull_review.png", 16 },
			icon_resource{ ":/icons/24x24/better_pull_review.png", 24 },
			icon_resource{ ":/icons/32x32/better_pull_review.png", 32 },
			icon_resource{ ":/icons/40x40/better_pull_review.png", 40 },
			icon_resource{ ":/icons/48x48/better_pull_review.png", 48 },
			icon_resource{ ":/icons/64x64/better_pull_review.png", 64 },
			icon_resource{ ":/icons/128x128/better_pull_review.png", 128 },
			icon_resource{ ":/icons/256x256/better_pull_review.png", 256 },
			icon_resource{ ":/icons/512x512/better_pull_review.png", 512 },
		};
		auto icon = QIcon{ };
		for (const auto& resource : resources) {
			icon.addFile(
				QString::fromLatin1(resource.Path),
				QSize{ resource.Size, resource.Size });
		}
		return icon;
	}

#if defined(__APPLE__) && !defined(BPR_BUILD_TESTING)
	/// \brief Whether `aExpected` is present, read before QApplication exists.
	///
	/// \details [[BPR-1437]]. Only the provenance check needs this: it must
	/// settle who launched the process before QApplication exists, so it cannot
	/// use the launch reader. Everything else reads `launch_arguments`.
	auto raw_has_argument(
		const int              aArgc,
		char* const* const     aArgv,
		const std::string_view aExpected) -> bool
	{
		return std::any_of(
			aArgv + 1,
			aArgv + aArgc,
			[aExpected](const char* const aArgument) { return std::string_view{ aArgument } == aExpected; });
	}
#endif

	/// \brief Whether this launch is an automated run that composes its own
	/// private temporary profile rather than the default application data root.
	///
	/// \details [[BPR-0820]]. An automated run (`--self-test` or
	/// `--render-evidence`) is never a person's session, so it must not compete
	/// for the interactive owner's profile lease or read and write that
	/// profile's stores. This used to hold only for a tests-disabled build; a
	/// tests-enabled self-test with no fixture composed the default root,
	/// printed `PROFILE_ALREADY_OPEN` while a person's application was open,
	/// and otherwise opened that person's profile.
	///
	/// The exceptions each name their root some other way. A tests-enabled
	/// fixture composes its own (a temporary one, or `--epoch-fixture-root`),
	/// and `--test-application-data-root` is the persistent root a restart
	/// contract chooses. A tests-disabled attended approval deliberately uses
	/// the default root, which is where its replay state lives.
	[[nodiscard]] auto automated_run_uses_private_profile(const launch_arguments& aLaunch) -> bool
	{
		if (!aLaunch.has("--self-test")
			&& !aLaunch.has("--render-evidence")) {
			return false;
		}
#if defined(BPR_BUILD_TESTING)
		return !aLaunch.has("--github-fixture")
			&& !aLaunch.has("--test-application-data-root");
#else
		return !aLaunch.has("--attended-designated-live-approval");
#endif
	}

	/// \brief Saves the evidence render, optionally with the files drawer shut.
	///
	/// \details Collapsing happens through the shipped toggle action, so the
	/// capture shows a state the product can actually be in rather than one
	/// the harness arranged behind the core's back. Requested for BPR-0414's
	/// second attended round, where the owner asked for the drawer out of the
	/// way so more source is visible.
	auto save_render_evidence(
		bpr::qt::workbench_window&             aWindow,
		const std::optional<std::string_view>& aRenderPath,
		const bool                             aCollapseFilesDrawer) -> bool
	{
		if (!aRenderPath.has_value()) {
			return true;
		}
		if (aCollapseFilesDrawer) {
			if (auto* const toggle = aWindow.files_drawer_toggle_action();
				toggle != nullptr && toggle->isChecked()) {
				toggle->trigger();
				QApplication::processEvents();
			}
		}
		const auto path = QString::fromUtf8(
			aRenderPath->data(),
			static_cast<qsizetype>(aRenderPath->size()));
		return aWindow.grab().save(path, "PNG");
	}

#if defined(BPR_BUILD_TESTING)
	struct native_appearance_evidence_paths
	{
		QString Initial;
		QString Changed;
	};

	enum class native_appearance_capture_disposition {
		not_attempted_state_precondition,
		window_grab_null,
		normalization_failed,
		captured,
	};

	struct native_appearance_capture_result
	{
		QImage                                Image;
		native_appearance_capture_disposition Disposition
			= native_appearance_capture_disposition::not_attempted_state_precondition;
	};

	enum class native_appearance_persistence_disposition {
		not_attempted,
		initial_write_failed,
		changed_write_failed,
		persisted_readback_failed,
		persisted,
	};

	[[nodiscard]] auto resolved_fresh_render_path(
		const std::string_view aRawPath) -> std::optional<QString>
	{
		if (aRawPath.empty()) {
			return std::nullopt;
		}

		const auto path = QString::fromUtf8(
			aRawPath.data(),
			static_cast<qsizetype>(aRawPath.size()));
		const auto supplied = QFileInfo{ path };
		if (supplied.fileName().isEmpty()) {
			return std::nullopt;
		}

		const auto parent = supplied.dir().canonicalPath();
		if (parent.isEmpty()) {
			return std::nullopt;
		}

		auto       resolved    = QDir::cleanPath(QDir{ parent }.filePath(supplied.fileName()));
		const auto destination = QFileInfo{ resolved };
		if (destination.exists() || destination.isSymbolicLink()) {
			return std::nullopt;
		}
		return resolved;
	}

	[[nodiscard]] auto resolve_native_appearance_evidence_paths(
		const std::optional<std::string_view>& aInitial,
		const std::optional<std::string_view>& aChanged)
		-> std::optional<native_appearance_evidence_paths>
	{
		if (!aInitial.has_value() || !aChanged.has_value()) {
			return std::nullopt;
		}

		const auto resolvedInitial = resolved_fresh_render_path(*aInitial);
		const auto resolvedChanged = resolved_fresh_render_path(*aChanged);
		if (
			!resolvedInitial.has_value() || !resolvedChanged.has_value()
			|| *resolvedInitial == *resolvedChanged) {
			return std::nullopt;
		}

		return native_appearance_evidence_paths{
			.Initial = *resolvedInitial,
			.Changed = *resolvedChanged,
		};
	}

	[[nodiscard]] auto capture_normalized_render(
		bpr::qt::workbench_window& aWindow)
		-> native_appearance_capture_result
	{
		const auto windowGrab = aWindow.grab();
		if (windowGrab.isNull()) {
			return {
				.Disposition
				= native_appearance_capture_disposition::window_grab_null,
			};
		}

		auto image = windowGrab.toImage();
		if (image.isNull()) {
			return {
				.Disposition
				= native_appearance_capture_disposition::normalization_failed,
			};
		}
		const auto devicePixelRatio = image.devicePixelRatio();
		image                       = image.convertToFormat(QImage::Format_RGBA8888);
		if (image.isNull()) {
			return {
				.Disposition
				= native_appearance_capture_disposition::normalization_failed,
			};
		}
		image.setDevicePixelRatio(devicePixelRatio);
		return {
			.Image       = std::move(image),
			.Disposition = native_appearance_capture_disposition::captured,
		};
	}

	[[nodiscard]] auto same_render_pixels(
		const QImage& aLeft,
		const QImage& aRight) -> bool
	{
		if (aLeft.isNull() || aRight.isNull() || aLeft.size() != aRight.size()) {
			return false;
		}

		const auto normalizedLeft  = aLeft.convertToFormat(QImage::Format_RGBA8888);
		const auto normalizedRight = aRight.convertToFormat(QImage::Format_RGBA8888);
		const auto rowSize         = static_cast<std::size_t>(normalizedLeft.width()) * 4U;
		for (auto row = 0; row < normalizedLeft.height(); ++row) {
			if (
				std::memcmp(
					normalizedLeft.constScanLine(row),
					normalizedRight.constScanLine(row),
					rowSize)
				!= 0) {
				return false;
			}
		}
		return true;
	}

	[[nodiscard]] auto save_new_png(
		const QImage&  aImage,
		const QString& aPath) -> bool
	{
		QFile output{ aPath };
		if (
			aImage.isNull()
			|| !output.open(QIODevice::WriteOnly | QIODevice::NewOnly)) {
			return false;
		}

		const auto saved = aImage.save(&output, "PNG") && output.flush();
		output.close();
		if (!saved) {
			output.remove();
		}
		return saved;
	}

	[[nodiscard]] auto persist_native_appearance_evidence(
		const QImage&                           aInitial,
		const QImage&                           aChanged,
		const native_appearance_evidence_paths& aPaths)
		-> native_appearance_persistence_disposition
	{
		if (!save_new_png(aInitial, aPaths.Initial)) {
			return native_appearance_persistence_disposition::initial_write_failed;
		}
		if (!save_new_png(aChanged, aPaths.Changed)) {
			QFile::remove(aPaths.Initial);
			return native_appearance_persistence_disposition::changed_write_failed;
		}

		const auto persistedInitial = QImage{ aPaths.Initial, "PNG" };
		const auto persistedChanged = QImage{ aPaths.Changed, "PNG" };
		const auto passed           = same_render_pixels(persistedInitial, aInitial)
			&& same_render_pixels(persistedChanged, aChanged)
			&& !same_render_pixels(persistedInitial, persistedChanged);
		if (!passed) {
			QFile::remove(aPaths.Initial);
			QFile::remove(aPaths.Changed);
			return native_appearance_persistence_disposition::persisted_readback_failed;
		}
		return native_appearance_persistence_disposition::persisted;
	}

	[[nodiscard]] auto macos_global_color_scheme() noexcept
		-> Qt::ColorScheme
	{
	#if defined(__APPLE__)
		if (!CFPreferencesSynchronize(
				kCFPreferencesAnyApplication,
				kCFPreferencesCurrentUser,
				kCFPreferencesAnyHost)) {
			return Qt::ColorScheme::Unknown;
		}

		// Qt's effective appearance can be overridden per application, so the
		// test gate independently reads macOS's global appearance domain.
		const auto value = CFPreferencesCopyValue(
			CFSTR("AppleInterfaceStyle"),
			kCFPreferencesAnyApplication,
			kCFPreferencesCurrentUser,
			kCFPreferencesAnyHost);
		if (value == nullptr) {
			return Qt::ColorScheme::Light;
		}

		auto scheme = Qt::ColorScheme::Unknown;
		if (
			CFGetTypeID(value) == CFStringGetTypeID()
			&& CFEqual(value, CFSTR("Dark"))) {
			scheme = Qt::ColorScheme::Dark;
		}
		CFRelease(value);
		return scheme;
	#else
		return Qt::ColorScheme::Unknown;
	#endif
	}

	/// \brief What one fixture's run opens, and what it then expects to see.
	///
	/// \details The connect stage used to type one pull request's coordinates as
	/// literals, and the presentation check asserted that same pull request's
	/// title, viewer, and conversation shape. Two fixtures could share those
	/// literals because they serve the same synthetic pull request; a recorded
	/// one serves a different one, so the pair is named here and both sites read
	/// the run's own expectations rather than a constant.
	///
	/// `ExpectedThreadId` is the one optional field. A fixture whose recording
	/// carries no review thread has no row to find by identity, and an absent
	/// expectation is not a relaxed one - it is the honest statement that there
	/// is nothing there. `ExpectedConversationRows` still fixes the count
	/// exactly, so an unexpected row is still a failure.
	struct fixture_run_expectations
	{
		std::string                Owner;
		std::string                Repository;
		int                        Number = 0;
		std::string                ExpectedTitle;
		std::string                ExpectedAccountText;
		int                        ExpectedConversationRows = 0;
		std::vector<std::string>   ExpectedConversationIdentities;
		int                        ExpectedFocusedConversationRows = 0;
		std::vector<std::string>   ExpectedFocusedConversationIdentities;
		std::optional<std::string> ExpectedThreadId;
	};

	/// \brief States what the synthetic pull request both hand-written fixtures
	/// serve looks like.
	///
	/// \details `github-com` and `ghes-3.18` are the same pull request on two
	/// hosts, which is the whole point of the pair, so they answer with one
	/// value rather than two copies of it.
	[[nodiscard]] auto synthetic_fixture_expectations()
		-> fixture_run_expectations
	{
		return {
			.Owner                          = "octo-org",
			.Repository                     = "review-repository",
			.Number                         = 17,
			.ExpectedTitle                  = "Keep review snapshots deterministic",
			.ExpectedAccountText            = "Octo Reviewer (@octo-reviewer)",
			.ExpectedConversationRows       = 6,
			.ExpectedConversationIdentities = {
				"review:PRR_fixture_1",
				"review-thread:PRRT_fixture_1",
				"review-comment:PRRC_fixture_1",
				"review-thread:PRRT_fixture_3",
				"review-comment:PRRC_fixture_4",
				"review-comment:PRRC_fixture_5",
				"review-thread:PRRT_fixture_2",
				"review-comment:PRRC_fixture_2",
				"review-comment:PRRC_fixture_3",
				"review-thread:PRRT_fixture_file",
				"review-comment:PRRC_fixture_file",
				"issue-comment:IC_fixture_1",
			},
			// A selected review.cpp comparison keeps all four threads anchored to
			// that file and their six comments, while omitting the review-wide
			// review and issue-comment roots.
			.ExpectedFocusedConversationRows       = 4,
			.ExpectedFocusedConversationIdentities = {
				"review-thread:PRRT_fixture_1",
				"review-comment:PRRC_fixture_1",
				"review-thread:PRRT_fixture_3",
				"review-comment:PRRC_fixture_4",
				"review-comment:PRRC_fixture_5",
				"review-thread:PRRT_fixture_2",
				"review-comment:PRRC_fixture_2",
				"review-comment:PRRC_fixture_3",
				"review-thread:PRRT_fixture_file",
				"review-comment:PRRC_fixture_file",
			},
			.ExpectedThreadId = "review-thread:PRRT_fixture_1",
		};
	}
#endif

#if defined(BPR_BUILD_TESTING)
	enum class native_appearance_precondition_refusal {
		none,
		selected_diff_refused,
		selected_diff_budget_exhausted,
		owner_focus_required,
		style_hints_unavailable,
		platform_not_cocoa,
		native_style_unavailable,
		startup_scheme_not_light,
		global_scheme_not_light,
		light_palette_unavailable,
		fixture_thread_unavailable,
		epoch_pair_mismatch,
		evidence_paths_unavailable,
		selected_diff_presentation_lost,
		comparison_not_visible,
		light_context_refused,
		initial_render_refused,
		automated_budget_exhausted,
	};
#endif

	struct automated_run
	{
		enum class stage {
			start,
			connect,
			open,
#if defined(BPR_BUILD_TESTING)
			epoch_history,
			epoch_refresh,
			epoch_whole_pr,
			epoch_previous_upload,
			epoch_last_reviewed,
			epoch_arbitrary_left,
			epoch_arbitrary,
			epoch_reverse_left,
			epoch_reverse,
			epoch_identical_left,
			epoch_identical,
			epoch_maintenance_history,
			epoch_maintenance_select_right,
			epoch_maintenance_prune,
			epoch_maintenance_prune_result,
			epoch_maintenance_delete_result,
			appearance,
			overview_since_review,
			review_behaviour,
			saved_server,
#endif
			shutdown,
		};

		// [[BPR-0982]]. [[BPR-0909]] retired the precomposed GitHub CLI rows:
		// the CLI is a discovered way in, reached only through Use GitHub CLI,
		// which composition wires only where it offers the read. The course
		// checks that entry and the cards once, before any gesture, and
		// presses nothing, because pressing Use GitHub CLI launches `gh`.
		struct cli_entry_probe_state
		{
			bool                       Enabled = false;
			std::optional<std::string> EnterpriseHostname;
			std::size_t                Expected = 0U;
			std::size_t                Observed = 0U;
			// How many server cards the one observation found, none of them
			// carrying a GitHub CLI profile.
			std::size_t Cards = 0U;
			// [[BPR-0797]]. Whether the composition this run holds offers the
			// GitHub CLI read, read off the composed factory rather than the
			// build. It decides whether the entry must be offered or absent.
			bool ReadOffered = false;
		};

		// [[BPR-0540]]. Ticks the orphan course keeps running after the host's
		// refresh probe has been answered, at the 10 ms poll the automated run
		// already uses. The course's claim is a negative, so its terminal has
		// to be a moment by which the positive would have happened: the
		// vault's callback, the decision lane's turn, the republication and
		// composition's read of it. Its adequacy is not argued -- reverting
		// the provenance gate makes this course report a resume inside it.
#if defined(BPR_BUILD_TESTING)
		static constexpr std::size_t orphan_course_settle_ticks = 20U;
#endif

		// RFC-BPR-0016. Selecting the device path once, from the shipped
		// composition, and reporting what came back. An unregistered platform
		// answers with a typed refusal and nothing sent; a registered platform
		// starts a real flow under the recorded distributable client.
		struct device_authorization_probe_state
		{
			bool Enabled  = false;
			bool Selected = false;
			// The registered course enrolls, so its terminal is `authorized`
			// rather than `unavailable` and it has vault evidence to report.
			bool Registered = false;
			// One cancel, dispatched when a registered platform's real flow
			// reaches `awaiting_authorization`. The probe proves the refusal
			// is gone, not that a human authorizes within the budget, so it
			// ends the flow at the first stage only a registered composition
			// can reach.
			bool CancelDispatched = false;
			// RFC-BPR-0016 browser handoff. One "Open browser" request, made
			// when the flow reaches `awaiting_authorization` because that is
			// the only stage at which there is an address to open. The
			// composed opener under a tests-enabled build is the recording
			// one, so this proves the request reaches a bound capability and
			// starts no program.
			bool BrowserProbe   = false;
			bool OpenDispatched = false;
			// [[BPR-0526]]. Starts the flow the way a reviewer does: through
			// the panel the window mounts, found by the accessible name it
			// announces rather than through any accessor the composition
			// holds. A window that stopped mounting it, or a composition that
			// stopped adopting it, finds nothing and reports so.
			bool PanelCourse = false;
			bool PanelBegan  = false;
			// [[BPR-0535]]. The enterprise negative. Drives the picker onto a
			// GHES profile, which is what the mounted panel binds its begin
			// to, and presses the same "Get a code" the course above does.
			// A capability composed for GitHub.com must refuse it before a
			// request is built, so this course's terminal is `unavailable`
			// while the panel course beside it enrolls.
			bool GhesCourse = false;
			bool GhesBegan  = false;
			// [[BPR-0536]]. The registered course carried past its terminal.
			// Where that one ends when the grant reaches the vault, this one
			// waits for the renewal the grant armed to rotate the material
			// under the same authority, which is the only place the claim
			// "refreshes before expiry under existing vault authority" can be
			// observed through the composed graph rather than at the host.
			bool RefreshCourse = false;
			// [[BPR-0540]]. The renewal course's composition driven the other
			// way round: the refresh slot already holds a past grant's
			// material, and the session this run establishes is the reviewer's
			// own pasted credential. Nothing here may renew, because nothing
			// here was granted -- so the course connects rather than selecting
			// the device path, and reports the counters that would move if the
			// orphan were spent.
			bool        OrphanCourse      = false;
			std::size_t OrphanSettleTicks = 0U;
		};

		// RFC-BPR-0017. Activating the signed-out preview once, from the
		// shipped composition, and reporting what came back. A platform whose
		// selection composed no credential-free read authority answers with a
		// typed refusal and nothing sent; the tests-enabled courses force the
		// selection available so the composed authority can be driven.
		struct public_preview_probe_state
		{
			bool Enabled = false;
			// The fixture course that forces the selection available and opens
			// the recorded public pull request through the anonymous
			// authority.
			bool                                    Course                       = false;
			bool                                    HistoricalCourse             = false;
			bool                                    EmptyTimeline                = false;
			bool                                    MissingHistoricalBase        = false;
			bool                                    MissingHistoricalBaseShown   = false;
			bool                                    RewrittenBase                = false;
			bool                                    RewrittenBaseShown           = false;
			bool                                    RewrittenBaseGestureSent     = false;
			bool                                    RewrittenBaseSelectionDenied = false;
			QString                                 RewrittenBaseGate;
			std::optional<bpr::qt::epoch_line_stop> RewrittenBaseLeft;
			std::optional<bpr::qt::epoch_line_stop> RewrittenBaseRight;
			bool                                    HistoricalGestureSent = false;
			bool                                    HistoricalHandleMoved = false;
			// [[BPR-1340]]. Drags each of the line's two handles to another
			// update through the window, as a pointer does, and waits for the
			// comparison the core publishes back.
			bool                                    DragCourse     = false;
			bool                                    DragLineOpened = false;
			int                                     DragStage      = 0;
			std::optional<bpr::qt::epoch_line_stop> DragTarget;
			bool                                    DragRightMoved = false;
			bool                                    DragLeftMoved  = false;
			bool                                    DragKeyMoved   = false;
			QStringList                             DragSteps;
			QString                                 DragGate;
			// [[BPR-0829]]. Whether the plain enabled course saw every force-push
			// occurrence on the line retained before it offered the writes.
			bool HistoricalRetained = false;
			// Only the plain enabled course waits for that. The historical course
			// waits for a retained head before its gesture; an empty timeline, a
			// missing historical base and a rewritten base leave occurrences
			// unretained by design, and the enterprise course is refused before
			// any lease.
			[[nodiscard]] auto awaits_historical_retention() const noexcept -> bool
			{
				return Course && !HistoricalCourse && !EmptyTimeline
					&& !MissingHistoricalBase && !RewrittenBase && !Enterprise;
			}
			std::size_t HistoricalNode = 0U;
			// The same override activated on an enterprise profile, where the
			// core policy refuses rather than the composition.
			bool Enterprise = false;
			bool Activated  = false;
			bool Opened     = false;
			// Whether the run has offered the mode its refused write and
			// triage intents. Offered exactly once, so the counted refusals
			// are the two the course asked for and not a tick's worth.
			bool WritesOffered = false;
			// [[BPR-0715]]. The epoch status the course settled on before
			// the writes were offered; shutdown returns the host to
			// `inactive`, so the verdict reads this rather than the live one.
			bpr::core::epoch_status SettledEpoch             = bpr::core::epoch_status::inactive;
			std::size_t             SettledOccurrenceCount   = 0U;
			bool                    SettledHistoryIncomplete = false;
			QString                 SettledHistoryText;
			// [[BPR-1560]]. Whole PR said GitHub named no merge base: the
			// rewritten base shares no history with the head, so GitHub has
			// nothing to compare and Whole PR is honestly unavailable.
			bool SettledMergeBaseUnavailable = false;
			// [[BPR-1340]]. Every node's date label, oldest first, so a course
			// reads what the line says under each update.
			QStringList SettledLineLabels;
			// [[BPR-0316]]. The forced selection with no fixture under it.
			// `SelectionForced` alone activates the mode and stops -- the
			// verdict for a shipped enabled selection, which reaches zero
			// requests -- and `LiveCandidate` additionally opens the named
			// pull request through the production anonymous authority.
			// `DryRun` composes the live candidate and reports its wiring
			// without issuing anything.
			bool SelectionForced = false;
			bool LiveCandidate   = false;
			bool DryRun          = false;
			// Read from the live status while the session is open, because
			// shutdown closes it before the markers are printed.
			bool          SignedOutObserved        = false;
			bool          ProductionFactories      = false;
			bool          SnapshotSignedOut        = false;
			bool          BudgetObserved           = false;
			std::size_t   WireRequests             = 0U;
			std::size_t   WireCapabilityProbes     = 0U;
			std::size_t   WireCredentialedRefusals = 0U;
			std::uint64_t BudgetLimit              = 0U;
			std::uint64_t BudgetRemaining          = 0U;
			std::uint64_t BudgetReset              = 0U;
			std::string   HeadOid;
		};

		stage Stage = stage::start;
		// Ticks spent in the current stage. Not the bound — the bound is
		// `Budget` below — but reported alongside it, because a run that
		// exhausted its budget after a handful of ticks was blocked, and one
		// that exhausted it after thousands was waiting for something that
		// never became true. Those need different investigations.
		std::size_t Attempts = 0U;
		// When the run started, and how long it may take. See
		// `default_automated_run_budget`.
		automated_clock::time_point Started;
		std::chrono::milliseconds   Budget             = default_automated_run_budget;
		bool                        BudgetExpired      = false;
		bool                        PresentationPassed = false;
		// [[BPR-0647]]. The overview course over the fixture: the page shown
		// with every file, and Continue review back in Review.
		bool OverviewShown    = false;
		bool OverviewReturned = false;
		// [[BPR-0919]]. The recorded public path keeps Start review distinct
		// from Continue preferences and observes that the gesture issues no
		// review mutation.
		bool StartReviewAttempted               = false;
		bool StartReviewEnteredReview           = false;
		bool StartReviewPublishedNothing        = false;
		bool ReviewBehaviourPreferencesSelected = false;
		bool ContinueReviewEnteredReview        = false;
		bool ContinueReviewPublishedNothing     = false;
		// [[BPR-0654]]. The head I have marked reviewed, the head moved to the
		// fixture's second head, and the overview naming exactly the files
		// that differ between the two; asked for by `OverviewSinceReviewRequested`.
		bool OverviewSinceReviewPassed = false;
		bool RenderSaved               = true;
		bool VerifyNativePlatformVault = false;
		// [[BPR-0797]]. Report the identity of the two capabilities this run
		// composed. Off by default and named by its own flag, so no existing
		// row's output changes and no row can pass this by accident.
		bool                                      CapabilityProbe = false;
		QString                                   LastEpochRefreshIdentity;
		bool                                      LastEpochRefreshFocused = false;
		QString                                   LastEpochStatus;
		QString                                   LastEpochComparison;
		QString                                   LastEpochLeft;
		QString                                   LastEpochRight;
		int                                       LastEpochCoreStatus     = -1;
		int                                       LastEpochLeftRow        = -1;
		int                                       LastEpochRightRow       = -1;
		std::size_t                               LastEpochCount          = 0U;
		bool                                      LastEpochHistoryEnabled = false;
		int                                       LastConversationRows    = -1;
		std::vector<std::string>                  LastConversationIdentities;
		std::optional<bpr::core::source_line_ref> LastConversationAnchor;
		bool                                      LastConversationFileAnchored       = false;
		bool                                      LastConversationFileMatchesFixture = false;
		int                                       FailedStage                        = -1;
		cli_entry_probe_state                     Cli;
		device_authorization_probe_state          Device;
		public_preview_probe_state                PublicPreview;
#if defined(BPR_BUILD_TESTING)
		struct native_appearance_probe_state
		{
			bool                                  Enabled                      = false;
			bool                                  StageEntered                 = false;
			bool                                  WaitingForOwnerFocusReported = false;
			bool                                  WaitingForOwnerReturn        = false;
			bool                                  OwnerReturnReported          = false;
			bool                                  OwnerReturnEvaluated         = false;
			bool                                  OwnerWindowActive            = false;
			bool                                  OwnerApplicationActiveWindow = false;
			bool                                  OwnerExactFocus              = false;
			bool                                  SignalObserved               = false;
			bool                                  StatePassed                  = false;
			bool                                  PixelsDiffer                 = false;
			std::size_t                           OwnerWaitEpisode             = 0U;
			std::size_t                           SettleAttempts               = 0U;
			std::size_t                           GlobalPollTicks              = 0U;
			Qt::ColorScheme                       InitialColorScheme           = Qt::ColorScheme::Unknown;
			Qt::ColorScheme                       ObservedColorScheme          = Qt::ColorScheme::Unknown;
			Qt::ColorScheme                       InitialGlobalColorScheme     = Qt::ColorScheme::Unknown;
			Qt::ColorScheme                       ObservedGlobalColorScheme    = Qt::ColorScheme::Unknown;
			QPalette                              InitialPalette;
			QString                               InitialPlatformName;
			QString                               InitialStyleClass;
			QPersistentModelIndex                 Thread;
			bool                                  InitialWindowActive = false;
			QWidget*                              InitialFocus        = nullptr;
			std::size_t                           InitialModelResets  = 0U;
			QString                               ExpectedEpochLeftOid;
			QString                               ExpectedEpochRightOid;
			QPersistentModelIndex                 EpochLeft;
			QPersistentModelIndex                 EpochRight;
			QString                               EpochLeftIdentity;
			QString                               EpochRightIdentity;
			QPalette                              InitialEpochPalette;
			std::size_t                           InitialEpochModelResets       = 0U;
			std::size_t                           InitialEpochAppearanceUpdates = 0U;
			QImage                                InitialRender;
			QImage                                ChangedRender;
			native_appearance_capture_disposition InitialCaptureDisposition
				= native_appearance_capture_disposition::not_attempted_state_precondition;
			native_appearance_capture_disposition ChangedCaptureDisposition
				= native_appearance_capture_disposition::not_attempted_state_precondition;
			std::optional<bpr::core::semantic_selection> InitialDiffSelection;
			QPalette                                     InitialDiffPalette;
			QPalette                                     ObservedDiffPalette;
			// BPR-0114's own evidence, distinct from the palette assertions
			// above. Those prove the toolkit follows the operating system;
			// these prove *this product's* appearance model does, and that an
			// explicit mode does not.
			bool          ProfileFollowsPassed  = false;
			bool          ExplicitIgnoresPassed = false;
			int           VariantBeforeChange   = -1;
			int           VariantAfterChange    = -1;
			int           VariantUnderExplicit  = -1;
			int           VariantBackOnSystem   = -1;
			QFont         InitialDiffFont;
			QFont         ObservedDiffFont;
			std::uint64_t InitialDiffGeometryRebuilds        = 0U;
			std::uint64_t DiffGeometryRebuildDelta           = 0U;
			std::size_t   InitialDiffGeometryHistorySize     = 0U;
			bool          InitialDiffGeometryHistoryOverflow = false;
			std::array<bpr::qt::diff_geometry_rebuild_cause, 8U>
						DiffGeometryRebuildCauses{ };
			std::size_t DiffGeometryRebuildCauseCount   = 0U;
			bool        DiffGeometryAttributionComplete = false;
			bpr::app::detail::native_appearance_selected_diff_probe_result
				SelectedDiffResult = bpr::app::detail::
					native_appearance_selected_diff_probe_result::pending;
			bpr::app::detail::native_appearance_selected_diff_probe_evidence
												   SelectedDiffEvidence;
			native_appearance_precondition_refusal PreconditionRefusal
				= native_appearance_precondition_refusal::none;
			native_appearance_evidence_paths EvidencePaths;
		};

		bool Fixture                     = false;
		bool WorkbenchCompositionProbe   = false;
		bool WorkbenchCompositionStarted = false;
		bool WorkbenchCompositionPassed  = false;
		bpr::app::detail::workbench_composition_probe_evidence
			 WorkbenchCompositionEvidence;
		bool UIforEtwSelectedDiffProbe    = false;
		bool UIforEtwSelectedDiffStarted  = false;
		bool UIforEtwSelectedDiffPassed   = false;
		bool UIforEtwSelectedDiffCaptured = false;
		bpr::app::detail::uiforetw_selected_diff_probe_evidence
										UIforEtwSelectedDiffEvidence;
		std::optional<std::string_view> UIforEtwSelectedDiffDirectory;
		std::optional<bpr::app::detail::review_ledger_composition_probe>
			 ReviewLedgerCompositionProbe;
		bool ReviewLedgerCompositionPassed = false;
		bpr::app::detail::review_ledger_composition_probe_evidence
			 ReviewLedgerCompositionEvidence;
		bool ReviewRoundTripCompositionProbe   = false;
		bool ReviewRoundTripCompositionStarted = false;
		bool ReviewRoundTripCompositionPassed  = false;
		bpr::app::detail::review_round_trip_composition_probe_evidence
			ReviewRoundTripCompositionEvidence;
		// [[BPR-0657]]. `--threaded-reply-probe`.
		bool                                            ThreadedReplyProbe   = false;
		bool                                            ThreadedReplyStarted = false;
		bool                                            ThreadedReplyPassed  = false;
		bpr::app::detail::threaded_reply_probe_evidence ThreadedReplyEvidence;
		std::string                                     ThreadedReplyDiagnostic;
		// [[BPR-1083]]. `--label-authoring-probe`, renders into
		// `--label-authoring-evidence` when it names a folder.
		bool                                             LabelAuthoringProbe  = false;
		bool                                             LabelAuthoringPassed = false;
		bpr::app::detail::label_authoring_probe_evidence LabelAuthoringEvidence;
		std::string                                      LabelAuthoringDiagnostic;
		std::optional<std::string>                       LabelAuthoringEvidenceDirectory;
		// [[BPR-1326]]. `--published-file-switch-probe`, and
		// `--published-file-switch-timing settled|late|draft`.
		bool                                                   PublishedFileSwitchProbe  = false;
		bpr::app::detail::published_file_switch_timing         PublishedFileSwitchTiming = bpr::app::detail::published_file_switch_timing::settled;
		bool                                                   PublishedFileSwitchPassed = false;
		bpr::app::detail::published_file_switch_probe_evidence PublishedFileSwitchEvidence;
		std::string                                            PublishedFileSwitchDiagnostic;
		// [[BPR-1345]]. `--start-review-course pending|finish|refused|uncertain|again|kept|restored`.
		std::optional<bpr::app::detail::start_review_course> StartReviewCourse;
		bool                                                 StartReviewPassed = false;
		bpr::app::detail::start_review_probe_evidence        StartReviewEvidence;
		std::string                                          StartReviewDiagnostic;
		// [[BPR-1374]]. `--reply-draft-course refresh|edited|write|restart|deleted|kept|resolved`.
		std::optional<bpr::app::detail::reply_draft_course> ReplyDraftCourse;
		bool                                                ReplyDraftPassed = false;
		bpr::app::detail::reply_draft_probe_evidence        ReplyDraftEvidence;
		std::string                                         ReplyDraftDiagnostic;
		// RFC-BPR-0124 ([[BPR-2112]]). `--feedback-response-course`.
		bool                                               FeedbackResponseCourse = false;
		bool                                               FeedbackResponsePassed = false;
		bpr::app::detail::feedback_response_probe_evidence FeedbackResponseEvidence;
		std::string                                        FeedbackResponseDiagnostic;
		// [[BPR-1478]]. `--refresh-pick-course refresh|reread`.
		std::optional<bpr::app::detail::refresh_pick_course> RefreshPickCourse;
		bool                                                 RefreshPickPassed = false;
		bpr::app::detail::refresh_pick_probe_evidence        RefreshPickEvidence;
		std::string                                          RefreshPickDiagnostic;
		// [[BPR-1862]]. `--draft-delete-course line|off-hunk|agent|reopened`.
		std::optional<bpr::app::detail::draft_delete_course> DraftDeleteCourse;
		bool                                                 DraftDeletePassed = false;
		bpr::app::detail::draft_delete_probe_evidence        DraftDeleteEvidence;
		std::string                                          DraftDeleteDiagnostic;
		// [[BPR-1331]]. `--review-progress-push-probe before|after`.
		std::optional<bpr::app::detail::review_progress_push_course> ReviewProgressPushProbe;
		bool                                                         ReviewProgressPushPassed = false;
		std::string                                                  ReviewProgressPushMarks;
		std::string                                                  ReviewProgressPushDiagnostic;
		// [[BPR-1212]]. `--line-draft-course`: only the course's line-draft phases.
		bool LineDraftCourse = false;
		// [[BPR-1212]]. `--cancel-first-base-numbering`: the first base-numbering
		// answer applies as cancelled; armed on the course's first tick.
		bool CancelFirstBaseNumbering       = false;
		bool BaseNumberingCancellationArmed = false;
		// [[BPR-1570]]. `--stale-base-numbering`: after the course's kept
		// refresh, the kept base-numbering answer is about another question.
		bool StaleBaseNumbering = false;
		std::optional<bpr::app::detail::defect_composition_probe>
			DefectCompositionProbe;
		// [[BPR-0654]]. `--overview-since-review`.
		bool OverviewSinceReviewRequested = false;
		// [[BPR-0661]]. `--review-behaviour`.
		bool ReviewBehaviourRequested = false;
		// [[BPR-0660]]. `--saved-server`.
		bool SavedServerRequested     = false;
		bool DefectCompositionStarted = false;
		bool DefectCompositionPassed  = false;
		bpr::app::detail::defect_composition_probe_evidence
			 DefectCompositionEvidence;
		bool DiffProbe         = false;
		bool DiffShutdownProbe = false;
		// [[BPR-0823]], [[BPR-0863]]. The diff probe loads, measures and
		// captures the comparison, so it states Review and needs the
		// comparison shown.
		bpr::app::detail::course_modality_step DiffModality{
			.Modality = bpr::qt::review_modality::review,
			.Needs    = { .Comparison = true },
		};
		// A stage that never becomes ready. Every real readiness condition in
		// an automated run is one the fixture eventually satisfies, so without
		// a deliberate stall there is no way to reach the run's own timeout and
		// show that it fires before the harness kills the process.
		bool StallProbe                       = false;
		bool DiffInteractionEvidencePassed    = false;
		bool ConversationAnchorEvidencePassed = false;
		bool DiffRequested                    = false;
		// Whether a theme change on the composed application repainted without
		// costing a complete-blob pass. The token-span cache is keyed by blob
		// identity and definition version alone, so a submission count that
		// moved across an appearance change means the key acquired a colour.
		bool                       SyntaxThemeRepaintPassed = false;
		std::optional<std::string> ThemeCustomizationPath;
		bool                       ThemeCustomizationPassed = false;
		// Whether this run should drive the composed settings surface. Off by
		// default so every other probe keeps reporting the settings the record
		// held, unchanged by anything this process did.
		bool                                         AppearanceGestureProbe  = false;
		bool                                         AppearanceGesturePassed = false;
		bool                                         AppearanceRefusalPassed = false;
		bool                                         LedgerPresentOnEntry    = false;
		bool                                         LedgerRoundTripped      = false;
		std::string                                  FixtureName;
		std::string                                  ExpectedActiveHostText;
		fixture_run_expectations                     Expectations;
		bpr::app::detail::github_epoch_fixture_phase EpochPhase = bpr::app::detail::github_epoch_fixture_phase::single;
		enum class epoch_maintenance_probe {
			none,
			prune,
			verify_pruned_and_delete,
			verify_deleted,
		};
		epoch_maintenance_probe MaintenanceProbe = epoch_maintenance_probe::none;
		/// \brief The epoch every maintenance-evidence query in this run names.
		///
		/// \details `prune` and `verify_pruned_and_delete` assign this from the
		/// catalog binding they captured. `verify_deleted` deliberately leaves
		/// it default-constructed: it runs in a fresh process after the whole
		/// cache was deleted, so there is no surviving binding to name, and an
		/// invalid target asks `maintenance_evidence` about ordinal one of the
		/// catalog it can currently derive. That is the intended question — but
		/// the gate, the assertion and the diagnostic must all ask it through
		/// this one field, or they are not talking about the same epoch and
		/// nothing says they would agree. BPR-0345.
		bpr::core::review_epoch_id MaintenanceTarget;
		/// \brief The maintenance condition the probe is still waiting on.
		///
		/// \details Every condition `begin_epoch_maintenance_probe` checks is
		/// established asynchronously, so "not yet" and "wrong" look identical
		/// from one tick. The stage used to read them as "wrong" and fail the
		/// run on the first refusal, which reported `PUBLIC_PATH_STAGE:14` and
		/// nothing else — the one number that could not say which of ten
		/// conditions was unmet. The stage now waits, and this records what it
		/// is waiting for so a budget that expires names it. BPR-0447.
		const char* MaintenanceGate = nullptr;
		/// \brief The per-target deleted flags, as the probe observed them.
		///
		/// \details `maintenance_evidence` is a live observation: for a
		/// retired target it reopens the catalog and reads the epoch's anchors
		/// back out of it. Asking it again once shutdown has torn that catalog
		/// down does not re-check the claim, it asks a question of an object
		/// that is gone, and the honest answer to that is the struct's `false`
		/// default. The closing assertion did exactly that and failed about
		/// half the time on state that had been correct throughout the run.
		/// So the probe records what it saw at the moment it was satisfied,
		/// and the assertion reads the record. BPR-0345.
		bool                            MaintenanceObserved               = false;
		bool                            MaintenanceTargetBaseCacheDeleted = false;
		bool                            MaintenanceTargetHeadCacheDeleted = false;
		int                             MaintenanceLeftRow                = -1;
		int                             MaintenanceRightRow               = -1;
		int                             MaintenanceAccountReads           = 0;
		int                             MaintenanceSmartAcquires          = 0;
		std::size_t                     MaintenanceModelResets            = 0U;
		int                             EpochLeftRow                      = -1;
		int                             EpochRightRow                     = -1;
		native_appearance_probe_state   Appearance;
		std::optional<std::string_view> DiffEvidenceDirectory;
		/// The appearance the diff captures are taken under, when one was
		/// asked for. Absent leaves the run on whatever composition resolved.
		std::optional<bpr::core::appearance_mode> DiffEvidenceAppearance;
#endif
		std::optional<std::string_view> RenderPath;
		bool                            RenderCollapsesFilesDrawer = false;
		/// The application's status as the course ended, captured at the
		/// shutdown transition; the displayed-comparison lines print from it.
		std::optional<bpr::app::github_application_status> CourseEndStatus;
	};

	/// \brief [[BPR-1602]]. Whether a profile that could not start is offered
	/// the recovery dialog: a refusal a reset can clear, in a run a person
	/// is watching. An owner-busy, activation, registry or profile refusal is
	/// not one, and an automated run keeps its one-word verdict.
	[[nodiscard]] auto recoverable_startup_failure(const bpr::app::github_application_startup_failure aFailure) noexcept -> bool
	{
		return aFailure == bpr::app::github_application_startup_failure::unavailable || aFailure == bpr::app::github_application_startup_failure::root;
	}

	/// \brief [[BPR-1602]]. Shows the recovery dialog and returns the reset the
	/// person confirmed, or none for Quit. `aAnswer` answers it without a
	/// person (tests-enabled courses), printing what was offered.
	[[nodiscard]] auto ask_profile_recovery(const bpr::core::bpr_profile_id aProfile, const QString& aCause, const std::optional<std::string_view> aAnswer)
		-> std::optional<bpr::core::profile_data_reset_request>
	{
		const auto label  = aProfile == bpr::core::default_bpr_profile_id ? QStringLiteral("Default") : QString{ };
		auto       dialog = bpr::qt::profile_recovery_dialog{ label, aCause };
		if (aAnswer) {
			QTextStream{ stdout } << "PROFILE_RECOVERY_OFFERED:" << (aCause.isEmpty() ? "requested" : "startup-failure") << '\n';
			if (*aAnswer == "caches") {
				dialog.choose(bpr::qt::profile_recovery_choice::clear_caches);
			} else if (*aAnswer == "everything" || *aAnswer == "everything-copy") {
				dialog.choose(bpr::qt::profile_recovery_choice::reset_everything, bpr::core::profile_data_reset_request{ bpr::core::profile_data_reset::everything, true, *aAnswer == "everything-copy" });
			} else {
				dialog.choose(bpr::qt::profile_recovery_choice::quit);
			}
		} else {
			static_cast<void>(dialog.exec());
		}
		const auto request = dialog.request();
		QTextStream{ stdout } << "PROFILE_RECOVERY_CHOICE:" << (request ? QString::fromStdString(bpr::core::profile_data_reset_selection_names(request->Reset)) : QStringLiteral("quit")) << '\n';
		return request;
	}

	/// \brief [[BPR-2043]]. Says why the installation's update lifetime refused
	/// the start. It offers Quit alone: no profile opened, so no reset could help.
	/// `aAnswered` (tests-enabled courses) prints what the dialog shows and
	/// presses Quit instead of waiting for a person.
	void tell_update_lifetime_refusal(const bpr::app::profile_desktop_update_refusal& aRefusal, const bool aAnswered)
	{
		const auto folder = aRefusal.Folder ? QString::fromStdString(aRefusal.Folder->string()) : QString{ };
		auto       dialog = bpr::qt::update_lifetime_refusal_dialog{ aRefusal.Reason, folder };
		if (!aAnswered) {
			static_cast<void>(dialog.exec());
			return;
		}
		QTextStream out{ stdout };
		const auto  name = bpr::core::release_update_lifetime_start_name(aRefusal.Reason);
		out << "UPDATE_LIFETIME_REFUSAL_OFFERED:" << QString::fromUtf8(name.data(), static_cast<qsizetype>(name.size())) << '\n';
		for (const auto* const line : dialog.findChildren<QLabel*>(QStringLiteral("updateLifetimeRefusalText"))) {
			out << "UPDATE_LIFETIME_REFUSAL_TEXT:" << line->text() << '\n';
		}
		if (const auto* const shown = dialog.folder_label()) {
			out << "UPDATE_LIFETIME_REFUSAL_FOLDER:" << shown->text() << '\n';
		}
		auto choices = QStringList{ };
		for (const auto* const button : dialog.findChildren<QPushButton*>()) {
			choices.push_back(button->text());
		}
		out << "UPDATE_LIFETIME_REFUSAL_CHOICES:" << choices.join(QLatin1Char('|')) << '\n';
		dialog.quit_button()->click();
		out << "UPDATE_LIFETIME_REFUSAL_CHOICE:quit\n";
	}

#if defined(BPR_BUILD_TESTING)
	[[nodiscard]] auto color_scheme_name(
		const Qt::ColorScheme aScheme) noexcept -> const char*
	{
		switch (aScheme) {
		case Qt::ColorScheme::Unknown:
			return "Unknown";
		case Qt::ColorScheme::Light:
			return "Light";
		case Qt::ColorScheme::Dark:
			return "Dark";
		}
		return "Unknown";
	}

	[[nodiscard]] auto native_appearance_capture_disposition_name(
		const native_appearance_capture_disposition aDisposition) noexcept
		-> const char*
	{
		switch (aDisposition) {
		case native_appearance_capture_disposition::not_attempted_state_precondition:
			return "not_attempted_state_precondition";
		case native_appearance_capture_disposition::window_grab_null:
			return "window_grab_null";
		case native_appearance_capture_disposition::normalization_failed:
			return "normalization_failed";
		case native_appearance_capture_disposition::captured:
			return "captured";
		}
		return "unknown";
	}

	[[nodiscard]] auto native_appearance_persistence_disposition_name(
		const native_appearance_persistence_disposition aDisposition) noexcept
		-> const char*
	{
		switch (aDisposition) {
		case native_appearance_persistence_disposition::not_attempted:
			return "not_attempted";
		case native_appearance_persistence_disposition::initial_write_failed:
			return "initial_write_failed";
		case native_appearance_persistence_disposition::changed_write_failed:
			return "changed_write_failed";
		case native_appearance_persistence_disposition::persisted_readback_failed:
			return "persisted_readback_failed";
		case native_appearance_persistence_disposition::persisted:
			return "persisted";
		}
		return "unknown";
	}

	[[nodiscard]] auto observed_boolean_name(
		const bool aObserved,
		const bool aValue) noexcept -> const char*
	{
		if (!aObserved) {
			return "not_observed";
		}
		return aValue ? "true" : "false";
	}

	/// \brief Names a typed startup refusal for a developer build's cause line.
	///
	/// \details [[BPR-0843]]. A refusal from the composition printed only
	/// `STARTUP_FAILED`, so a non-canonical fixture root on macOS and a
	/// contained course on Windows ([[BPR-0834]]) each needed a throwaway
	/// diagnostic to read which one it was. The switch has no default, so a
	/// new failure fails the build here instead of printing a guess.
	[[nodiscard]] auto startup_failure_name(
		const bpr::app::github_application_startup_failure aFailure) noexcept
		-> const char*
	{
		using enum bpr::app::github_application_startup_failure;
		switch (aFailure) {
		case owner_busy:
			return "owner_busy";
		case activation_queued:
			return "activation_queued";
		case activation_refused:
			return "activation_refused";
		case activation_indeterminate:
			return "activation_indeterminate";
		case invalid_profile:
			return "invalid_profile";
		case registry:
			return "registry";
		case root:
			return "root";
		case unavailable:
			return "unavailable";
		case cancelled:
			return "cancelled";
		case update_lifetime:
			return "update_lifetime";
		}
		return "unknown";
	}

	[[nodiscard]] auto native_selected_diff_reason_name(
		const bpr::app::detail::native_appearance_selected_diff_reason aReason) noexcept -> const char*
	{
		using reason
			= bpr::app::detail::native_appearance_selected_diff_reason;
		switch (aReason) {
		case reason::none:
			return "none";
		case reason::awaiting_workbench_observation:
			return "awaiting_workbench_observation";
		case reason::awaiting_selection_projection:
			return "awaiting_selection_projection";
		case reason::awaiting_selected_diff_publication:
			return "awaiting_selected_diff_publication";
		case reason::awaiting_diff_presentation:
			return "awaiting_diff_presentation";
		case reason::composition_unavailable:
			return "composition_unavailable";
		case reason::fixture_authority_mismatch:
			return "fixture_authority_mismatch";
		case reason::fixture_material_mismatch:
			return "fixture_material_mismatch";
		case reason::file_projection_mismatch:
			return "file_projection_mismatch";
		case reason::selection_wire_unavailable:
			return "selection_wire_unavailable";
		case reason::selected_diff_failed:
			return "selected_diff_failed";
		case reason::selected_diff_mismatch:
			return "selected_diff_mismatch";
		case reason::fixture_diff_helper_invoked:
			return "fixture_diff_helper_invoked";
		}
		return "unknown";
	}

	[[nodiscard]] auto native_selected_diff_result_marker(
		const bpr::app::detail::native_appearance_selected_diff_probe_result
			aResult) noexcept -> const char*
	{
		using result = bpr::app::detail::
			native_appearance_selected_diff_probe_result;
		switch (aResult) {
		case result::pending:
			return "NATIVE_APPEARANCE_SELECTED_DIFF_PENDING\n";
		case result::ready:
			return "NATIVE_APPEARANCE_SELECTED_DIFF_READY\n";
		case result::refused:
			return "NATIVE_APPEARANCE_SELECTED_DIFF_REFUSED\n";
		}
		return "NATIVE_APPEARANCE_SELECTED_DIFF_REFUSED\n";
	}

	[[nodiscard]] auto native_appearance_precondition_name(
		const native_appearance_precondition_refusal aRefusal) noexcept
		-> const char*
	{
		switch (aRefusal) {
		case native_appearance_precondition_refusal::none:
			return "none";
		case native_appearance_precondition_refusal::selected_diff_refused:
			return "selected_diff_refused";
		case native_appearance_precondition_refusal::selected_diff_budget_exhausted:
			return "selected_diff_budget_exhausted";
		case native_appearance_precondition_refusal::owner_focus_required:
			return "owner_focus_required";
		case native_appearance_precondition_refusal::style_hints_unavailable:
			return "style_hints_unavailable";
		case native_appearance_precondition_refusal::platform_not_cocoa:
			return "platform_not_cocoa";
		case native_appearance_precondition_refusal::native_style_unavailable:
			return "native_style_unavailable";
		case native_appearance_precondition_refusal::startup_scheme_not_light:
			return "startup_scheme_not_light";
		case native_appearance_precondition_refusal::global_scheme_not_light:
			return "global_scheme_not_light";
		case native_appearance_precondition_refusal::light_palette_unavailable:
			return "light_palette_unavailable";
		case native_appearance_precondition_refusal::fixture_thread_unavailable:
			return "fixture_thread_unavailable";
		case native_appearance_precondition_refusal::epoch_pair_mismatch:
			return "epoch_pair_mismatch";
		case native_appearance_precondition_refusal::evidence_paths_unavailable:
			return "evidence_paths_unavailable";
		case native_appearance_precondition_refusal::selected_diff_presentation_lost:
			return "selected_diff_presentation_lost";
		case native_appearance_precondition_refusal::comparison_not_visible:
			return "comparison_not_visible";
		case native_appearance_precondition_refusal::light_context_refused:
			return "light_context_refused";
		case native_appearance_precondition_refusal::initial_render_refused:
			return "initial_render_refused";
		case native_appearance_precondition_refusal::automated_budget_exhausted:
			return "automated_budget_exhausted";
		}
		return "unknown";
	}

	/// \brief Reports which half of the light-state context held.
	///
	/// \details `native_appearance_context_passed` is one conjunction of about
	/// forty terms, and it reported a single aggregate. A run that failed it
	/// said `0` and nothing else, which located the failure no better than not
	/// checking. The two halves are the ones that can fail for product reasons
	/// -- the epoch selectors' resolved pair, and the comparison surface's
	/// result -- so they are reported separately.
	struct native_appearance_context_detail
	{
		bool Epoch = false;
		bool Diff  = false;
		/// \brief The conversation selection the probe set up is still in place.
		bool Thread = false;
		/// \brief The window is active, frontmost, and holding its focus widget.
		bool Window = false;
		/// \brief Nothing overrode palette, style, font or stylesheet.
		bool Clean = false;
		bool All   = false;
	};

	[[nodiscard]] auto native_appearance_context_detail_of(
		const bpr::qt::workbench_window& aWindow,
		const automated_run&             aRun) -> native_appearance_context_detail
	{
		const auto* const view          = aWindow.conversation_view();
		const auto* const model         = aWindow.conversation_model();
		const auto* const control       = aWindow.epoch_selectors();
		const auto* const epochModel    = control->history_model();
		const auto* const leftSelector  = control->left_selector();
		const auto* const rightSelector = control->right_selector();
		const auto* const leftOid       = control->left_oid_editor();
		const auto* const rightOid      = control->right_oid_editor();
		const auto* const workbench     = aWindow.comparison_surface();

		const auto epochContextPreserved = aRun.Appearance.EpochLeft.isValid()
			&& aRun.Appearance.EpochRight.isValid()
			&& leftSelector->currentIndex()
				== aRun.Appearance.EpochLeft.row()
			&& rightSelector->currentIndex()
				== aRun.Appearance.EpochRight.row()
			&& epochModel->index(leftSelector->currentIndex(), 0)
				== aRun.Appearance.EpochLeft
			&& epochModel->index(rightSelector->currentIndex(), 0)
				== aRun.Appearance.EpochRight
			&& aRun.Appearance.EpochLeft.data(
											bpr::qt::epoch_history_model::identity_role)
					.toString()
				== aRun.Appearance.EpochLeftIdentity
			&& aRun.Appearance.EpochRight.data(
											 bpr::qt::epoch_history_model::identity_role)
					.toString()
				== aRun.Appearance.EpochRightIdentity
			&& leftOid->text() == aRun.Appearance.ExpectedEpochLeftOid
			&& rightOid->text() == aRun.Appearance.ExpectedEpochRightOid
			&& leftOid->isReadOnly() && rightOid->isReadOnly()
			&& control->whole_pr_action()->isChecked()
			&& epochModel->statistics().ModelResets
				== aRun.Appearance.InitialEpochModelResets
			&& !leftSelector->accessibleName().isEmpty()
			&& !leftSelector->accessibleDescription().isEmpty()
			&& !rightSelector->accessibleName().isEmpty()
			&& !rightSelector->accessibleDescription().isEmpty()
			&& !leftOid->accessibleName().isEmpty()
			&& !leftOid->accessibleDescription().isEmpty()
			&& !rightOid->accessibleName().isEmpty()
			&& !rightOid->accessibleDescription().isEmpty()
			&& !control->testAttribute(Qt::WA_SetPalette)
			&& !control->testAttribute(Qt::WA_SetStyle)
			&& !control->testAttribute(Qt::WA_SetFont)
			&& !leftSelector->testAttribute(Qt::WA_SetPalette)
			&& !rightSelector->testAttribute(Qt::WA_SetPalette)
			&& !leftOid->testAttribute(Qt::WA_SetPalette)
			&& !rightOid->testAttribute(Qt::WA_SetPalette)
			&& control->styleSheet().isEmpty()
			&& leftSelector->styleSheet().isEmpty()
			&& rightSelector->styleSheet().isEmpty()
			&& leftOid->styleSheet().isEmpty()
			&& rightOid->styleSheet().isEmpty();
		const auto diffContextPreserved = workbench != nullptr
			&& workbench->current_result() != nullptr
			&& workbench->selection() == aRun.Appearance.InitialDiffSelection
			&& workbench->status_text().startsWith(QStringLiteral("Diff ready"))
			&& !workbench->accessibleName().isEmpty()
			&& !workbench->left_pane()->accessibleDescription().isEmpty()
			&& !workbench->right_pane()->accessibleDescription().isEmpty()
			&& !workbench->detail_pane()->accessibleDescription().isEmpty()
			&& !workbench->testAttribute(Qt::WA_SetPalette)
			&& !workbench->testAttribute(Qt::WA_SetStyle)
			&& !workbench->testAttribute(Qt::WA_SetFont)
			&& workbench->styleSheet().isEmpty();

		const auto threadPreserved = aRun.Appearance.Thread.isValid()
			&& view->currentIndex() == aRun.Appearance.Thread
			&& view->selectionModel()->isSelected(aRun.Appearance.Thread)
			&& !view->isExpanded(aRun.Appearance.Thread)
			&& model->statistics().ModelResets
				== aRun.Appearance.InitialModelResets;
		const auto windowPreserved = aRun.Appearance.InitialWindowActive
			&& aRun.Appearance.InitialFocus != nullptr
			&& aRun.Appearance.InitialFocus->window() == &aWindow
			&& aWindow.isActiveWindow()
			&& QApplication::activeWindow() == &aWindow
			&& QApplication::focusWidget() == aRun.Appearance.InitialFocus;
		const auto presentationClean = QGuiApplication::platformName()
				== aRun.Appearance.InitialPlatformName
			&& QString::fromLatin1(
				   QApplication::style()->metaObject()->className())
				== aRun.Appearance.InitialStyleClass
			&& aWindow.statistics().GithubFullResets == 0U
			// Deliberately not `!testAttribute(WA_SetPalette)`. That term was
			// written when nothing composed an appearance profile, so the
			// window's palette could only have come from the platform and "no
			// palette was set" meant "nothing bypassed the model". Since
			// BPR-0183 the model sets the window's palette itself, which is the
			// opposite of a bypass, and the term became an assertion that the
			// feature is absent.
			//
			// The provenance question it was reaching for is answered better
			// and elsewhere: `APPEARANCE_APPLIED` reports `from-profile` by
			// comparing the window's palette against the profile's semantic
			// roles, which is a stronger claim than nobody having set one.
			// Style, font and stylesheet stay, because nothing legitimately
			// sets those on the window.
			&& !aWindow.testAttribute(Qt::WA_SetStyle)
			&& !aWindow.testAttribute(Qt::WA_SetFont)
			&& aWindow.styleSheet().isEmpty();
		return {
			.Epoch  = epochContextPreserved,
			.Diff   = diffContextPreserved,
			.Thread = threadPreserved,
			.Window = windowPreserved,
			.Clean  = presentationClean,
			.All    = epochContextPreserved && diffContextPreserved
				&& threadPreserved && windowPreserved && presentationClean,
		};
	}

	[[nodiscard]] auto native_appearance_context_passed(
		const bpr::qt::workbench_window& aWindow,
		const automated_run&             aRun) -> bool
	{
		return native_appearance_context_detail_of(aWindow, aRun).All;
	}

	[[nodiscard]] auto native_palette_readable(
		const QPalette& aPalette) noexcept -> bool
	{
		const auto contrast = [&aPalette](
								  const QPalette::ColorRole aBackground,
								  const QPalette::ColorRole aForeground) {
			return std::abs(
					   aPalette.color(aBackground).lightness()
					   - aPalette.color(aForeground).lightness())
				>= 80;
		};
		return contrast(QPalette::Window, QPalette::WindowText)
			&& contrast(QPalette::Base, QPalette::Text);
	}

	[[nodiscard]] auto native_palette_fingerprint(
		const QPalette& aPalette) -> QString
	{
		return aPalette.color(QPalette::Window).name(QColor::HexArgb)
			+ u':' + aPalette.color(QPalette::Base).name(QColor::HexArgb)
			+ u':' + aPalette.color(QPalette::Text).name(QColor::HexArgb)
			+ u':' + aPalette.color(QPalette::WindowText).name(QColor::HexArgb);
	}

	void settle_automated_events()
	{
		for (auto count = 0; count < 4; ++count) {
			QApplication::processEvents();
		}
	}

	[[nodiscard]] auto native_appearance_light_state_passed(
		const bpr::qt::workbench_window& aWindow,
		const automated_run&             aRun) -> bool
	{
		const auto* const hints = QGuiApplication::styleHints();
		return hints != nullptr && !aRun.Appearance.SignalObserved
			&& aRun.Appearance.InitialColorScheme == Qt::ColorScheme::Light
			&& aRun.Appearance.ObservedColorScheme == Qt::ColorScheme::Light
			&& aRun.Appearance.InitialGlobalColorScheme
			== Qt::ColorScheme::Light
			&& macos_global_color_scheme() == Qt::ColorScheme::Light
			&& hints->colorScheme() == Qt::ColorScheme::Light
			&& aWindow.palette() == aRun.Appearance.InitialPalette
			&& aWindow.epoch_selectors()->palette()
			== aRun.Appearance.InitialEpochPalette
			&& native_palette_readable(aWindow.epoch_selectors()->palette())
			&& aWindow.epoch_selectors()->statistics().AppearanceUpdates
			== aRun.Appearance.InitialEpochAppearanceUpdates
			&& native_appearance_context_passed(aWindow, aRun);
	}

	/// Whether the owner's focus has come back to the window the probe measures.
	///
	/// The one-shot dark measurement requires the window to be active, to be the
	/// application's active window, and to hold focus on the exact widget the
	/// Light baseline recorded. A person changing the appearance in System
	/// Settings necessarily surrenders all three, and cannot restore them within
	/// the half-second the settle counter allows, so measuring as soon as the
	/// schemes read Dark makes the attended procedure humanly impossible rather
	/// than merely strict. This is the same question the Light side already
	/// waits on, asked at the other end of the transition. BPR-0391.
	///
	/// The terms are the run's own baseline facts, not conditions waiting can
	/// change: `prepare_native_appearance_probe` refuses before the stage is
	/// entered unless the window was active with a focused widget, so a run that
	/// reaches here has both.
	[[nodiscard]] auto native_appearance_owner_returned(
		const bpr::qt::workbench_window& aWindow,
		const automated_run&             aRun) -> bool
	{
		return aRun.Appearance.InitialFocus != nullptr
			&& aWindow.isActiveWindow()
			&& QApplication::activeWindow() == &aWindow
			&& QApplication::focusWidget() == aRun.Appearance.InitialFocus;
	}

	[[nodiscard]] auto native_appearance_dark_state_passed(
		const bpr::qt::workbench_window& aWindow,
		const automated_run&             aRun) -> bool
	{
		const auto&       finalPalette       = aWindow.palette();
		const auto        initialWindow      = aRun.Appearance.InitialPalette.color(QPalette::Window).lightness();
		const auto        initialBase        = aRun.Appearance.InitialPalette.color(QPalette::Base).lightness();
		const auto        initialText        = aRun.Appearance.InitialPalette.color(QPalette::Text).lightness();
		const auto        finalWindow        = finalPalette.color(QPalette::Window).lightness();
		const auto        finalBase          = finalPalette.color(QPalette::Base).lightness();
		const auto        finalText          = finalPalette.color(QPalette::Text).lightness();
		const auto        initialEpoch       = aRun.Appearance.InitialEpochPalette;
		const auto        finalEpoch         = aWindow.epoch_selectors()->palette();
		const auto        initialEpochWindow = initialEpoch.color(QPalette::Window).lightness();
		const auto        initialEpochBase   = initialEpoch.color(QPalette::Base).lightness();
		const auto        initialEpochText   = initialEpoch.color(QPalette::Text).lightness();
		const auto        finalEpochWindow   = finalEpoch.color(QPalette::Window).lightness();
		const auto        finalEpochBase     = finalEpoch.color(QPalette::Base).lightness();
		const auto        finalEpochText     = finalEpoch.color(QPalette::Text).lightness();
		const auto* const workbench          = aWindow.comparison_surface();
		const auto&       finalDiffPalette   = workbench->palette();

		return aRun.Appearance.SignalObserved
			&& aRun.Appearance.InitialColorScheme == Qt::ColorScheme::Light
			&& aRun.Appearance.ObservedColorScheme == Qt::ColorScheme::Dark
			&& aRun.Appearance.InitialGlobalColorScheme
			== Qt::ColorScheme::Light
			&& aRun.Appearance.ObservedGlobalColorScheme
			== Qt::ColorScheme::Dark
			&& macos_global_color_scheme() == Qt::ColorScheme::Dark
			&& QGuiApplication::styleHints()->colorScheme()
			== Qt::ColorScheme::Dark
			&& finalWindow < initialWindow && finalBase < initialBase
			&& finalText > initialText && finalWindow < finalText
			&& finalBase < finalText
			&& finalEpochWindow < initialEpochWindow
			&& finalEpochBase < initialEpochBase
			&& finalEpochText > initialEpochText
			&& finalEpochWindow < finalEpochText
			&& finalEpochBase < finalEpochText
			&& native_palette_readable(finalEpoch)
			&& finalDiffPalette != aRun.Appearance.InitialDiffPalette
			&& native_palette_readable(finalDiffPalette)
			&& workbench->font() == aRun.Appearance.InitialDiffFont
			&& aWindow.epoch_selectors()->statistics().AppearanceUpdates
			> aRun.Appearance.InitialEpochAppearanceUpdates
			&& workbench->statistics().GeometryRebuilds
			== aRun.Appearance.InitialDiffGeometryRebuilds
			&& native_appearance_context_passed(aWindow, aRun);
	}

	/// \brief Whether the comparison is wholly inside the window and unclipped.
	///
	/// \details Replaces a `qobject_cast<QScrollArea*>(centralWidget())` that
	/// had been dead since BPR-0191 made the shell's central widget a plain
	/// `QWidget`. The guarded `ensureWidgetVisible` never ran, and measurement
	/// showed it had nothing to do: at the probe's 1280x1000 the comparison sits
	/// at 260,475 760x443 inside a 1280x918 central widget, fully contained and
	/// with its visible region covering its whole rect.
	///
	/// There is also no scroller it could have used. The shell's only
	/// `QScrollArea` holds the review header, is capped at 220 pixels, and does
	/// not contain the comparison; the comparison lives in a splitter that the
	/// layout always fits inside the central widget.
	///
	/// So the call is gone and the property it was reaching for is asserted
	/// instead. A cast inside an `if` cannot fail loudly, which is why nobody
	/// noticed for as long as nobody did.
	[[nodiscard]] auto comparison_is_wholly_visible(
		const bpr::qt::workbench_window& aWindow,
		const QWidget&                   aComparison) -> bool
	{
		const auto* const central = aWindow.centralWidget();
		if (central == nullptr) {
			return false;
		}
		const auto placed = QRect{
			aComparison.mapTo(central, QPoint{ 0, 0 }),
			aComparison.size(),
		};
		// [[BPR-1256]]. `visibleRegion()` leaves out what the widget's own
		// opaque children cover, so the comparison's shared scroll bar, 16
		// pixels wide under the Windows style the Linux rows use, read as
		// clipping. The comparison shows what it and its descendants show.
		auto shown = aComparison.visibleRegion();
		for (const auto* const child : aComparison.findChildren<QWidget*>()) {
			if (child->isVisible()) {
				shown += child->visibleRegion().translated(child->mapTo(&aComparison, QPoint{ 0, 0 }));
			}
		}
		return central->rect().contains(placed)
			&& shown.boundingRect() == aComparison.rect();
	}

	[[nodiscard]] auto prepare_native_appearance_probe(
		bpr::qt::workbench_window& aWindow,
		automated_run&             aRun)
		-> native_appearance_precondition_refusal
	{
		aRun.RenderSaved       = false;
		auto* const hints      = QGuiApplication::styleHints();
		auto* const view       = aWindow.conversation_view();
		auto* const model      = aWindow.conversation_model();
		auto* const control    = aWindow.epoch_selectors();
		auto* const epochModel = control->history_model();
		auto* const workbench  = aWindow.comparison_surface();
		const auto  thread     = model->index_for_id("review-thread:PRRT_fixture_1");
		const auto  leftEpoch  = epochModel->index(
			control->left_selector()->currentIndex(), 0);
		const auto rightEpoch = epochModel->index(
			control->right_selector()->currentIndex(), 0);
		if (hints != nullptr) {
			aRun.Appearance.InitialColorScheme  = hints->colorScheme();
			aRun.Appearance.ObservedColorScheme = hints->colorScheme();
		}
		aRun.Appearance.InitialGlobalColorScheme  = macos_global_color_scheme();
		aRun.Appearance.ObservedGlobalColorScheme = aRun.Appearance.InitialGlobalColorScheme;
		aRun.Appearance.InitialPalette            = aWindow.palette();
		aRun.Appearance.InitialPlatformName       = QGuiApplication::platformName();
		aRun.Appearance.InitialStyleClass         = QString::fromLatin1(
			QApplication::style()->metaObject()->className());
		const auto initialText  = aRun.Appearance.InitialPalette.color(QPalette::Text).lightness();
		const auto lightPalette = aRun.Appearance.InitialPalette.color(QPalette::Window).lightness()
				> initialText
			&& aRun.Appearance.InitialPalette.color(QPalette::Base).lightness()
				> initialText;
		if (hints == nullptr) {
			return native_appearance_precondition_refusal::style_hints_unavailable;
		}
		if (aRun.Appearance.InitialPlatformName != "cocoa") {
			return native_appearance_precondition_refusal::platform_not_cocoa;
		}
		if (aRun.Appearance.InitialStyleClass != "QMacStyle") {
			return native_appearance_precondition_refusal::native_style_unavailable;
		}
		if (hints->colorScheme() != Qt::ColorScheme::Light) {
			return native_appearance_precondition_refusal::startup_scheme_not_light;
		}
		if (aRun.Appearance.InitialGlobalColorScheme != Qt::ColorScheme::Light) {
			return native_appearance_precondition_refusal::global_scheme_not_light;
		}
		if (!lightPalette) {
			return native_appearance_precondition_refusal::light_palette_unavailable;
		}
		if (!thread.isValid()) {
			return native_appearance_precondition_refusal::fixture_thread_unavailable;
		}
		if (!leftEpoch.isValid() || !rightEpoch.isValid()
			|| aRun.Appearance.ExpectedEpochLeftOid.isEmpty()
			|| aRun.Appearance.ExpectedEpochRightOid.isEmpty()
			|| control->left_oid_editor()->text()
				!= aRun.Appearance.ExpectedEpochLeftOid
			|| control->right_oid_editor()->text()
				!= aRun.Appearance.ExpectedEpochRightOid
			|| !control->whole_pr_action()->isChecked()) {
			return native_appearance_precondition_refusal::epoch_pair_mismatch;
		}
		if (workbench == nullptr || workbench->current_result() == nullptr
			|| !workbench->selection().has_value()) {
			return native_appearance_precondition_refusal::
				selected_diff_presentation_lost;
		}
		if (!aRun.RenderPath.has_value()
			|| aRun.Appearance.EvidencePaths.Initial.isEmpty()
			|| aRun.Appearance.EvidencePaths.Changed.isEmpty()) {
			return native_appearance_precondition_refusal::
				evidence_paths_unavailable;
		}

		aRun.Appearance.Thread                        = QPersistentModelIndex{ thread };
		aRun.Appearance.InitialModelResets            = model->statistics().ModelResets;
		aRun.Appearance.EpochLeft                     = QPersistentModelIndex{ leftEpoch };
		aRun.Appearance.EpochRight                    = QPersistentModelIndex{ rightEpoch };
		aRun.Appearance.EpochLeftIdentity             = leftEpoch.data(
																	 bpr::qt::epoch_history_model::identity_role)
															.toString();
		aRun.Appearance.EpochRightIdentity            = rightEpoch.data(
																	  bpr::qt::epoch_history_model::identity_role)
															.toString();
		aRun.Appearance.InitialEpochModelResets       = epochModel->statistics().ModelResets;
		aRun.Appearance.InitialEpochPalette           = control->palette();
		aRun.Appearance.InitialEpochAppearanceUpdates = control->statistics().AppearanceUpdates;
		aRun.Appearance.InitialDiffSelection          = workbench->selection();
		aRun.Appearance.InitialDiffPalette            = workbench->palette();
		aRun.Appearance.ObservedDiffPalette           = workbench->palette();
		aRun.Appearance.InitialDiffFont               = workbench->font();
		aRun.Appearance.ObservedDiffFont              = workbench->font();
		view->setCurrentIndex(thread);
		view->selectionModel()->select(
			thread,
			QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
		view->collapse(thread);
		aWindow.resize(1'280, 1'000);
		workbench->left_pane()->setFocus(Qt::OtherFocusReason);
		settle_automated_events();
		if (!comparison_is_wholly_visible(aWindow, *workbench)) {
			return native_appearance_precondition_refusal::comparison_not_visible;
		}
		const auto geometryStatistics = workbench->statistics();
		aRun.Appearance.InitialDiffGeometryRebuilds
			= geometryStatistics.GeometryRebuilds;
		aRun.Appearance.InitialDiffGeometryHistorySize
			= geometryStatistics.GeometryRebuildHistorySize;
		aRun.Appearance.InitialDiffGeometryHistoryOverflow
			= geometryStatistics.GeometryRebuildHistoryOverflow;
		aRun.Appearance.InitialWindowActive = aWindow.isActiveWindow();
		aRun.Appearance.InitialFocus        = QApplication::focusWidget();
		if (!native_appearance_light_state_passed(aWindow, aRun)) {
			const auto contextDetail
				= native_appearance_context_detail_of(aWindow, aRun);
			const auto* const focus = QApplication::focusWidget();
			QTextStream{ stdout }
				<< "NATIVE_APPEARANCE_EPOCH_CONTEXT:"
				<< (QApplication::focusWidget()
					== aRun.Appearance.InitialFocus)
				<< ':'
				<< (control->palette()
					== aRun.Appearance.InitialEpochPalette)
				<< ':'
				<< native_palette_readable(control->palette()) << ':'
				<< (control->statistics().AppearanceUpdates
					== aRun.Appearance.InitialEpochAppearanceUpdates)
				<< ':'
				<< native_appearance_context_passed(aWindow, aRun) << '\n'
				<< "NATIVE_APPEARANCE_CONTEXT_DETAIL:" << contextDetail.Epoch
				<< ':' << contextDetail.Diff << ':' << contextDetail.Thread
				<< ':' << contextDetail.Window << ':' << contextDetail.Clean
				<< '\n'
				<< "NATIVE_APPEARANCE_FOCUS:"
				<< aWindow.isActiveWindow() << ':' << view->isVisible() << ':'
				<< control->isVisible() << ':'
				<< control->right_oid_editor()->isVisible() << ':'
				<< (focus != nullptr
						? QString::fromLatin1(
							  focus->metaObject()->className())
						: QStringLiteral("none"))
				<< ':'
				<< (focus != nullptr
						? focus->objectName()
						: QStringLiteral("none"))
				<< ':' << static_cast<int>(view->focusPolicy()) << '\n';
			return native_appearance_precondition_refusal::light_context_refused;
		}

		auto initialCapture                       = capture_normalized_render(aWindow);
		aRun.Appearance.InitialCaptureDisposition = initialCapture.Disposition;
		if (
			initialCapture.Image.isNull()
			|| !native_appearance_light_state_passed(aWindow, aRun)) {
			return native_appearance_precondition_refusal::initial_render_refused;
		}
		aRun.Appearance.InitialRender = std::move(initialCapture.Image);

		QTextStream stream{ stdout };
		stream << "NATIVE_APPEARANCE_READY:"
			   << color_scheme_name(aRun.Appearance.InitialColorScheme) << '\n'
			   << "NATIVE_APPEARANCE_GLOBAL_READY:"
			   << color_scheme_name(
					  aRun.Appearance.InitialGlobalColorScheme)
			   << '\n';
		stream.flush();
		return native_appearance_precondition_refusal::none;
	}

	template <typename Identity>
	[[nodiscard]] auto diff_evidence_identity_hex(
		const Identity& aIdentity) -> QString
	{
		static constexpr auto digits  = std::string_view{ "0123456789abcdef" };
		auto                  encoded = QByteArray{ };
		for (const auto byte : aIdentity.bytes()) {
			encoded.append(digits[byte >> 4U]);
			encoded.append(digits[byte & 0x0FU]);
		}
		return QString::fromLatin1(encoded);
	}

	template <typename Identity>
	[[nodiscard]] auto diff_evidence_json_identity(
		const std::optional<Identity>& aIdentity) -> QString
	{
		return aIdentity.has_value()
			? QStringLiteral("\"") + diff_evidence_identity_hex(*aIdentity)
				+ QStringLiteral("\"")
			: QStringLiteral("null");
	}

	[[nodiscard]] auto diff_evidence_json_string(QString aValue) -> QString
	{
		aValue.replace(u'\\', QStringLiteral("\\\\"));
		aValue.replace(u'\"', QStringLiteral("\\\""));
		aValue.replace(u'\n', QStringLiteral("\\n"));
		aValue.replace(u'\r', QStringLiteral("\\r"));
		return QStringLiteral("\"") + aValue + QStringLiteral("\"");
	}

	[[nodiscard]] auto send_diff_evidence_wheel(
		QWidget&      aSurface,
		const QPoint& aPixel) -> bool
	{
		auto event = QWheelEvent{
			QPointF{ 8.0, 8.0 },
			QPointF{ 8.0, 8.0 },
			aPixel,
			{ },
			Qt::NoButton,
			Qt::NoModifier,
			Qt::NoScrollPhase,
			false,
		};
		event.ignore();
		QCoreApplication::sendEvent(&aSurface, &event);
		return event.isAccepted();
	}

	void send_diff_evidence_click(
		QWidget&       aSurface,
		const QPointF& aPosition)
	{
		auto press = QMouseEvent{
			QEvent::MouseButtonPress,
			aPosition,
			aPosition,
			aPosition,
			Qt::LeftButton,
			Qt::LeftButton,
			Qt::NoModifier,
		};
		auto release = QMouseEvent{
			QEvent::MouseButtonRelease,
			aPosition,
			aPosition,
			aPosition,
			Qt::LeftButton,
			Qt::NoButton,
			Qt::NoModifier,
		};
		QCoreApplication::sendEvent(&aSurface, &press);
		QCoreApplication::sendEvent(&aSurface, &release);
	}

	/// \brief [[BPR-1340]]. A left-button drag on `aWidget` from `aFrom` to
	/// `aTo`, delivered to its top-level window as the platform delivers a
	/// pointer: the window picks the widget under the press and keeps sending
	/// it the moves and the release, through every filter on the way.
	void send_window_drag(QWidget& aWidget, const QPoint& aFrom, const QPoint& aTo)
	{
		auto* const top    = aWidget.window();
		auto* const target = top != nullptr ? top->windowHandle() : nullptr;
		if (target == nullptr) {
			return;
		}
		const auto sendMouseEvent = [&](const QEvent::Type aType, const QPoint& aAt, const Qt::MouseButton aButton, const Qt::MouseButtons aButtons) {
			const auto local = QPointF{ aWidget.mapTo(top, aAt) };
			auto       event = QMouseEvent{ aType, local, local, QPointF{ aWidget.mapToGlobal(aAt) }, aButton, aButtons, Qt::NoModifier };
			QCoreApplication::sendEvent(target, &event);
		};
		sendMouseEvent(QEvent::MouseMove, aFrom, Qt::NoButton, Qt::NoButton);
		sendMouseEvent(QEvent::MouseButtonPress, aFrom, Qt::LeftButton, Qt::LeftButton);
		constexpr auto steps = 4;
		for (auto step = 1; step <= steps; ++step) {
			const auto at = aFrom + ((aTo - aFrom) * step) / steps;
			sendMouseEvent(QEvent::MouseMove, at, Qt::NoButton, Qt::LeftButton);
		}
		sendMouseEvent(QEvent::MouseButtonRelease, aTo, Qt::LeftButton, Qt::NoButton);
	}

	[[nodiscard]] auto capture_diff_interaction_evidence(
		bpr::qt::workbench_window&             aWindow,
		const std::optional<std::string_view>& aRawDirectory) -> bool
	{
		auto       failureReported = false;
		const auto fail            = [&failureReported](const QString& aPredicate) -> bool {
			if (!failureReported) {
				auto stream = QTextStream{ stdout };
				stream << "DIFF_INTERACTION_FAILURE:" << aPredicate << '\n';
				stream.flush();
				failureReported = true;
			}
			return false;
		};
		if (!aRawDirectory.has_value() || aRawDirectory->empty()) {
			return fail(QStringLiteral("evidence-directory-missing"));
		}
		const auto directoryPath = QString::fromUtf8(
			aRawDirectory->data(), static_cast<qsizetype>(aRawDirectory->size()));
		if (!QDir{ }.mkpath(directoryPath)) {
			return fail(QStringLiteral("evidence-directory-create"));
		}
		const auto     directory     = QDir{ directoryPath };
		constexpr auto evidenceFiles = std::array<std::string_view, 21>{
			"appearance-at-capture.json",
			"interaction-trace.jsonl",
			"01-selected-composition.png",
			"02-matching-early.png",
			"03-matching-late.png",
			"04-left-pane-input.png",
			"05-insertion-early.png",
			"06-insertion-late.png",
			"07-matching-continuation.png",
			"08-insertion-reversed.png",
			"09-right-pane-input.png",
			"10-divider-input.png",
			"11-deletion-early.png",
			"12-deletion-late.png",
			"13-replacement-early.png",
			"14-replacement-late.png",
			"15-other-ribbon-selected.png",
			"16-ribbon-selection.png",
			"17-divider-resized.png",
			"18-comparison-start.png",
			"19-comparison-end.png",
		};
		auto staleEvidenceRemovalFailed = false;
		for (const auto evidenceFile : evidenceFiles) {
			const auto fileName = QString::fromLatin1(
				evidenceFile.data(), static_cast<qsizetype>(evidenceFile.size()));
			const auto filePath = directory.filePath(fileName);
			if (QFile::exists(filePath) && !QFile::remove(filePath)) {
				staleEvidenceRemovalFailed = true;
			}
		}
		if (staleEvidenceRemovalFailed) {
			return fail(QStringLiteral("stale-evidence-remove"));
		}
		auto trace = QFile{
			directory.filePath(QStringLiteral("interaction-trace.jsonl"))
		};
		if (!trace.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
			return fail(QStringLiteral("interaction-trace-open"));
		}

		auto* const workbench = aWindow.comparison_surface();
		if (workbench == nullptr || workbench->current_result() == nullptr
			|| !workbench->current_context().has_value()
			|| !workbench->selection().has_value()) {
			return fail(QStringLiteral("initial-workbench-state"));
		}
		auto* const vertical = workbench->findChild<QSplitter*>(
			QStringLiteral("diffWorkbenchVerticalSplitter"));
		if (vertical == nullptr) {
			return fail(QStringLiteral("vertical-splitter-missing"));
		}
		// Records the appearance the frames are taken under, next to the
		// frames. The end-of-run APPEARANCE_APPLIED marker cannot serve: the
		// appearance-gesture assertion deliberately dispatches an explicit
		// dark mode later in the same process to prove a gesture reaches
		// presentation, so the marker reports a mode adopted after every
		// raster here was written. BPR-0201 spent an investigation on that
		// gap, reading a light capture beside a dark marker as a composition
		// defect when the two were describing different moments.
		{
			auto stamp = QFile{
				directory.filePath(QStringLiteral("appearance-at-capture.json"))
			};
			if (!stamp.open(
					QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
				return fail(QStringLiteral("appearance-stamp-open"));
			}
			auto out = QTextStream{ &stamp };
			out << "{\"base\":\""
				<< aWindow.palette().color(QPalette::Base).name()
				<< "\",\"highlight\":\""
				<< aWindow.palette().color(QPalette::Highlight).name()
				<< "\",\"window_text\":\""
				<< aWindow.palette().color(QPalette::WindowText).name()
				<< "\"}\n";
			out.flush();
			if (stamp.error() != QFileDevice::NoError) {
				return fail(QStringLiteral("appearance-stamp-write"));
			}

			// And the stamp is held to the pixels, so it cannot drift into
			// describing an appearance the panes are not painting. Sampling
			// the commonest colour rather than one point keeps a band or a
			// glyph from deciding the answer.
			auto* const pane = workbench->left_pane();
			if (pane == nullptr) {
				return fail(QStringLiteral("appearance-pane-missing"));
			}
			const auto raster = pane->viewport()->grab().toImage();
			auto       tally  = std::map<QRgb, int>{ };
			for (auto y = 0; y < raster.height(); ++y) {
				for (auto x = 0; x < raster.width(); ++x) {
					++tally[raster.pixel(x, y)];
				}
			}
			if (tally.empty()) {
				return fail(QStringLiteral("appearance-raster-empty"));
			}
			const auto commonest = std::ranges::max_element(
				tally, { }, [](const auto& aEntry) { return aEntry.second; });
			if (QColor{ commonest->first }
				!= aWindow.palette().color(QPalette::Base)) {
				// The divergent pixel's identity is the diagnosis on a style
				// that paints its own chrome inside the viewport, so the
				// failure names what it saw beside what it expected, with each
				// colour's share of the grab (BPR-0475).
				const auto base = aWindow.palette().color(QPalette::Base);
				const auto baseCount
					= tally.contains(base.rgb()) ? tally.at(base.rgb()) : 0;
				const auto total = static_cast<double>(raster.width())
					* static_cast<double>(raster.height());
				return fail(
					QStringLiteral("appearance-raster-palette observed=%1 "
								   "share=%2% expected=%3 expected-share=%4%")
						.arg(QColor{ commonest->first }.name())
						.arg(commonest->second * 100.0 / total, 0, 'f', 1)
						.arg(base.name())
						.arg(baseCount * 100.0 / total, 0, 'f', 1));
			}
		}

		auto* const controller = workbench->scroll_controller();
		const auto& alignment  = workbench->current_result()->Alignment;
		const auto  findFirst  = [&alignment](const bpr::core::alignment_kind aKind)
			-> const bpr::core::alignment_segment* {
			const auto found = std::ranges::find_if(
				alignment.Segments,
				[aKind](const auto& aSegment) { return aSegment.Kind == aKind; });
			return found != alignment.Segments.end() ? &*found : nullptr;
		};
		const auto findLast = [&alignment](const bpr::core::alignment_kind aKind)
			-> const bpr::core::alignment_segment* {
			const auto found = std::ranges::find_if(
				alignment.Segments.rbegin(),
				alignment.Segments.rend(),
				[aKind](const auto& aSegment) { return aSegment.Kind == aKind; });
			return found != alignment.Segments.rend() ? &*found : nullptr;
		};
		const auto* const matching    = findLast(bpr::core::alignment_kind::equal);
		const auto* const replacement = findFirst(
			bpr::core::alignment_kind::replacement);
		const auto* const deletion  = findFirst(bpr::core::alignment_kind::left_only);
		const auto* const insertion = findFirst(bpr::core::alignment_kind::right_only);
		if (matching == nullptr) {
			return fail(QStringLiteral("alignment-matching-missing"));
		}
		if (replacement == nullptr) {
			return fail(QStringLiteral("alignment-replacement-missing"));
		}
		if (deletion == nullptr) {
			return fail(QStringLiteral("alignment-deletion-missing"));
		}
		if (insertion == nullptr) {
			return fail(QStringLiteral("alignment-insertion-missing"));
		}

		const auto initialContext = *workbench->current_context();
		const auto initialStats   = workbench->statistics();
		const auto capture        = [&](const std::string_view aStep) {
			// [[BPR-1102]]. The link map has a frame only once the panes'
			// time-sliced measurement completes, and a resize restarts it. Four
			// passes are enough where a 4 ms batch measures the whole fixture;
			// on the Windows Debug build a batch measures at most 32 lines. Wait
			// for the measurement itself, bounded, then drain as before, as
			// [[BPR-1033]]'s capture does. An expiry reads geometry_pending=1
			// in the facts below.
			const auto measuring = std::chrono::steady_clock::now();
			while (workbench->geometry_pending()
				   && std::chrono::steady_clock::now() - measuring < std::chrono::seconds{ 5 }) {
				QApplication::processEvents();
			}
			settle_automated_events();
			const auto step = QString::fromLatin1(
				aStep.data(), static_cast<qsizetype>(aStep.size()));
			const auto& retained  = controller->current_frame();
			const auto& rendered  = workbench->link_map()->current_frame();
			const auto& selection = workbench->selection();
			if (!retained.has_value() || !rendered.has_value()
				|| !workbench->current_context().has_value()
				|| !selection.has_value()) {
				fail(QStringLiteral("capture-state"));
				// [[BPR-1102]]. One term per clause, then what the frames wait
				// on, printed after the marker so every earlier line keeps its
				// place.
				const auto  pending = workbench->statistics();
				const auto* linkMap = workbench->link_map();
				auto        facts   = QTextStream{ stdout };
				facts << "DIFF_INTERACTION_CAPTURE_STATE_FACTS: step=" << step
					  << " retained_frame=" << retained.has_value()
					  << " link_map_frame=" << rendered.has_value()
					  << " context=" << workbench->current_context().has_value()
					  << " selection=" << selection.has_value()
					  << " geometry_pending=" << workbench->geometry_pending()
					  << " geometry_rebuilds=" << pending.GeometryRebuilds
					  << " geometry_failures=" << pending.GeometryFailures
					  << " measurement_batches=" << pending.MeasurementBatches
					  << " measurement_restarts=" << pending.MeasurementRestarts
					  << " max_batch_lines=" << pending.MaximumMeasurementBatchLines
					  << " link_map=visible:" << linkMap->isVisible() << ",size:"
					  << linkMap->width() << 'x' << linkMap->height()
					  << ",links:" << linkMap->visible_links().size() << '\n';
				facts.flush();
				return false;
			}
			const auto imageName = step + QStringLiteral(".png");
			if (!aWindow.grab().save(directory.filePath(imageName), "PNG")) {
				return fail(QStringLiteral("capture-image-write"));
			}
			const auto& frame         = *retained;
			const auto  stats         = workbench->statistics();
			const auto  linkStats     = workbench->link_map()->statistics();
			const auto  splitterSizes = vertical->sizes();
			if (splitterSizes.size() != 2) {
				return fail(QStringLiteral("capture-splitter-shape"));
			}
			auto stream = QTextStream{ &trace };
			stream << "{\"step\":" << diff_evidence_json_string(step) << ','
				   << "\"render_file\":" << diff_evidence_json_string(imageName)
				   << ",\"qt_platform\":"
				   << diff_evidence_json_string(QGuiApplication::platformName())
				   << ",\"qt_style\":"
				   << diff_evidence_json_string(QString::fromLatin1(
						  QApplication::style()->metaObject()->className()))
				   << ",\"device_pixel_ratio\":"
				   << QString::number(aWindow.devicePixelRatioF(), 'f', 6)
				   << ",\"font_family\":"
				   << diff_evidence_json_string(aWindow.font().family())
				   << ",\"font_point_size\":"
				   << QString::number(aWindow.font().pointSizeF(), 'f', 6)
				   << ",\"window_width\":" << aWindow.width()
				   << ",\"window_height\":" << aWindow.height()
				   << ",\"comparison_position\":"
				   << QString::number(frame.Position, 'f', 6)
				   << ",\"active_segment_id\":"
				   << diff_evidence_json_identity(frame.Segment)
				   << ",\"left_projected_document_y\":"
				   << QString::number(frame.Left.ProjectedDocumentY, 'f', 6)
				   << ",\"right_projected_document_y\":"
				   << QString::number(frame.Right.ProjectedDocumentY, 'f', 6)
				   << ",\"left_requested_origin_y\":"
				   << QString::number(frame.Left.DocumentOriginY, 'f', 6)
				   << ",\"right_requested_origin_y\":"
				   << QString::number(frame.Right.DocumentOriginY, 'f', 6)
				   << ",\"left_applied_origin_y\":"
				   << QString::number(rendered->Left.DocumentOriginY, 'f', 6)
				   << ",\"right_applied_origin_y\":"
				   << QString::number(rendered->Right.DocumentOriginY, 'f', 6)
				   << ",\"left_leading_clamped\":"
				   << (frame.Left.LeadingClamped ? "true" : "false")
				   << ",\"left_trailing_clamped\":"
				   << (frame.Left.TrailingClamped ? "true" : "false")
				   << ",\"right_leading_clamped\":"
				   << (frame.Right.LeadingClamped ? "true" : "false")
				   << ",\"right_trailing_clamped\":"
				   << (frame.Right.TrailingClamped ? "true" : "false")
				   << ",\"selected_group_id\":"
				   << diff_evidence_json_identity(selection->Group)
				   << ",\"selected_segment_id\":"
				   << diff_evidence_json_identity(selection->Segment)
				   << ",\"visible_ribbon_count\":"
				   << static_cast<qulonglong>(workbench->link_map()->visible_links().size())
				   << ",\"link_map_width\":" << workbench->link_map()->width()
				   << ",\"link_map_height\":" << workbench->link_map()->height()
				   << ",\"link_map_visible\":"
				   << (workbench->link_map()->isVisible() ? "true" : "false")
				   << ",\"comparison_viewport_height\":"
				   << workbench->left_pane()->viewport()->height()
				   << ",\"detail_viewport_height\":"
				   << workbench->detail_pane()->viewport()->height()
				   << ",\"vertical_splitter_top_size\":" << splitterSizes.front()
				   << ",\"vertical_splitter_detail_size\":" << splitterSizes.back()
				   << ",\"link_map_retained_changes\":"
				   << static_cast<qulonglong>(linkStats.RetainedChangedEntries)
				   << ",\"link_map_candidate_entries\":"
				   << static_cast<qulonglong>(linkStats.LastCandidateEntries)
				   << ",\"link_map_frame_updates\":" << linkStats.FrameUpdates
				   << ",\"link_map_selection_callbacks\":"
				   << linkStats.SelectionCallbacks
				   << ",\"link_map_rejected_frames\":"
				   << linkStats.RejectedStaleFrames
				   << ",\"geometry_generation\":" << stats.GeometryRebuilds
				   << ",\"semantic_diff_generation\":"
				   << workbench->current_context()->Generation.value()
				   << ",\"semantic_index_adoptions\":" << stats.SemanticIndexAdoptions
				   << "}\n";
			stream.flush();
			return trace.error() == QFileDevice::NoError
				? true
				: fail(QStringLiteral("capture-trace-write"));
		};

		if (!capture("01-selected-composition")) {
			return fail(QStringLiteral("capture-selected-composition"));
		}
		if (!controller->reveal_segment(matching->Id, 0.2)) {
			return fail(QStringLiteral("matching-early-reveal"));
		}
		if (!controller->current_frame().has_value()) {
			return fail(QStringLiteral("matching-early-frame"));
		}
		const auto matchingEarly = *controller->current_frame();
		if (!capture("02-matching-early")) {
			return fail(QStringLiteral("capture-matching-early"));
		}
		if (!controller->reveal_segment(matching->Id, 0.8)) {
			return fail(QStringLiteral("matching-late-reveal"));
		}
		if (!controller->current_frame().has_value()) {
			return fail(QStringLiteral("matching-late-frame"));
		}
		const auto matchingLate = *controller->current_frame();
		if (matchingLate.Left.ProjectedDocumentY
			<= matchingEarly.Left.ProjectedDocumentY) {
			return fail(QStringLiteral("matching-left-projection-stationary"));
		}
		if (matchingLate.Right.ProjectedDocumentY
			<= matchingEarly.Right.ProjectedDocumentY) {
			return fail(QStringLiteral("matching-right-projection-stationary"));
		}
		if (!capture("03-matching-late")) {
			return fail(QStringLiteral("capture-matching-late"));
		}

		const auto inputOrigin = controller->maximum_position() * 0.45;
		controller->set_position(inputOrigin);
		if (!send_diff_evidence_wheel(
				*workbench->left_pane()->viewport(), QPoint{ 0, -32 })) {
			return fail(QStringLiteral("left-pane-wheel-rejected"));
		}
		const auto leftInputPosition = controller->position();
		// The receiver-equivalence steps below compare the right pane and the
		// divider against this value. Require the wheel to have actually moved
		// the retained position first, otherwise all three receivers would
		// agree trivially at the origin even if none of them handled the event.
		if (leftInputPosition <= inputOrigin) {
			return fail(QStringLiteral("left-pane-wheel-stationary"));
		}
		if (!capture("04-left-pane-input")) {
			return fail(QStringLiteral("capture-left-pane-input"));
		}

		if (!controller->reveal_segment(insertion->Id, 0.2)) {
			return fail(QStringLiteral("insertion-early-reveal"));
		}
		if (!controller->current_frame().has_value()) {
			return fail(QStringLiteral("insertion-early-frame"));
		}
		const auto insertionEarly = *controller->current_frame();
		if (!capture("05-insertion-early")) {
			return fail(QStringLiteral("capture-insertion-early"));
		}
		if (!controller->reveal_segment(insertion->Id, 0.8)) {
			return fail(QStringLiteral("insertion-late-reveal"));
		}
		if (!controller->current_frame().has_value()) {
			return fail(QStringLiteral("insertion-late-frame"));
		}
		const auto insertionLate = *controller->current_frame();
		if (std::abs(insertionLate.Left.ProjectedDocumentY
					 - insertionEarly.Left.ProjectedDocumentY)
			> 0.000'001) {
			return fail(QStringLiteral("insertion-left-projection-moved"));
		}
		if (insertionLate.Right.ProjectedDocumentY
			<= insertionEarly.Right.ProjectedDocumentY) {
			return fail(QStringLiteral("insertion-right-projection-stationary"));
		}
		if (!capture("06-insertion-late")) {
			return fail(QStringLiteral("capture-insertion-late"));
		}
		const auto insertionIterator = std::ranges::find(
			alignment.Segments,
			insertion->Id,
			[](const auto& aSegment) { return aSegment.Id; });
		if (insertionIterator == alignment.Segments.end()) {
			return fail(QStringLiteral("insertion-segment-not-indexed"));
		}
		const auto continuation = std::ranges::find_if(
			insertionIterator + 1,
			alignment.Segments.end(),
			[](const auto& aSegment) {
				return aSegment.Kind == bpr::core::alignment_kind::equal;
			});
		if (continuation == alignment.Segments.end()) {
			return fail(QStringLiteral("insertion-continuation-missing"));
		}
		if (!controller->reveal_segment(continuation->Id, 0.25)) {
			return fail(QStringLiteral("insertion-continuation-reveal"));
		}
		if (!capture("07-matching-continuation")) {
			return fail(QStringLiteral("capture-matching-continuation"));
		}
		if (!controller->reveal_segment(insertion->Id, 0.8)) {
			return fail(QStringLiteral("insertion-reverse-late-reveal"));
		}
		if (!controller->reveal_segment(insertion->Id, 0.2)) {
			return fail(QStringLiteral("insertion-reverse-early-reveal"));
		}
		if (!controller->current_frame().has_value()) {
			return fail(QStringLiteral("insertion-reversed-frame"));
		}
		const auto insertionReversed = *controller->current_frame();
		if (std::abs(insertionReversed.Left.ProjectedDocumentY
					 - insertionEarly.Left.ProjectedDocumentY)
			> 0.000'001) {
			return fail(QStringLiteral("insertion-reversed-left-mismatch"));
		}
		if (std::abs(insertionReversed.Right.ProjectedDocumentY
					 - insertionEarly.Right.ProjectedDocumentY)
			> 0.000'001) {
			return fail(QStringLiteral("insertion-reversed-right-mismatch"));
		}
		if (!capture("08-insertion-reversed")) {
			return fail(QStringLiteral("capture-insertion-reversed"));
		}

		controller->set_position(inputOrigin);
		if (!send_diff_evidence_wheel(
				*workbench->right_pane()->viewport(), QPoint{ 0, -32 })) {
			return fail(QStringLiteral("right-pane-wheel-rejected"));
		}
		const auto rightInputPosition = controller->position();
		if (std::abs(rightInputPosition - leftInputPosition) > 0.000'001) {
			return fail(QStringLiteral("right-pane-wheel-not-equivalent"));
		}
		if (rightInputPosition <= inputOrigin) {
			return fail(QStringLiteral("right-pane-wheel-stationary"));
		}
		if (!capture("09-right-pane-input")) {
			return fail(QStringLiteral("capture-right-pane-input"));
		}
		controller->set_position(inputOrigin);
		if (std::abs(controller->position() - inputOrigin) > 0.000'001) {
			return fail(QStringLiteral("divider-wheel-origin-mismatch"));
		}
		if (!send_diff_evidence_wheel(*workbench->link_map(), QPoint{ 0, -32 })) {
			return fail(QStringLiteral("divider-wheel-rejected"));
		}
		const auto dividerInputPosition = controller->position();
		if (std::abs(dividerInputPosition - leftInputPosition) > 0.000'001) {
			return fail(QStringLiteral("divider-wheel-not-equivalent"));
		}
		if (dividerInputPosition <= inputOrigin) {
			return fail(QStringLiteral("divider-wheel-stationary"));
		}
		if (!capture("10-divider-input")) {
			return fail(QStringLiteral("capture-divider-input"));
		}

		if (!controller->reveal_segment(deletion->Id, 0.2)) {
			return fail(QStringLiteral("deletion-early-reveal"));
		}
		if (!controller->current_frame().has_value()) {
			return fail(QStringLiteral("deletion-early-frame"));
		}
		const auto deletionEarly = *controller->current_frame();
		if (!capture("11-deletion-early")) {
			return fail(QStringLiteral("capture-deletion-early"));
		}
		if (!controller->reveal_segment(deletion->Id, 0.8)) {
			return fail(QStringLiteral("deletion-late-reveal"));
		}
		if (!controller->current_frame().has_value()) {
			return fail(QStringLiteral("deletion-late-frame"));
		}
		const auto deletionLate = *controller->current_frame();
		if (deletionLate.Left.ProjectedDocumentY
			<= deletionEarly.Left.ProjectedDocumentY) {
			return fail(QStringLiteral("deletion-left-projection-stationary"));
		}
		if (std::abs(deletionLate.Right.ProjectedDocumentY
					 - deletionEarly.Right.ProjectedDocumentY)
			> 0.000'001) {
			return fail(QStringLiteral("deletion-right-projection-moved"));
		}
		if (!capture("12-deletion-late")) {
			return fail(QStringLiteral("capture-deletion-late"));
		}

		if (!controller->reveal_segment(replacement->Id, 0.2)) {
			return fail(QStringLiteral("replacement-early-reveal"));
		}
		if (!controller->current_frame().has_value()) {
			return fail(QStringLiteral("replacement-early-frame"));
		}
		const auto replacementEarly = *controller->current_frame();
		if (!capture("13-replacement-early")) {
			return fail(QStringLiteral("capture-replacement-early"));
		}
		if (!controller->reveal_segment(replacement->Id, 0.8)) {
			return fail(QStringLiteral("replacement-late-reveal"));
		}
		if (!controller->current_frame().has_value()) {
			return fail(QStringLiteral("replacement-late-frame"));
		}
		const auto replacementLate = *controller->current_frame();
		const auto leftAdvance     = replacementLate.Left.ProjectedDocumentY
			- replacementEarly.Left.ProjectedDocumentY;
		const auto rightAdvance = replacementLate.Right.ProjectedDocumentY
			- replacementEarly.Right.ProjectedDocumentY;
		if (leftAdvance <= 0.0) {
			return fail(QStringLiteral("replacement-left-projection-stationary"));
		}
		if (rightAdvance <= leftAdvance) {
			return fail(QStringLiteral("replacement-right-projection-not-greater"));
		}
		if (!capture("14-replacement-late")) {
			return fail(QStringLiteral("capture-replacement-late"));
		}

		if (!controller->reveal_segment(replacement->Id, 0.5)) {
			return fail(QStringLiteral("replacement-center-reveal"));
		}
		settle_automated_events();
		const auto visible  = workbench->link_map()->visible_links();
		const auto ribbonIt = std::ranges::find(
			visible,
			replacement->Id,
			[](const bpr::qt::visible_diff_link& aLink) {
				return aLink.Identity.Segment;
			});
		if (ribbonIt == visible.end()) {
			return fail(QStringLiteral("replacement-ribbon-missing"));
		}
		if (ribbonIt->Path.isEmpty()) {
			return fail(QStringLiteral("replacement-ribbon-path-empty"));
		}
		const auto& ribbon = *ribbonIt;

		// The replacement is the fixture's first group and the workbench
		// selects it when it publishes, so clicking it from that state would
		// pass even if selection replacement were broken. Move the selection to
		// a different visible group first and require the click to replace it.
		const auto otherIt = std::ranges::find_if(
			visible, [&ribbon](const bpr::qt::visible_diff_link& aLink) {
				return aLink.Identity.Group != ribbon.Identity.Group
					&& !aLink.Path.isEmpty();
			});
		if (otherIt == visible.end()) {
			return fail(QStringLiteral("other-ribbon-missing"));
		}
		const auto& otherLink  = *otherIt;
		const auto  otherPoint = otherLink.Path.boundingRect().center();
		if (!otherLink.Path.contains(otherPoint)) {
			return fail(QStringLiteral("other-ribbon-center-outside"));
		}
		send_diff_evidence_click(*workbench->link_map(), otherPoint);
		settle_automated_events();
		if (!workbench->selection().has_value()) {
			return fail(QStringLiteral("other-ribbon-selection-missing"));
		}
		if (workbench->selection()->Group != otherLink.Identity.Group) {
			return fail(QStringLiteral("other-ribbon-selection-mismatch"));
		}
		if (workbench->selection()->Group == ribbon.Identity.Group) {
			return fail(QStringLiteral("other-ribbon-selection-not-distinct"));
		}
		if (!capture("15-other-ribbon-selected")) {
			return fail(QStringLiteral("capture-other-ribbon-selected"));
		}

		const auto point = ribbon.Path.boundingRect().center();
		if (!ribbon.Path.contains(point)) {
			return fail(QStringLiteral("replacement-ribbon-center-outside"));
		}
		const auto callbacksBeforeClick
			= workbench->link_map()->statistics().SelectionCallbacks;
		send_diff_evidence_click(*workbench->link_map(), point);
		settle_automated_events();
		if (!workbench->selection().has_value()) {
			return fail(QStringLiteral("replacement-ribbon-selection-missing"));
		}
		if (workbench->selection()->Group != ribbon.Identity.Group) {
			return fail(QStringLiteral("replacement-ribbon-selection-mismatch"));
		}
		if (!workbench->link_map()->selected().has_value()) {
			return fail(QStringLiteral("link-map-selection-missing"));
		}
		if (workbench->link_map()->selected()->Group
			!= workbench->selection()->Group) {
			return fail(QStringLiteral("link-map-selection-mismatch"));
		}
		if (workbench->link_map()->statistics().SelectionCallbacks
			!= callbacksBeforeClick + 1U) {
			return fail(QStringLiteral("ribbon-selection-callback-count"));
		}
		// [[BPR-1334]]. Line details follows the selection to its line.
		if (!line_details_show_selection(*workbench)) {
			return fail(QStringLiteral("ribbon-selection-detail-missing"));
		}
		if (!capture("16-ribbon-selection")) {
			return fail(QStringLiteral("capture-ribbon-selection"));
		}

		// [[BPR-1334]]. Line details is shown by default, so the splitter
		// that bounds it is there to drag without a review-details gesture.
		if (!workbench->line_details_visible()) {
			return fail(QStringLiteral("line-details-hidden-by-default"));
		}
		const auto selectionBeforeResize  = workbench->selection();
		const auto statisticsBeforeResize = workbench->statistics();
		const auto sizes                  = vertical->sizes();
		if (sizes.size() != 2) {
			return fail(QStringLiteral("vertical-splitter-shape"));
		}
		const auto total = std::accumulate(sizes.begin(), sizes.end(), 0);
		if (total <= 0) {
			return fail(QStringLiteral("vertical-splitter-empty"));
		}
		auto minimumTop = 0;
		auto maximumTop = 0;
		vertical->getRange(1, &minimumTop, &maximumTop);
		const auto currentTop = sizes.front();
		const auto targetTop  = currentTop < maximumTop
			? std::min(maximumTop, currentTop + 32)
			: std::max(minimumTop, currentTop - 32);
		if (targetTop == currentTop) {
			return fail(QStringLiteral("vertical-splitter-no-legal-target"));
		}
		const auto viewportBeforeResize = workbench->left_pane()->viewport()->height();
		vertical->setSizes({ targetTop, total - targetTop });
		const auto rebuildDeadline
			= std::chrono::steady_clock::now() + std::chrono::milliseconds{ 500 };
		while (workbench->statistics().GeometryRebuilds
				   == statisticsBeforeResize.GeometryRebuilds
			   && std::chrono::steady_clock::now() < rebuildDeadline) {
			QApplication::processEvents();
		}
		settle_automated_events();
		const auto sizesAfterResize = vertical->sizes();
		if (sizesAfterResize.size() != 2) {
			return fail(QStringLiteral("vertical-splitter-result-shape"));
		}
		if (sizesAfterResize == sizes) {
			return fail(QStringLiteral("vertical-splitter-size-unchanged"));
		}
		if (sizesAfterResize.front() != targetTop
			|| sizesAfterResize.back() != total - targetTop) {
			return fail(QStringLiteral("vertical-splitter-target-not-applied"));
		}
		if (workbench->left_pane()->viewport()->height() == viewportBeforeResize) {
			return fail(QStringLiteral("vertical-splitter-viewport-unchanged"));
		}
		const auto statisticsAfterResize = workbench->statistics();
		if (statisticsAfterResize.GeometryRebuilds
			!= statisticsBeforeResize.GeometryRebuilds + 1U) {
			return fail(QStringLiteral("vertical-splitter-rebuild-count"));
		}
		if (statisticsAfterResize.GeometryRebuildHistoryOverflow
			|| statisticsAfterResize.GeometryRebuildHistorySize
				!= statisticsBeforeResize.GeometryRebuildHistorySize + 1U) {
			return fail(QStringLiteral("vertical-splitter-rebuild-history"));
		}
		const auto rebuildTrigger
			= statisticsAfterResize
				  .GeometryRebuildHistory[statisticsAfterResize.GeometryRebuildHistorySize - 1U]
				  .Triggers;
		if ((rebuildTrigger & bpr::qt::diff_geometry_rebuild_trigger::pane_viewport_resize)
			== bpr::qt::diff_geometry_rebuild_trigger::none) {
			return fail(QStringLiteral("vertical-splitter-rebuild-attribution"));
		}
		if (workbench->selection() != selectionBeforeResize) {
			return fail(QStringLiteral("vertical-splitter-selection-changed"));
		}
		if (!capture("17-divider-resized")) {
			return fail(QStringLiteral("capture-divider-resized"));
		}

		// [[BPR-1291]]. The ends of the shared bar are where the panes stop:
		// both first lines at the top, then each last line at the top, as
		// VS Code scrolls past the end.
		const auto topLine = [](QPlainTextEdit& aPane) {
			return aPane.cursorForPosition(QPoint{ 0, 1 }).block().blockNumber();
		};
		const auto lastLine = [](QPlainTextEdit& aPane) {
			return aPane.document()->blockCount() - 1;
		};
		controller->home();
		if (std::abs(controller->position() - controller->minimum_position())
			> 0.000'001) {
			return fail(QStringLiteral("comparison-start-position"));
		}
		if (!capture("18-comparison-start")) {
			return fail(QStringLiteral("capture-comparison-start"));
		}
		if (topLine(*workbench->left_pane()) != 0 || topLine(*workbench->right_pane()) != 0) {
			return fail(QStringLiteral("comparison-start-not-first-line"));
		}
		controller->end();
		if (std::abs(controller->position() - controller->maximum_position())
			> 0.000'001) {
			return fail(QStringLiteral("comparison-end-position"));
		}
		if (!capture("19-comparison-end")) {
			return fail(QStringLiteral("capture-comparison-end"));
		}
		if (topLine(*workbench->left_pane()) != lastLine(*workbench->left_pane())
			|| topLine(*workbench->right_pane()) != lastLine(*workbench->right_pane())) {
			return fail(QStringLiteral("comparison-end-last-line-not-at-top"));
		}

		const auto finalStats = workbench->statistics();
		if (workbench->current_context() != initialContext) {
			return fail(QStringLiteral("final-context-changed"));
		}
		if (finalStats.SemanticIndexAdoptions != initialStats.SemanticIndexAdoptions) {
			return fail(QStringLiteral("final-semantic-index-rebuilt"));
		}
		if (!workbench->shared_scrollbar()->isEnabled()) {
			return fail(QStringLiteral("final-shared-scrollbar-disabled"));
		}
		if (workbench->left_pane()->verticalScrollBarPolicy()
			!= Qt::ScrollBarAlwaysOff) {
			return fail(QStringLiteral("final-left-independent-scrollbar"));
		}
		if (workbench->right_pane()->verticalScrollBarPolicy()
			!= Qt::ScrollBarAlwaysOff) {
			return fail(QStringLiteral("final-right-independent-scrollbar"));
		}
		return trace.error() == QFileDevice::NoError
			? true
			: fail(QStringLiteral("final-trace-write"));
	}
#endif

	[[nodiscard]] constexpr auto native_platform_vault_expected() noexcept
		-> bool
	{
#if defined(__APPLE__) || defined(_WIN32) || defined(__linux__)
		return true;
#else
		return false;
#endif
	}

#if defined(BPR_BUILD_TESTING)
	void append_fixture_conversation_identities(
		const bpr::qt::github_conversation_model& aModel,
		const QModelIndex&                        aParent,
		std::vector<std::string>&                 aIdentities)
	{
		for (auto row = 0; row < aModel.rowCount(aParent); ++row) {
			const auto index = aModel.index(row, 0, aParent);
			aIdentities.push_back(aModel.id_for_index(index));
			append_fixture_conversation_identities(aModel, index, aIdentities);
		}
	}

	[[nodiscard]] auto fixture_conversation_identities(
		const bpr::qt::github_conversation_model& aModel)
		-> std::vector<std::string>
	{
		auto identities = std::vector<std::string>{ };
		append_fixture_conversation_identities(aModel, { }, identities);
		return identities;
	}

	[[nodiscard]] auto fixture_diagnostic_text(QString aValue) -> QString
	{
		aValue.replace(u'\\', QStringLiteral("\\\\"));
		aValue.replace(u'\r', QStringLiteral("\\r"));
		aValue.replace(u'\n', QStringLiteral("\\n"));
		return aValue;
	}

	[[nodiscard]] auto fixture_epoch_refresh_identity_text(
		const bpr::app::detail::epoch_refresh_identity_evidence& aIdentity,
		const bpr::qt::workbench_window&                         aWindow) -> QString
	{
		const auto file = [](const std::optional<bpr::core::file_identity>& aFile) {
			if (!aFile) {
				return QStringLiteral("none");
			}
			return diff_evidence_identity_hex(*aFile);
		};
		const auto pair = [](const std::optional<bpr::core::comparison_pair>& aPair) {
			if (!aPair) {
				return QStringLiteral("none");
			}
			const auto oid = [](const bpr::core::git_commit_oid& aOid) {
				const auto canonical = bpr::core::canonical_hex(aOid);
				const auto text      = canonical.view();
				return QString::fromLatin1(text.data(), static_cast<qsizetype>(text.size()));
			};
			return oid(aPair->Left.Commit) + QLatin1Char{ '/' } + oid(aPair->Right.Commit);
		};
		const auto context = aWindow.comparison_surface()->current_context();
		const auto anchor  = aWindow.conversation_panel()->anchor_line();
		return QStringLiteral("host_file=%1 tab_id=%2 tab_file=%3 tab_pair=%4 tab_state=%5 tab_pending=%6 accepted_pair=%7 comparison_pending=%8 published_file=%9 published_pair=%10 displayed_file=%11 publication_displayed=%12 anchor_file=%13 anchor_line=%14 displayed_pair=%15 exact_tab_pair=%16 exact_published_pair=%17 tab_modality=%18 window_modality=%19")
			.arg(file(aIdentity.SelectedFile))
			.arg(aIdentity.ActiveTab ? QString::number(aIdentity.ActiveTab->Id.value()) : QStringLiteral("none"))
			.arg(file(aIdentity.ActiveTab ? aIdentity.ActiveTab->View.File : std::nullopt))
			.arg(pair(aIdentity.ActiveTab ? std::optional{ aIdentity.ActiveTab->View.Comparison } : std::nullopt))
			.arg(aIdentity.ActiveTab ? static_cast<int>(aIdentity.ActiveTab->State) : -1)
			.arg(aIdentity.TabPending)
			.arg(pair(aIdentity.AcceptedComparison))
			.arg(aIdentity.ComparisonPending)
			.arg(file(aIdentity.PublishedFile))
			.arg(pair(aIdentity.PublishedComparison))
			.arg(file(context ? std::optional{ context->Key.File } : std::nullopt))
			.arg(aIdentity.PublicationDisplayed)
			.arg(file(aWindow.conversation_panel()->anchor_file()))
			.arg(anchor ? QStringLiteral("%1/%2").arg(static_cast<int>(anchor->Side)).arg(anchor->Line) : QStringLiteral("none"))
			.arg(pair(aIdentity.PublicationDisplayed ? aIdentity.PublishedComparison : std::nullopt))
			.arg(aIdentity.ActiveTab && aIdentity.AcceptedComparison == std::optional{ aIdentity.ActiveTab->View.Comparison })
			.arg(aIdentity.PublishedComparison.has_value() && aIdentity.PublishedComparison == aIdentity.AcceptedComparison)
			.arg(aIdentity.TabModality)
			.arg(static_cast<int>(aWindow.current_modality()));
	}

	/// \brief [[BPR-1198]]. A refreshed tab must finish presenting its exact
	/// view; the temporary empty gap is not an unselected terminal.
	[[nodiscard]] auto fixture_epoch_refresh_identity_passed(
		const bpr::app::detail::epoch_refresh_identity_evidence& aIdentity,
		const bpr::qt::workbench_window&                         aWindow) -> bool
	{
		const auto& context     = aWindow.comparison_surface()->current_context();
		const auto* panel       = aWindow.conversation_panel();
		const auto  tabModality = aWindow.current_modality() == bpr::qt::review_modality::review;
		if (aIdentity.ComparisonPending || panel->anchor_line() || tabModality != aIdentity.TabModality) {
			return false;
		}
		// Overview and Discuss retain the tab collection without presenting
		// it. Their unselected refresh still owes all review-wide roots.
		if (!aIdentity.TabModality || !aIdentity.ActiveTab) {
			return !aIdentity.SelectedFile && !aIdentity.PublishedFile
				&& !context && !panel->anchor_file();
		}
		const auto& tab = *aIdentity.ActiveTab;
		return !aIdentity.TabPending && tab.State == bpr::core::document_tab_view_state::ready
			&& tab.View.File == std::optional{ bpr::core::file_identity_of("review.cpp") }
		&& aIdentity.SelectedFile == tab.View.File
			&& aIdentity.PublishedFile == aIdentity.SelectedFile
			&& context && context->Key.File == aIdentity.SelectedFile
			&& aIdentity.AcceptedComparison == std::optional{ tab.View.Comparison }
		&& aIdentity.PublishedComparison == aIdentity.AcceptedComparison
			&& aIdentity.PublicationDisplayed
			&& panel->anchor_file() == aIdentity.SelectedFile;
	}

	[[nodiscard]] auto fixture_presentation_passed(
		bpr::qt::workbench_window&      aWindow,
		const std::string_view          aExpectedActiveHostText,
		const fixture_run_expectations& aExpected,
		const bool                      aFocused = false) -> bool
	{
		const auto* const title              = aWindow.findChild<QLabel*>(QStringLiteral("pullRequestTitle"));
		const auto        expectedRows       = aFocused
			? aExpected.ExpectedFocusedConversationRows
			: aExpected.ExpectedConversationRows;
		const auto&       expectedIdentities = aFocused
			? aExpected.ExpectedFocusedConversationIdentities
			: aExpected.ExpectedConversationIdentities;
		return aWindow.github_status_text() == "Pull request ready."
			&& aWindow.active_account_text() == aExpected.ExpectedAccountText
			&& aWindow.active_host_text() == aExpectedActiveHostText
			&& aWindow.github_open_action()->isEnabled()
			&& aWindow.github_refresh_action()->isEnabled()
			&& title != nullptr
			&& title->text() == QString::fromStdString(aExpected.ExpectedTitle)
			&& aWindow.conversation_model()->rowCount() == expectedRows
			&& fixture_conversation_identities(*aWindow.conversation_model())
			== expectedIdentities
			&& (!aExpected.ExpectedThreadId.has_value()
				|| aWindow.conversation_model()
					   ->index_for_id(*aExpected.ExpectedThreadId)
					   .isValid())
			&& aWindow.statistics().GithubFullResets == 0U;
	}

	[[nodiscard]] auto fixture_epoch_presentation_passed(
		const bpr::qt::workbench_window& aWindow,
		const std::size_t                aMinimumEpochs = 1U) -> bool
	{
		const auto* const control = aWindow.epoch_selectors();
		return control->status_text().startsWith(
				   QStringLiteral("Review history is ready."))
			&& control->comparison_text().endsWith(
				QStringLiteral("Ready for diff."))
			&& control->history_model()->epoch_count() >= aMinimumEpochs
			&& !control->left_oid_editor()->text().isEmpty()
			&& !control->right_oid_editor()->text().isEmpty();
	}

	[[nodiscard]] auto fixture_epoch_pair_passed(
		const bpr::qt::workbench_window& aWindow,
		const std::string&               aLeft,
		const std::string&               aRight,
		const std::size_t                aMinimumEpochs = 2U) -> bool
	{
		const auto* const control = aWindow.epoch_selectors();
		return fixture_epoch_presentation_passed(aWindow, aMinimumEpochs)
			&& control->left_oid_editor()->text()
			== QString::fromStdString(aLeft)
			&& control->right_oid_editor()->text()
			== QString::fromStdString(aRight);
	}

	[[nodiscard]] auto fixture_anchor_row(
		const bpr::qt::epoch_history_model&     aModel,
		const std::uint64_t                     aOrdinal,
		const bpr::core::comparison_anchor_kind aKind) -> int
	{
		for (auto row = 0; row < aModel.rowCount(); ++row) {
			const auto index = aModel.index(row, 0);
			if (index.data(bpr::qt::epoch_history_model::epoch_ordinal_role)
						.toULongLong()
					== aOrdinal
				&& index.data(bpr::qt::epoch_history_model::anchor_kind_role)
						.toInt()
					== static_cast<int>(aKind)) {
				return row;
			}
		}
		return -1;
	}

	[[nodiscard]] auto fixture_epoch_cause_passed(
		const bpr::qt::epoch_history_model&  aModel,
		const std::uint64_t                  aOrdinal,
		const bpr::core::epoch_primary_cause aExpected) -> bool
	{
		const auto row = fixture_anchor_row(
			aModel,
			aOrdinal,
			bpr::core::comparison_anchor_kind::epoch_head);
		return row >= 0
			&& aModel.index(row, 0)
				   .data(bpr::qt::epoch_history_model::primary_cause_role)
				   .toInt()
			== static_cast<int>(aExpected);
	}

	[[nodiscard]] auto fixture_epoch_id(
		const bpr::qt::epoch_history_model& aModel,
		const std::uint64_t                 aOrdinal) -> std::optional<bpr::core::review_epoch_id>
	{
		const auto row = fixture_anchor_row(
			aModel, aOrdinal, bpr::core::comparison_anchor_kind::epoch_base);
		if (row < 0) {
			return std::nullopt;
		}
		const auto anchor = aModel.anchor_at(aModel.index(row, 0));
		if (!anchor) {
			return std::nullopt;
		}
		return bpr::core::review_epoch_id{
			.Authority   = anchor->Identity.Authority,
			.Incarnation = anchor->Identity.Incarnation,
			.Ordinal     = anchor->Identity.Epoch,
		};
	}

	[[nodiscard]] auto fixture_epoch_availability_is(
		const bpr::qt::epoch_history_model&  aModel,
		const std::uint64_t                  aOrdinal,
		const bpr::core::anchor_availability aExpected) -> bool
	{
		const auto base = fixture_anchor_row(
			aModel, aOrdinal, bpr::core::comparison_anchor_kind::epoch_base);
		const auto head = fixture_anchor_row(
			aModel, aOrdinal, bpr::core::comparison_anchor_kind::epoch_head);
		return base >= 0 && head >= 0
			&& aModel.index(base, 0)
				   .data(bpr::qt::epoch_history_model::availability_role)
				   .toInt()
			== static_cast<int>(aExpected)
			&& aModel.index(head, 0)
				   .data(bpr::qt::epoch_history_model::availability_role)
				   .toInt()
			== static_cast<int>(aExpected);
	}

	[[nodiscard]] auto fixture_all_epoch_availability_is(
		const bpr::qt::epoch_history_model&  aModel,
		const bpr::core::anchor_availability aExpected) -> bool
	{
		if (aModel.rowCount() == 0) {
			return false;
		}
		for (auto row = 0; row < aModel.rowCount(); ++row) {
			if (aModel.index(row, 0)
					.data(bpr::qt::epoch_history_model::availability_role)
					.toInt()
				!= static_cast<int>(aExpected)) {
				return false;
			}
		}
		return true;
	}

	void trigger_settings_maintenance(bpr::qt::workbench_window& aWindow, QAction* aAction)
	{
		aWindow.open_settings(bpr::qt::settings_page::storage_and_privacy);
		auto* const page = aWindow.settings()->page_widget(bpr::qt::settings_page::storage_and_privacy);
		for (auto* button : page->findChildren<QToolButton*>()) {
			if (button->defaultAction() == aAction) {
				button->click();
				return;
			}
		}
	}

	void accept_maintenance_confirmation(const QString& aObjectName)
	{
		auto attempts = std::make_shared<std::size_t>(0U);
		auto poll     = std::make_shared<std::function<void()>>();
		*poll         = [aObjectName, attempts, poll] {
			auto* const dialog = qobject_cast<QMessageBox*>(
				QApplication::activeModalWidget());
			if (dialog != nullptr && dialog->objectName() == aObjectName) {
				auto* const confirm = dialog->findChild<QPushButton*>(
					aObjectName + QStringLiteral("ConfirmButton"));
				if (confirm != nullptr) {
					confirm->click();
					return;
				}
			}
			if (++*attempts <= 100U) {
				QTimer::singleShot(1, qApp, *poll);
			}
		};
		QTimer::singleShot(0, qApp, *poll);
	}

	void advance_fixture_stage(
		automated_run& aRun, automated_run::stage aNext) noexcept;

	[[nodiscard]] auto begin_epoch_maintenance_probe(
		bpr::app::github_application& aApplication,
		automated_run&                aRun) -> bool
	{
		auto* const control = aApplication.window().epoch_selectors();
		auto* const model   = control->history_model();
		if (aRun.MaintenanceProbe
			== automated_run::epoch_maintenance_probe::verify_deleted) {
			const auto provider = bpr::app::detail::
				github_application_fixture_access::evidence(aApplication);
			const auto maintenance = bpr::app::detail::
				github_application_fixture_access::maintenance_evidence(
					aApplication, aRun.MaintenanceTarget);
			// Every condition the closing assertion checks, the two per-target
			// deleted flags included. Returning true here is what ends the
			// polling and begins shutdown, so a condition this gate omits is
			// one the assertion then reads from whatever state happened to
			// exist when the run stopped waiting.
			//
			// Those two flags settle later than the retired marker beside
			// them. The marker is written by the deletion itself, while the
			// flags are read back from a catalog this process — a fresh one,
			// started after the delete — must first rediscover and rehydrate.
			// Polling on the marker alone therefore declared success while the
			// flags were still false, and the assertion failed about half the
			// time, a quarter second into a sixty-second budget it never came
			// close to expiring. BPR-0345.
			const auto settled = provider.SmartAcquireCount == 1
				&& provider.SmartDiscoveryCount == 1
				&& provider.SmartLsRefsCount == 1
				&& provider.SmartFetchCount == 1
				&& maintenance.TargetBaseCacheDeleted
				&& maintenance.TargetHeadCacheDeleted
				&& !maintenance.RetiredRepositoryPresent
				&& maintenance.RetiredCacheDeletionMarkerPresent
				&& maintenance.PruneIntentDispatchCount == 0U
				&& maintenance.DeleteIntentDispatchCount == 0U;
			if (settled) {
				aRun.MaintenanceObserved               = true;
				aRun.MaintenanceTargetBaseCacheDeleted = maintenance.TargetBaseCacheDeleted;
				aRun.MaintenanceTargetHeadCacheDeleted = maintenance.TargetHeadCacheDeleted;
			}
			aRun.MaintenanceGate = settled ? nullptr : "deleted-state-unsettled";
			return settled;
		}
		if (model->epoch_count() < 2U) {
			if (control->return_to_newest_action()->isEnabled()) {
				control->return_to_newest_action()->trigger();
			} else if (control->load_history_action()->isEnabled()) {
				control->load_history_action()->trigger();
			} else {
				aRun.MaintenanceGate = "history-unavailable";
				return false;
			}
			aRun.MaintenanceGate = nullptr;
			advance_fixture_stage(
				aRun, automated_run::stage::epoch_maintenance_history);
			return true;
		}

		const auto target = fixture_epoch_id(*model, 1U);
		if (!target) {
			aRun.MaintenanceGate = "target-epoch-absent";
			return false;
		}
		aRun.MaintenanceTarget = *target;
		const auto provider    = bpr::app::detail::
			github_application_fixture_access::evidence(aApplication);
		const auto maintenance = bpr::app::detail::
			github_application_fixture_access::maintenance_evidence(
				aApplication, *target);

		switch (aRun.MaintenanceProbe) {
		case automated_run::epoch_maintenance_probe::prune:
			aRun.MaintenanceLeftRow = fixture_anchor_row(
				*model, 1U, bpr::core::comparison_anchor_kind::epoch_base);
			aRun.MaintenanceRightRow = fixture_anchor_row(
				*model, 1U, bpr::core::comparison_anchor_kind::epoch_head);
			if (aRun.MaintenanceLeftRow < 0 || aRun.MaintenanceRightRow < 0
				|| !maintenance.TargetBaseRefPresent
				|| !maintenance.TargetHeadRefPresent
				|| !maintenance.NonTargetBaseRefPresent
				|| !maintenance.NonTargetHeadRefPresent
				|| !maintenance.RepositoryPresent
				|| maintenance.CacheDeletionMarkerPresent) {
				aRun.MaintenanceGate = "seeded-state";
				return false;
			}
			aRun.MaintenanceAccountReads  = provider.AccountReadCount;
			aRun.MaintenanceSmartAcquires = provider.SmartAcquireCount;
			aRun.MaintenanceModelResets   = model->statistics().ModelResets;
			aRun.MaintenanceGate          = nullptr;
			control->left_selector()->setCurrentIndex(aRun.MaintenanceLeftRow);
			advance_fixture_stage(
				aRun, automated_run::stage::epoch_maintenance_select_right);
			return true;

		case automated_run::epoch_maintenance_probe::verify_pruned_and_delete:
			if (!fixture_epoch_availability_is(*model,
											   1U,
											   bpr::core::anchor_availability::pruned)
				|| maintenance.TargetBaseRefPresent
				|| maintenance.TargetHeadRefPresent
				|| !maintenance.NonTargetBaseRefPresent
				|| !maintenance.NonTargetHeadRefPresent
				|| !maintenance.RepositoryPresent
				|| maintenance.CacheDeletionMarkerPresent
				|| maintenance.PruneIntentDispatchCount != 0U
				|| maintenance.DeleteIntentDispatchCount != 0U
				|| !control->delete_cache_action()->isEnabled()) {
				aRun.MaintenanceGate = "pruned-state";
				return false;
			}
			if (!aRun.DiffRequested) {
				// Refused while the restarted process has not accepted an
				// exact comparison yet: `request_fixture_diff` reads
				// `AcceptedComparison` and returns false while the resolution
				// is still in flight. That is the state this run is waiting
				// for, not a wrong one. BPR-0447.
				aRun.DiffRequested = bpr::app::detail::
					github_application_fixture_access::request_fixture_diff(
						aApplication, true);
				aRun.MaintenanceGate = aRun.DiffRequested
					? nullptr
					: "comparison-not-resolved";
				return aRun.DiffRequested;
			}
			if (aApplication.window().comparison_surface()->current_result()
				== nullptr) {
				aRun.MaintenanceGate = "diff-result-pending";
				return true;
			}
			aRun.MaintenanceAccountReads  = provider.AccountReadCount;
			aRun.MaintenanceSmartAcquires = provider.SmartAcquireCount;
			aRun.MaintenanceModelResets   = model->statistics().ModelResets;
			aRun.MaintenanceGate          = nullptr;
			accept_maintenance_confirmation(
				QStringLiteral("deleteRepositoryCacheConfirmationDialog"));
			trigger_settings_maintenance(aApplication.window(), control->delete_cache_action());
			advance_fixture_stage(
				aRun, automated_run::stage::epoch_maintenance_delete_result);
			return true;

		case automated_run::epoch_maintenance_probe::verify_deleted:
		case automated_run::epoch_maintenance_probe::none:
			break;
		}
		return false;
	}

	[[nodiscard]] constexpr auto expected_fixture_smart_calls(
		const bpr::app::detail::github_epoch_fixture_phase aPhase) noexcept
		-> int
	{
		switch (aPhase) {
		case bpr::app::detail::github_epoch_fixture_phase::single:
			return 1U;
		case bpr::app::detail::github_epoch_fixture_phase::seed:
			return 2U;
		case bpr::app::detail::github_epoch_fixture_phase::reuse:
			return 0U;
		}
		return 0U;
	}

	void advance_fixture_stage(
		automated_run& aRun, const automated_run::stage aNext) noexcept
	{
		aRun.Stage    = aNext;
		aRun.Attempts = 0U;
	}
#endif

	// [[BPR-0526]], RFC-BPR-0032 amendment r1. Starts the device flow the way a
	// reviewer does: on Home's account setup, GitHub.com, then Get a sign-in
	// code, found by the controls' own names. A window that stopped showing
	// the setup, or a composition that never wired its dispatch, ends here
	// with `false` rather than with a flow that started by another route.
	[[nodiscard]] auto begin_through_device_panel(
		const bpr::qt::workbench_window& aWindow) -> bool
	{
		auto* const setup = aWindow.account_setup();
		if (setup == nullptr || !setup->isVisible()) {
			return false;
		}
		const auto press = [setup](const QString& aName) {
			for (auto* const button : setup->findChildren<QPushButton*>(aName)) {
				if (button->isVisibleTo(setup) && button->isEnabled()) {
					button->click();
					return true;
				}
			}
			return false;
		};
		using bpr::core::account_setup_phase;
		if (setup->projection().State.Phase == account_setup_phase::choosing_server && !press(QStringLiteral("accountSetupServerContinue"))) {
			return false;
		}
		QApplication::processEvents();
		if (setup->projection().State.Phase == account_setup_phase::choosing_way && !press(QStringLiteral("accountSetupContinue"))) {
			return false;
		}
		const auto phase = setup->projection().State.Phase;
		return (phase == account_setup_phase::requesting_code || phase == account_setup_phase::awaiting_browser) && !aWindow.settings()->isVisible();
	}

	// [[BPR-0535]], repointed by [[BPR-0771]] and [[BPR-0772]]. A begin pressed
	// for an enterprise host must end in the typed refusal with nothing built.
	// The picker that once chose that host is retired, and an enterprise
	// server's card offers no device sign-in, so the course first requires
	// exactly that absence on the GHES card, then binds the still-mounted
	// device panel to that server's native profile and presses its begin. A
	// window with no GHES card, a GHES card that offers the device flow, or no
	// mounted panel ends here with `false`.
	[[nodiscard]] auto begin_through_ghes_device_panel(
		const bpr::qt::workbench_window& aWindow) -> bool
	{
		for (auto* const card : aWindow.server_cards()) {
			const auto* const native = card->native_option();
			if (
				native == nullptr
				|| native->Product != bpr::application::github_profile_product::github_enterprise_server) {
				continue;
			}
			auto* const panel = aWindow.device_authorization();
			if (card->offers_device_sign_in() || panel == nullptr) {
				return false;
			}
			panel->bind_profile(native->Profile);
			auto* const begin = panel->begin_button();
			if (begin == nullptr || !begin->isEnabled()) {
				return false;
			}
			begin->click();
			return true;
		}
		return false;
	}

	// [[BPR-0771]], [[BPR-0772]]. The CLI host profile is a way in to its
	// server's card, chosen by that card's GitHub CLI offer. The card the run
	// activated, or nothing.
	// [[BPR-0797]]. The three answers, in the words a course pins.
	[[nodiscard]] auto composed_device_browser_text(
		const bpr::app::composed_device_browser aBrowser) -> const char*
	{
		switch (aBrowser) {
		case bpr::app::composed_device_browser::none:
			return "absent";
		case bpr::app::composed_device_browser::system:
			return "system";
		case bpr::app::composed_device_browser::recording:
			return "recording";
		}
		return "absent";
	}

	// [[BPR-0982]]. What every composition owes before any gesture, now that
	// GitHub CLI is discovered rather than precomposed ([[BPR-0909]]): no
	// server card carries a GitHub CLI profile or offer, nothing is signed in,
	// and the Use GitHub CLI entry is offered exactly when the composed run
	// offers the read. Inside the automated test boundary that means absent,
	// so no gesture in any course can reach `gh`; in a macOS product run it
	// means offered, and the course still presses nothing.
	[[nodiscard]] auto cli_entry_presentation_passed(
		const bpr::qt::workbench_window& aWindow,
		const automated_run&             aRun) -> bool
	{
		const auto        cards     = aWindow.server_cards();
		const auto* const setup     = aWindow.account_setup();
		const auto        offered   = setup != nullptr && setup->projection().GithubCliOffered;
		const auto        noCliRow  = std::ranges::none_of(cards, [](const bpr::qt::server_card* const aCard) {
			return aCard->cli_option() != nullptr || aCard->cli_offer_button() != nullptr;
		});
		const auto        untouched = aWindow.active_account_text() == "Not authenticated"
			&& aWindow.statistics().GithubFullResets == 0U;
		return !cards.empty() && noCliRow && offered == aRun.Cli.ReadOffered && untouched;
	}

	[[nodiscard]] auto os_color_scheme_name(
		const bpr::core::os_color_scheme aScheme) -> QString
	{
		switch (aScheme) {
		case bpr::core::os_color_scheme::light:
			return QStringLiteral("light");
		case bpr::core::os_color_scheme::dark:
			return QStringLiteral("dark");
		case bpr::core::os_color_scheme::unknown:
			return QStringLiteral("unknown");
		}
		return QStringLiteral("unknown");
	}

	[[nodiscard]] auto appearance_variant_name(
		const bpr::core::appearance_variant aVariant) -> QString
	{
		switch (aVariant) {
		case bpr::core::appearance_variant::light:
			return QStringLiteral("light");
		case bpr::core::appearance_variant::dark:
			return QStringLiteral("dark");
		case bpr::core::appearance_variant::high_contrast_light:
			return QStringLiteral("high-contrast-light");
		case bpr::core::appearance_variant::high_contrast_dark:
			return QStringLiteral("high-contrast-dark");
		}
		return QStringLiteral("light");
	}

	[[nodiscard]] auto device_authorization_stage_text(
		const bpr::core::device_authorization_stage aStage) -> const char*
	{
		switch (aStage) {
		case bpr::core::device_authorization_stage::idle:
			return "idle";
		case bpr::core::device_authorization_stage::requested:
			return "requested";
		case bpr::core::device_authorization_stage::awaiting_authorization:
			return "awaiting_authorization";
		case bpr::core::device_authorization_stage::cancelling:
			return "cancelling";
		case bpr::core::device_authorization_stage::authorized:
			return "authorized";
		case bpr::core::device_authorization_stage::denied:
			return "denied";
		case bpr::core::device_authorization_stage::expired:
			return "expired";
		case bpr::core::device_authorization_stage::disabled:
			return "disabled";
		case bpr::core::device_authorization_stage::unavailable:
			return "unavailable";
		case bpr::core::device_authorization_stage::cancelled:
			return "cancelled";
		case bpr::core::device_authorization_stage::failed:
			return "failed";
		}
		return "idle";
	}

	[[nodiscard]] auto device_authorization_handoff_text(
		const bpr::application::device_authorization_handoff aHandoff)
		-> const char*
	{
		switch (aHandoff) {
		case bpr::application::device_authorization_handoff::not_attempted:
			return "not_attempted";
		case bpr::application::device_authorization_handoff::opened:
			return "opened";
		case bpr::application::device_authorization_handoff::refused:
			return "refused";
		case bpr::application::device_authorization_handoff::failed:
			return "failed";
		case bpr::application::device_authorization_handoff::unavailable:
			return "unavailable";
		}
		return "not_attempted";
	}

	// [[BPR-0536]]. Printed by name rather than by number: a course whose
	// renewal landed in `reenrollment_required` and one that never armed at
	// all are different failures, and an integer marker would read the same.
	[[nodiscard]] auto device_refresh_state_name(
		const bpr::application::device_authorization_refresh_state aState)
		-> const char*
	{
		switch (aState) {
		case bpr::application::device_authorization_refresh_state::idle:
			return "idle";
		case bpr::application::device_authorization_refresh_state::scheduled:
			return "scheduled";
		case bpr::application::device_authorization_refresh_state::refreshing:
			return "refreshing";
		case bpr::application::device_authorization_refresh_state::
			reenrollment_required:
			return "reenrollment_required";
		}
		return "idle";
	}

	void finish_automated_run(
		bpr::app::github_application& aApplication,
		const automated_run&          aRun)
	{
		const auto status                    = aApplication.status();
		const auto nativeVaultEvidencePassed = !aRun.VerifyNativePlatformVault
			|| status.NativePlatformVaultSelected
				== native_platform_vault_expected();
		const auto cliEntryEvidencePassed = !aRun.Cli.Enabled
			|| (aRun.Cli.Expected > 0U
				&& aRun.Cli.Observed == aRun.Cli.Expected);
		auto passed = aRun.PresentationPassed && status.ShutdownComplete
			&& !status.ShutdownCleanupFailed
			&& !status.EpochProjectionDeliveryFailed
			&& !status.EpochHandoffDeliveryFailed
			&& nativeVaultEvidencePassed
			&& cliEntryEvidencePassed;
		auto renderSaved = aRun.RenderSaved;
#if defined(BPR_BUILD_TESTING)
		auto nativeAppearancePersistence
			= native_appearance_persistence_disposition::not_attempted;
#endif

		// `passed` is narrowed in four places. Reporting only the first group
		// meant a failure in any later one printed a verdict in which
		// everything looked fine, which is exactly what made BPR-0133
		// unattributable.
		const auto passedCoreFacts   = passed;
		auto       passedFixture     = passed;
		auto       passedMaintenance = passed;
#if defined(BPR_BUILD_TESTING)
		// True when the fixture has nothing to say, which is the honest reading
		// for a run that never engaged one: the fixture did not fail.
		//
		// Declared inside the guard because every use of it is: a tests-
		// disabled build has no fixture to have facts about, and an unused
		// local is an error under this tree's warning policy.
		auto fixtureFactsPassed = true;
#endif

#if defined(BPR_BUILD_TESTING)
		const auto fixtureEvidence = aRun.Fixture
			? bpr::app::detail::github_application_fixture_access::evidence(
				  aApplication)
			: bpr::app::detail::github_public_path_fixture_evidence{ };
		// The registered device course composes the fixture for its recorded
		// grant and ends the run at the grant's terminal, so the fixture's
		// pull-request course deliberately never runs. Judging it on evidence
		// it was never asked to produce would report a failure that is a
		// description of the run rather than a defect in it.
		// The public-preview courses run against the fixture without opening
		// it the way the pull-request course does, so the pull-request
		// expectations below are not theirs to satisfy.
		// [[BPR-0540]]. The orphan course ends at its accepted session for the
		// same reason: it never opens the fixture's pull request, so the
		// pull-request expectations are not its to satisfy.
		const auto fixtureCourseRan = aRun.Fixture && !aRun.Device.Registered
			&& !aRun.Device.OrphanCourse && !aRun.PublicPreview.Enabled;
		if (fixtureCourseRan) {
			// [[BPR-1331]]. The push course's first run reads one head, so the
			// pushed head is fetched once when it arrives, as a reviewer's is.
			// [[BPR-1345]]. The start-a-review course's restarted run reads the
			// same head over the same data root, whose objects are already held.
			// [[BPR-1374]]. So does the unsent-reply course's restart.
			const auto expectedSmartCalls = aRun.StartReviewCourse == std::optional{ bpr::app::detail::start_review_course::finish }
					|| aRun.StartReviewCourse == std::optional{ bpr::app::detail::start_review_course::restored }
					|| aRun.ReplyDraftCourse == std::optional{ bpr::app::detail::reply_draft_course::restart }
					// [[BPR-1745]]. And the outdated-thread reply's restart.
					|| aRun.ReplyDraftCourse == std::optional{ bpr::app::detail::reply_draft_course::outdated_restart }
					// [[BPR-1862]]. Each draft-delete run after the first reads
					// the head the data root already holds.
					|| (aRun.DraftDeleteCourse.has_value() && aRun.DraftDeleteCourse != std::optional{ bpr::app::detail::draft_delete_course::line })
				? 0
				: aRun.MaintenanceProbe
						== automated_run::epoch_maintenance_probe::verify_deleted
					|| aRun.ReviewProgressPushProbe.has_value()
				? 1
				: expected_fixture_smart_calls(aRun.EpochPhase);
			// The fixture's own verdict, computed from the fixture's own facts
			// and nothing else. Folding it into `passed` and then printing that
			// under a fixture-shaped marker is what made BPR-0154 take three
			// occurrences and two wrong hypotheses to attribute: a run whose
			// presentation failed printed GITHUB_FIXTURE_FAILED while the
			// fixture had been working perfectly throughout.
			//
			// The run-level verdict is `PUBLIC_PATH_OK` / `PUBLIC_PATH_FAILED`,
			// and every gate that matches the fixture marker already requires
			// that one beside it, so naming this honestly costs no assertion.
			fixtureFactsPassed = aRun.ReviewLedgerCompositionProbe.has_value()
				? aRun.ReviewLedgerCompositionPassed
					&& fixtureEvidence.CapabilityProbeConsumed
					&& fixtureEvidence.BootstrapTransportSelected
					&& fixtureEvidence.AccountTransportSelected
					&& fixtureEvidence.CredentialStored
					&& fixtureEvidence.CredentialRetrieved
					&& fixtureEvidence.CredentialDeleted
					&& !fixtureEvidence.SecretRetained
				: aRun.DefectCompositionProbe.has_value()
				? aRun.DefectCompositionPassed
					&& fixtureEvidence.CapabilityProbeConsumed
					&& fixtureEvidence.BootstrapTransportSelected
					&& fixtureEvidence.AccountTransportSelected
					&& fixtureEvidence.CredentialStored
					&& fixtureEvidence.CredentialRetrieved
					&& fixtureEvidence.CredentialDeleted
					&& !fixtureEvidence.SecretRetained
				: fixtureEvidence.RecordingConsumed
					&& fixtureEvidence.CapabilityProbeConsumed
					&& fixtureEvidence.BootstrapTransportSelected
					&& fixtureEvidence.AccountTransportSelected
					&& fixtureEvidence.CredentialStored
					&& fixtureEvidence.CredentialRetrieved
					&& fixtureEvidence.CredentialDeleted
					// A retained secret is the defect, so this reads false when the
					// credential correctly did not survive its deletion. `11111110`
					// is the all-good pattern, which is the other half of what
					// misled BPR-0154.
					&& !fixtureEvidence.SecretRetained
					&& fixtureEvidence.SmartAcquireCount == expectedSmartCalls
					&& fixtureEvidence.SmartDiscoveryCount == expectedSmartCalls
					&& fixtureEvidence.SmartLsRefsCount == expectedSmartCalls
					&& fixtureEvidence.SmartFetchCount == expectedSmartCalls;
			passed             = passed && fixtureFactsPassed;
			passedFixture      = passed;
			passedMaintenance  = passed;
			if (aRun.MaintenanceProbe
				== automated_run::epoch_maintenance_probe::verify_deleted) {
				const auto maintenance = bpr::app::detail::
					github_application_fixture_access::maintenance_evidence(
						aApplication, aRun.MaintenanceTarget);
				// The two deleted flags come from the probe's record rather
				// than from this call. `MaintenanceObserved` is what keeps that
				// from being a tautology: it is set only where the probe
				// actually saw both flags true, so a run whose probe never
				// settled — one that ended on its budget instead — arrives here
				// with the record empty and fails. The remaining conditions are
				// re-read, because they survive shutdown.
				passed = passed && aRun.MaintenanceObserved
					&& aRun.MaintenanceTargetBaseCacheDeleted
					&& aRun.MaintenanceTargetHeadCacheDeleted
					&& !maintenance.RetiredRepositoryPresent
					&& maintenance.RetiredCacheDeletionMarkerPresent
					&& maintenance.PruneIntentDispatchCount == 0U
					&& maintenance.DeleteIntentDispatchCount == 0U;
				passedMaintenance = passed;
			}
		}
		if (aRun.Appearance.Enabled) {
			const auto appearancePassed = aRun.Appearance.SignalObserved
				&& aRun.Appearance.StatePassed
				&& aRun.Appearance.PixelsDiffer;
			if (passed && appearancePassed) {
				nativeAppearancePersistence
					= persist_native_appearance_evidence(
						aRun.Appearance.InitialRender,
						aRun.Appearance.ChangedRender,
						aRun.Appearance.EvidencePaths);
			}
			renderSaved = nativeAppearancePersistence
				== native_appearance_persistence_disposition::persisted;
			passed = passed && appearancePassed && renderSaved;
		} else {
			passed = passed && renderSaved;
		}
#else
		passed = passed && renderSaved;
#endif

#if defined(BPR_BUILD_TESTING)
		auto dormantSelection = std::optional<
			bpr::app::detail::dormant_live_provider_selection_evidence>{ };
		if (aRun.ReviewRoundTripCompositionProbe) {
			dormantSelection = bpr::app::detail::github_application_fixture_access::
				dormant_live_provider_selection_evidence_for(aApplication);
			passed = passed && dormantSelection->ExactTupleAccepted
				&& dormantSelection->MismatchedTuplesRejected
					== dormantSelection->ExpectedMismatchRejections
				&& dormantSelection->FixtureProviderSelected
				&& dormantSelection->LiveProviderAbsent;
		}
#endif

		// [[BPR-0540]]. Lifted out of the tests-enabled block above so the
		// device rows below can report the refresh slot inside the one stream
		// chain they already build. A tests-disabled build composes no
		// fixture, has no second slot, and runs none of the courses that read
		// these lines.
		auto refreshRetained  = false;
		auto refreshStores    = std::size_t{ 0U };
		auto refreshDeletes   = std::size_t{ 0U };
		auto refreshRetrieves = std::size_t{ 0U };
		auto pastedDigest     = std::string{ };
		auto refreshDigest    = std::string{ };
#if defined(BPR_BUILD_TESTING)
		refreshRetained  = fixtureEvidence.RefreshRetained;
		refreshStores    = fixtureEvidence.RefreshStores;
		refreshDeletes   = fixtureEvidence.RefreshDeletes;
		refreshRetrieves = fixtureEvidence.RefreshRetrieveAttempts;
		pastedDigest     = fixtureEvidence.LastEnrollmentDigest;
		refreshDigest    = fixtureEvidence.RefreshStoredDigest;
#endif

		QTextStream stream{ stdout };
#if defined(BPR_BUILD_TESTING)
		if (aRun.Fixture) {
			const auto providerMarker = bpr::app::detail::
				github_application_fixture_access::review_mutation_provider_marker(
					aApplication);
			stream << "REVIEW_MUTATION_PROVIDER:"
				   << QByteArray{ providerMarker.data(),
								  static_cast<qsizetype>(providerMarker.size()) }
				   << '\n'
				   << "GITHUB_FIXTURE_QT_PLATFORM:"
				   << QGuiApplication::platformName() << '\n'
				   << "GITHUB_FIXTURE_QT_STYLE:"
				   << aApplication.window().style()->metaObject()->className()
				   << '\n';
		}
#endif
		const auto elapsedMs = static_cast<long long>(
			std::chrono::duration_cast<std::chrono::milliseconds>(
				automated_clock::now() - aRun.Started)
				.count());
		const auto budgetMs = static_cast<long long>(aRun.Budget.count());
		// BPR-0555. A run that ran out of clock says so as a clock, before
		// anything attributes the failure to whatever it happened to be doing.
		// Four rows of the RFC-BPR-0016 closeout matrix reported only
		// `EPOCH_FIXTURE_SEED_FAILED` on a host that was reindexing, which reads
		// as a defect in the epoch path; the elapsed time against the bound was
		// present, but in the verdict block, which prints after the marker that
		// had already named the wrong thing.
		if (aRun.BudgetExpired) {
			stream << "RUN_BUDGET_EXPIRED:"
				   << "elapsed_ms=" << elapsedMs << " budget_ms=" << budgetMs
				   << " over_ms=" << (elapsedMs - budgetMs) << " stage="
				   << (aRun.FailedStage >= 0 ? aRun.FailedStage
											 : static_cast<int>(aRun.Stage))
				   << " status=\""
				   << QString::fromStdString(
						  aApplication.window().github_status_text())
				   << "\"\n";
		}
		// BPR-0905. Passing runs expose their margin too. The flag records an
		// expiry during the course; elapsed time also includes its shutdown.
		stream << "PUBLIC_PATH_BUDGET:"
			   << "expired=" << (aRun.BudgetExpired ? 1 : 0)
			   << " budget_ms=" << budgetMs << " elapsed_ms=" << elapsedMs
			   << " stage_ticks="
			   << static_cast<unsigned long long>(aRun.Attempts) << '\n';
		stream << (passed ? "PUBLIC_PATH_OK\n" : "PUBLIC_PATH_FAILED\n");
		if (aRun.VerifyNativePlatformVault) {
			stream << "NATIVE_PLATFORM_VAULT_SELECTED:"
				   << (status.NativePlatformVaultSelected ? "true" : "false")
				   << '\n';
		}
		if (aRun.CapabilityProbe) {
			// [[BPR-0797]]. Which two capabilities this run composed, named
			// rather than counted. Every other course here either injects its
			// own opener or asserts widgets and sentences, so every one of them
			// passed while the button a person presses reached a recorder that
			// answers `true` without opening anything -- and the account row
			// said "Opened in your browser." about it.
			//
			// This starts nothing. The browser is named, not called; the CLI
			// factory is asked whether it can serve a read, not asked to serve
			// one. The address that would be opened does not exist in a run
			// that never reaches `awaiting_authorization`.
			//
			// [[BPR-0982]]. The CLI way in is the Use GitHub CLI entry since
			// [[BPR-0909]]; no card carries a precomposed CLI label to report.
			// RFC-BPR-0032 amendment r1: the account setup's GitHub CLI way.
			const auto* const setup = aApplication.window().account_setup();
			const auto        cliEntryOffered
				= setup != nullptr && setup->projection().GithubCliOffered;
			stream << "COMPOSITION_TEST_BOUNDARY:"
				   << (status.InsideAutomatedTestBoundary ? "inside" : "outside")
				   << "\nCOMPOSITION_BROWSER:"
				   << composed_device_browser_text(
						  status.DeviceAuthorizationBrowser)
				   << "\nCOMPOSITION_CLI_READ:"
				   << (status.ComposedCliReadAvailable ? "available"
													   : "unavailable")
				   << "\nCOMPOSITION_CLI_ENTRY:"
				   << (cliEntryOffered ? "offered" : "absent") << '\n';
		}
		if (aRun.Cli.Enabled) {
			// [[BPR-0797]], [[BPR-0982]]. The marker names the behaviour this
			// run's composition owes, a fact about the run rather than the
			// build: the Use GitHub CLI entry offered where the read is, absent
			// elsewhere, and no server card carrying a GitHub CLI row either way.
			if (aRun.Cli.ReadOffered) {
				stream << (passed ? "CLI_ENTRY_OFFERED_OK\n"
								  : "CLI_ENTRY_OFFERED_FAILED\n");
			} else {
				stream << (passed ? "CLI_ENTRY_ABSENT_OK\n"
								  : "CLI_ENTRY_ABSENT_FAILED\n");
			}
			stream << "CLI_ENTRY_CARDS:"
				   << static_cast<unsigned long long>(aRun.Cli.Cards)
				   << '\n';
		}
		if (aRun.Device.Enabled) {
			// Reported as separate facts rather than one verdict, because "the
			// host was composed", "the choice was presented", "the answer was
			// the typed refusal", and "nothing was sent" fail for different
			// reasons and a single OK would hide which.
			stream << "DEVICE_FLOW_HOST_COMPOSED:"
				   << (status.DeviceAuthorizationHostComposed ? "true" : "false")
				   << "\nDEVICE_FLOW_PRESENTED:"
				   << (status.DeviceAuthorizationPublications > 0U ? "true"
																   : "false")
				   << "\nDEVICE_FLOW_STAGE:"
				   << device_authorization_stage_text(
						  status.DeviceAuthorizationStage)
				   << "\nDEVICE_FLOW_REQUESTS:"
				   << static_cast<unsigned long long>(
						  status.DeviceAuthorizationTransportReached)
				   << '\n';
			if (aRun.Device.BrowserProbe) {
				// Three separate facts again. Whether a capability was bound
				// at all, how many addresses reached it, and what the host
				// made of the attempt: the construction cut turns the first
				// false and the third `unavailable` while leaving every line
				// above this untouched, which is what makes it a cut rather
				// than a different run.
				stream << "DEVICE_FLOW_BROWSER_COMPOSED:"
					   << (status.DeviceAuthorizationBrowserComposed ? "true"
																	 : "false")
					   << "\nDEVICE_FLOW_BROWSER_OPENS:"
					   << static_cast<unsigned long long>(
							  status.DeviceAuthorizationBrowserOpens)
					   << "\nDEVICE_FLOW_HANDOFF:"
					   << device_authorization_handoff_text(
							  status.DeviceAuthorizationHandoff)
					   << '\n';
			}
			if (aRun.Device.OrphanCourse) {
				// [[BPR-0540]]. The renewal course's composition with the
				// grant taken out of it: the refresh slot was seeded before
				// the run began, and the session this run has is the one the
				// reviewer pasted. Every counter a spent orphan would move is
				// reported rather than a single verdict, because "the resume
				// did not happen", "no rotation followed one" and "the vault
				// holds what the reviewer pasted" fail for different reasons.
				// The identity is the load-bearing one: a run that resumed
				// would supersede the pasted session with the grant's, and
				// only the digest can tell those apart.
				const auto& orphanStoredDigest
					= status.DeviceAuthorizationVaultStoredDigest;
				const auto storedIsPasted = !orphanStoredDigest.empty()
					&& !pastedDigest.empty()
					&& orphanStoredDigest == pastedDigest;
				const auto orphanIntact
					= status.DeviceAuthorizationRefreshResumes == 0U
					&& status.DeviceAuthorizationRefreshRotations == 0U
					&& status.DeviceAuthorizationVaultStores == 1U
					&& storedIsPasted;
				stream << "DEVICE_FLOW_REFRESH_RESUMES:"
					   << static_cast<unsigned long long>(
							  status.DeviceAuthorizationRefreshResumes)
					   << "\nDEVICE_FLOW_ROTATIONS:"
					   << static_cast<unsigned long long>(
							  status.DeviceAuthorizationRefreshRotations)
					   << "\nDEVICE_FLOW_VAULT_STORES:"
					   << static_cast<unsigned long long>(
							  status.DeviceAuthorizationVaultStores)
					   << "\nDEVICE_FLOW_REFRESH_STORES:"
					   << static_cast<unsigned long long>(refreshStores)
					   << "\nDEVICE_FLOW_REFRESH_RETAINED:"
					   << (refreshRetained ? "true" : "false")
					   << "\nDEVICE_FLOW_VAULT_STORED_TOKEN:"
					   << QByteArray::fromStdString(orphanStoredDigest)
					   << "\nDEVICE_FLOW_PASTED_TOKEN:"
					   << QByteArray::fromStdString(pastedDigest)
					   << "\nDEVICE_FLOW_STORED_IS_PASTED:"
					   << (storedIsPasted ? "true" : "false") << '\n'
					   << (orphanIntact ? "DEVICE_FLOW_ORPHAN_OK\n"
										: "DEVICE_FLOW_ORPHAN_FAILED\n");
			} else if (aRun.Device.RefreshCourse) {
				// [[BPR-0536]]. The registered course's claim, carried one
				// step further: the grant reached the vault, composition armed
				// renewal from the accepted session, and the renewal rotated
				// the material before the access token expired -- through the
				// real host, the real vault authority and a real timer. The
				// vault stores count rises to two because a rotation enrolls a
				// new access token under the same authority, which is the
				// rotation being durable rather than a second enrollment;
				// `DEVICE_FLOW_DURABLE_COPIES` stays zero, because nothing the
				// renewal writes goes anywhere but the vault.
				// [[BPR-0547]]. Two, because the first rotation is not the claim.
				// A rotation that erased the material it had just stored still
				// reports one rotation and `scheduled`; only the renewal that
				// follows has to spend what the first one wrote.
				const auto rotated
					= status.DeviceAuthorizationRefreshRotations >= 2U;
				const auto bound
					= status.DeviceAuthorizationRefreshBindings >= 1U;
				const auto refreshed = status.DeviceAuthorizationHostComposed
					&& status.DeviceAuthorizationStage
						== bpr::core::device_authorization_stage::authorized
					&& bound && rotated
					&& status.DeviceAuthorizationRefreshState
						== bpr::application::
							device_authorization_refresh_state::scheduled
					&& status.DeviceAuthorizationVaultStores >= 3U
					&& status.DeviceAuthorizationDurableCopies == 0U;
				stream << "DEVICE_FLOW_ROTATIONS:"
					   << static_cast<unsigned long long>(
							  status.DeviceAuthorizationRefreshRotations)
					   << "\nDEVICE_FLOW_REFRESH_STATE:"
					   << device_refresh_state_name(
							  status.DeviceAuthorizationRefreshState)
					   << "\nDEVICE_FLOW_VAULT_STORES:"
					   << static_cast<unsigned long long>(
							  status.DeviceAuthorizationVaultStores)
					   << "\nDEVICE_FLOW_DURABLE_COPIES:"
					   << static_cast<unsigned long long>(
							  status.DeviceAuthorizationDurableCopies)
					   << "\nDEVICE_FLOW_REFRESH_BOUND:"
					   << (bound ? "true" : "false")
					   << "\nDEVICE_FLOW_REFRESH_RESUMES:"
					   << static_cast<unsigned long long>(
							  status.DeviceAuthorizationRefreshResumes)
					   // [[BPR-0540]]. What the vault holds after the orderly
					   // shutdown, and how often the slot was written. The
					   // course deleted the access token on the way out and
					   // left the material keyed beside it behind, which no
					   // row could see: the retained flag beside the base
					   // one's is where that shows.
					   << "\nDEVICE_FLOW_REFRESH_RETAINED:"
					   << (refreshRetained ? "true" : "false")
					   << "\nDEVICE_FLOW_REFRESH_STORES:"
					   << static_cast<unsigned long long>(refreshStores)
					   // [[BPR-0547]]. Which erasure the retained flag above
					   // is reporting. This course rotates, and a rotation
					   // ends by enrolling the rotated access token, which
					   // supersedes the session the grant established: a
					   // build that carries the slot's erasure along with
					   // that supersession erases the material its own
					   // rotation stored a moment earlier, and the shutdown's
					   // erasure afterwards leaves the same retained flag
					   // behind. One erasure is the shutdown's; two is the
					   // renewal chain destroying itself.
					   << "\nDEVICE_FLOW_REFRESH_DELETES:"
					   << static_cast<unsigned long long>(refreshDeletes)
					   // [[BPR-0547]]. Which rotation's material the slot last held.
					   // The fixture's renewal answers carry the renewal's number in
					   // them, so this digest names the rotation that wrote the slot
					   // rather than merely counting that something did; read beside
					   // the single erasure above, it is the second rotation's
					   // material being durable until the orderly shutdown took it.
					   << "\nDEVICE_FLOW_REFRESH_STORED_TOKEN:"
					   << QByteArray::fromStdString(refreshDigest)
					   // [[BPR-0551]]. Whether the orderly shutdown's erasure did what
					   // it was asked. The host carries the answer and
					   // `PUBLIC_PATH_VERDICT` prints it, but only on a run that had
					   // already failed for some other reason, so no row could fail on
					   // it: a delete the refresh erasure displaced left the access
					   // token in the vault and both device rows still green. Printed
					   // here unconditionally, and pinned, it is a marker a red run
					   // cannot omit.
					   << "\nDEVICE_FLOW_CLEANUP_FAILED:"
					   << (status.ShutdownCleanupFailed ? "true" : "false")
					   << '\n'
					   << (refreshed ? "DEVICE_FLOW_REFRESH_OK\n"
									 : "DEVICE_FLOW_REFRESH_FAILED\n")
					   // [[BPR-0902]]. How often the refresh slot was read: by
					   // each renewal, and by the session's own presence probe.
					   // The counts above are all short by one whether the
					   // second renewal was never armed, gave up before it
					   // read the slot, or read it and was refused; this count
					   // tells those apart. Measured on Windows, a run whose
					   // two rotations both complete reads it four times, and
					   // one whose second renewal is refused before reading
					   // reads it twice. It follows the verdict, so no row
					   // pins it.
					   << "DEVICE_FLOW_REFRESH_RETRIEVES:"
					   << static_cast<unsigned long long>(refreshRetrieves)
					   << '\n';
			} else if (aRun.Device.Registered) {
				// The registered course makes the opposite claim: the grant
				// must reach the existing vault exactly once, and the token
				// must exist nowhere else the application wrote.
				//
				// [[BPR-0539]]. Which is a claim about identity and not only
				// about arithmetic: one store counted the fixture's own
				// connect credential just as readily as the grant, and did,
				// until the course stopped connecting first. So the identity
				// of the stored material is reported as its own fact and the
				// verdict below depends on it. Printed ahead of the counts
				// rather than beside the verdict because the browser and
				// panel cuts read this block through the same stream: the
				// panel rows begin reading at the enrollment count, so a line
				// above it disturbs nothing they pin, while the browser rows
				// read the handoff and that count as adjacent -- which is why
				// a browser probe reports the counts alone, exactly as it did.
				const auto identityReported = !aRun.Device.BrowserProbe;
				const auto storedIsGrant
					= status.DeviceAuthorizationVaultStoredIsGrant;
				const auto enrolled = status.DeviceAuthorizationHostComposed
					&& status.DeviceAuthorizationStage
						== bpr::core::device_authorization_stage::authorized
					&& status.DeviceAuthorizationEnrollments == 1U
					&& status.DeviceAuthorizationVaultStores == 1U
					&& status.DeviceAuthorizationDurableCopies == 0U
					&& (!identityReported || storedIsGrant);
				if (identityReported) {
					stream << "DEVICE_FLOW_VAULT_STORED_TOKEN:"
						   << QByteArray::fromStdString(
								  status.DeviceAuthorizationVaultStoredDigest)
						   << "\nDEVICE_FLOW_STORED_IS_GRANT:"
						   << (storedIsGrant ? "true" : "false")
						   // [[BPR-0540]]. Reported inside the identity block
						   // rather than beside the counts, because the browser
						   // and panel rows read those counts as adjacent
						   // lines; this course composes no refresh slot at
						   // all, so what it states is that the shutdown left
						   // nothing keyed beside the credential it deleted.
						   << "\nDEVICE_FLOW_REFRESH_RETAINED:"
						   << (refreshRetained ? "true" : "false")
						   // [[BPR-0551]]. The same always-emitted cleanup verdict the
						   // renewal course prints, inside the identity block for the
						   // reason the retained flag is: the browser and panel rows
						   // read the counts below as adjacent lines.
						   << "\nDEVICE_FLOW_CLEANUP_FAILED:"
						   << (status.ShutdownCleanupFailed ? "true" : "false")
						   << '\n';
				}
				stream << "DEVICE_FLOW_ENROLLMENTS:"
					   << static_cast<unsigned long long>(
							  status.DeviceAuthorizationEnrollments)
					   << "\nDEVICE_FLOW_VAULT_STORES:"
					   << static_cast<unsigned long long>(
							  status.DeviceAuthorizationVaultStores)
					   << "\nDEVICE_FLOW_DURABLE_COPIES:"
					   << static_cast<unsigned long long>(
							  status.DeviceAuthorizationDurableCopies)
					   << "\nDEVICE_FLOW_TRANSPORT_SUBMISSIONS:"
					   << static_cast<unsigned long long>(
							  status.DeviceAuthorizationTransportSubmissions)
					   << '\n'
					   << (enrolled ? "DEVICE_FLOW_ENROLLED_OK\n"
									: "DEVICE_FLOW_ENROLLED_FAILED\n");
			} else if (aRun.Device.GhesCourse) {
				// [[BPR-0535]]. The enterprise negative, and the one course
				// whose claim is about which profile asked. The picker named a
				// GHES profile, the mounted panel was bound to it, and its
				// "Get a code" was pressed: the composed capability belongs to
				// GitHub.com, so the answer must be the typed refusal with
				// nothing built. Reported as two facts, because "the reviewer
				// pressed it and was refused" and "every other condition of
				// the refusal held" fail for different reasons.
				const auto ghesBeginRefused = aRun.Device.GhesBegan
					&& status.DeviceAuthorizationStage
						== bpr::core::device_authorization_stage::unavailable;
				const auto ghesRefusalPassed = ghesBeginRefused
					&& status.DeviceAuthorizationHostComposed
					&& status.DeviceAuthorizationPanelComposed
					&& status.DeviceAuthorizationPublications > 0U
					&& status.DeviceAuthorizationTransportReached == 0U;
				stream << "DEVICE_FLOW_GHES_BEGIN_REFUSED:"
					   << (ghesBeginRefused ? "true" : "false") << '\n'
					   << (ghesRefusalPassed
							   ? "DEVICE_FLOW_GHES_REFUSAL_OK\n"
							   : "DEVICE_FLOW_GHES_REFUSAL_FAILED\n");
			} else if (status.DeviceAuthorizationCapabilityRegistered) {
				// The registered claim is the refusal's mirror: the flow left
				// `unavailable` behind and the refusing transport was never
				// touched. Which terminal it reached depends on the
				// environment — cancelled with a network, failed without —
				// and the selector asserts the exact stage printed beside
				// this.
				const auto deviceStarted
					= status.DeviceAuthorizationHostComposed
					&& status.DeviceAuthorizationPublications > 0U
					&& status.DeviceAuthorizationStage
						!= bpr::core::device_authorization_stage::unavailable
					&& status.DeviceAuthorizationTransportReached == 0U;
				stream << (deviceStarted
							   ? "DEVICE_FLOW_REGISTERED_SELECTION_OK\n"
							   : "DEVICE_FLOW_REGISTERED_SELECTION_FAILED\n");
			} else {
				const auto deviceRefused
					= status.DeviceAuthorizationHostComposed
					&& status.DeviceAuthorizationPublications > 0U
					&& status.DeviceAuthorizationStage
						== bpr::core::device_authorization_stage::unavailable
					&& status.DeviceAuthorizationTransportReached == 0U;
				stream << (deviceRefused ? "DEVICE_FLOW_UNAVAILABLE_OK\n"
										 : "DEVICE_FLOW_UNAVAILABLE_FAILED\n");
			}
			// Last, and deliberately outside every line above it. [[BPR-0526]]
			// added a second reader of the same publications, and the point of
			// the marker is that adding or cutting it changes nothing the
			// existing contracts read — so it is printed after all of them
			// rather than between any two.
			if (aRun.Device.PanelCourse) {
				stream << "DEVICE_FLOW_PANEL_BEGAN:"
					   << (aRun.Device.PanelBegan ? "true" : "false") << '\n';
			}
			stream << "DEVICE_FLOW_PANEL_COMPOSED:"
				   << (status.DeviceAuthorizationPanelComposed ? "true"
															   : "false")
				   << '\n';
		}
		if (aRun.PublicPreview.Enabled) {
#if defined(BPR_BUILD_TESTING)
			if (aRun.BudgetExpired && aRun.PublicPreview.Course && !aRun.PublicPreview.Opened) {
				stream << "PUBLIC_PATH_WAIT:home-open-action-enabled\n";
			}
#endif
			// Separate facts again, and for the same reason: "the authority
			// was composed", "which answer the activation produced", and
			// "nothing was sent, no header was built, no vault was touched"
			// fail independently, and one verdict would hide which.
			// The mode lives on the accepted session, and a run reports its
			// markers after shutdown has closed that session. So the fact is
			// taken from what the run observed while the session was live --
			// `Opened` is set only once the status said signed out -- with the
			// live answer still leading, for the rows that never open one.
			const auto signedOut = status.PublicPreviewSignedOut
				|| aRun.PublicPreview.Opened
				|| aRun.PublicPreview.SignedOutObserved;
			const auto stageText = signedOut
				? "enabled"
				: (status.PublicPreviewPolicyRefused ? "refused"
													 : "unavailable");
			stream << "PUBLIC_PREVIEW_COMPOSED:"
				   << (status.PublicPreviewComposed ? "true" : "false")
				   << "\nPUBLIC_PREVIEW_STAGE:" << stageText
				   << "\nPUBLIC_PREVIEW_REQUESTS:"
				   << static_cast<unsigned long long>(
						  status.PublicPreviewRequests)
				   << "\nPUBLIC_PREVIEW_HEADER_EFFECTS:"
				   << static_cast<unsigned long long>(
						  status.PublicPreviewHeaderEffects)
				   << "\nPUBLIC_PREVIEW_VAULT_EFFECTS:"
				   << static_cast<unsigned long long>(
						  status.PublicPreviewVaultEffects)
				   << "\nPUBLIC_PREVIEW_SIGN_IN_REQUESTS:"
				   << static_cast<unsigned long long>(
						  status.PublicPreviewSignInRequests)
				   << '\n';
#if defined(BPR_BUILD_TESTING)
			if (aRun.PublicPreview.LiveCandidate) {
				// [[BPR-0316]]. The live candidate reports what the shipped
				// composition did, in the same shape the fixture course
				// reports it, plus the four facts only a real read can carry:
				// what reached the wire, what the shared budget said, which
				// mode the accepted snapshot was read in, and which head the
				// candidate resolved to. No body and no comment text: this
				// output goes on a card.
				stream << "PUBLIC_PREVIEW_REVIEW_COMMENT_GROUPS:"
					   << static_cast<unsigned long long>(
							  status.PublicPreviewReviewCommentGroups)
					   << "\nPUBLIC_PREVIEW_WRITE_REFUSALS:"
					   << static_cast<unsigned long long>(
							  status.PublicPreviewWriteRefusals)
					   << "\nPUBLIC_PREVIEW_LIVE_CANDIDATE_PRODUCTION_FACTORIES:"
					   << (aRun.PublicPreview.ProductionFactories ? "true"
																  : "false")
					   << '\n';
				// [[BPR-0316]]. What the count above was spent on: one line
				// per request the signed-out transport forwarded, in the order
				// it forwarded them, with the operation's contract name, the
				// page, how it ended and how long it took. Read from the
				// transport now rather than from the tick snapshot, so a run
				// whose budget expired mid-read still reports every request it
				// had already made -- an expired run is the case this exists
				// for. Never a body, never a URL, and no header beyond the
				// rate-limit triple a failure itself carried.
				const auto wireOperations
					= aApplication.public_preview_wire_operations();
				for (const auto& operation : wireOperations) {
					stream << "PUBLIC_PREVIEW_WIRE_OPERATION:"
						   << QString::fromStdString(operation.Operation) << ':'
						   << static_cast<unsigned long long>(operation.Page)
						   << ':' << QString::fromStdString(operation.Outcome)
						   << ':'
						   << static_cast<unsigned long long>(
								  operation.ElapsedMilliseconds)
						   << '\n';
				}
				// Costs nothing outside the process and says whether the
				// mechanism that bounds this read to one attempt is in place,
				// so the isolated dry run proves it and the authorized read
				// carries the same proof beside its own numbers.
				const auto singleAttempt
					= bpr::app::public_preview_single_attempt_self_check();
				stream << "PUBLIC_PREVIEW_WIRE_REQUESTS:"
					   << static_cast<unsigned long long>(
							  aRun.PublicPreview.WireRequests)
					   << "\nPUBLIC_PREVIEW_WIRE_CAPABILITY_PROBES:"
					   << static_cast<unsigned long long>(
							  aRun.PublicPreview.WireCapabilityProbes)
					   << "\nPUBLIC_PREVIEW_WIRE_CREDENTIALED_REFUSALS:"
					   << static_cast<unsigned long long>(
							  aRun.PublicPreview.WireCredentialedRefusals)
					   << "\nPUBLIC_PREVIEW_WIRE_SINGLE_ATTEMPT:"
					   << (singleAttempt ? "true" : "false")
					   << "\nPUBLIC_PREVIEW_BUDGET:"
					   << static_cast<unsigned long long>(
							  aRun.PublicPreview.BudgetLimit)
					   << '/'
					   << static_cast<unsigned long long>(
							  aRun.PublicPreview.BudgetRemaining)
					   << '/'
					   << static_cast<unsigned long long>(
							  aRun.PublicPreview.BudgetReset)
					   << "\nPUBLIC_PREVIEW_SNAPSHOT_MODE:"
					   << (aRun.PublicPreview.SnapshotSignedOut
							   ? "public_preview"
							   : "authenticated")
					   << "\nPUBLIC_PREVIEW_CANDIDATE:"
					   << QString::fromStdString(aRun.Expectations.Owner) << '/'
					   << QString::fromStdString(aRun.Expectations.Repository)
					   << '#' << aRun.Expectations.Number << ' '
					   << QString::fromStdString(aRun.PublicPreview.HeadOid)
					   // How long the whole course took. The run bound itself
					   // is the caller's business -- `--automated-run-budget-ms`
					   // stays required -- and this is what it was spent on.
					   << "\nPUBLIC_PREVIEW_LIVE_ELAPSED_MS:"
					   << static_cast<long long>(
							  std::chrono::duration_cast<
								  std::chrono::milliseconds>(
								  automated_clock::now() - aRun.Started)
								  .count())
					   << '\n';
				// The wiring claim, which a dry run makes on its own: the
				// signed-out authority was composed from the production
				// factories, no credentialed transport was even asked for, and
				// neither a header nor the vault was involved. The read claim
				// is added only when a read was asked for.
				auto livePassed = status.PublicPreviewComposed
					&& aRun.PublicPreview.ProductionFactories && singleAttempt
					&& !status.PublicPreviewUnavailable
					&& !status.PublicPreviewPolicyRefused
					&& aRun.PublicPreview.WireCredentialedRefusals == 0U
					&& aRun.PublicPreview.WireCapabilityProbes == 0U
					&& status.PublicPreviewHeaderEffects == 0U
					&& status.PublicPreviewVaultEffects == 0U
					&& status.PublicPreviewSignInRequests == 0U
					&& status.PublicPreviewSmartAcquisitions == 0U
					&& status.PublicPreviewPublications > 0U;
				if (aRun.PublicPreview.DryRun) {
					// The wiring claim on its own: the mode was entered over
					// the production authority and the run stopped there, with
					// nothing on the wire and no snapshot accepted.
					livePassed = livePassed && signedOut
						&& status.PublicPreviewRequests == 0U
						&& aRun.PublicPreview.WireRequests == 0U
						&& !aRun.PublicPreview.SnapshotSignedOut
						&& aRun.PublicPreview.HeadOid.empty();
				} else {
					livePassed = livePassed && signedOut
						&& status.PublicPreviewRequests >= 1U
						&& aRun.PublicPreview.WireRequests >= 1U
						&& aRun.PublicPreview.SnapshotSignedOut
						&& aRun.PublicPreview.BudgetObserved
						&& !aRun.PublicPreview.HeadOid.empty();
				}
				stream << (livePassed ? "PUBLIC_PREVIEW_LIVE_CANDIDATE_OK\n"
									  : "PUBLIC_PREVIEW_LIVE_CANDIDATE_FAILED\n");
			} else
#endif
				if (aRun.PublicPreview.Course) {
				// The enabled claim: the mode was entered, the read went
				// through the credential-free authority, the inline
				// conversation was observed, and neither an authorization
				// header nor the vault was involved in any of it.
				// [[BPR-0715]]. The read is not enough: the signed-out open
				// must reach an exact comparison, over the credential-free
				// smart-Git lease, before the mode counts as working.
				const auto enabled = status.PublicPreviewComposed && signedOut
					&& !status.PublicPreviewUnavailable
					&& status.PublicPreviewRequests >= 1U
					&& status.PublicPreviewHeaderEffects == 0U
					&& status.PublicPreviewVaultEffects == 0U
					&& status.PublicPreviewReviewCommentsObserved
					&& status.PublicPreviewWriteRefusals == 2U
					&& status.PublicPreviewPublications > 0U
					&& (aRun.PublicPreview.SettledEpoch == bpr::core::epoch_status::ready
						|| (aRun.PublicPreview.RewrittenBase && aRun.PublicPreview.SettledEpoch == bpr::core::epoch_status::unavailable
							&& aRun.PublicPreview.SettledMergeBaseUnavailable))
					&& aRun.PublicPreview.SettledOccurrenceCount >= (aRun.PublicPreview.EmptyTimeline ? 1U : 3U)
					&& aRun.PublicPreview.SettledHistoryIncomplete
					&& (!aRun.PublicPreview.awaits_historical_retention()
						|| aRun.PublicPreview.HistoricalRetained);
				stream << "PUBLIC_PREVIEW_REVIEW_COMMENT_GROUPS:"
					   << static_cast<unsigned long long>(
							  status.PublicPreviewReviewCommentGroups)
					   << "\nPUBLIC_PREVIEW_WRITE_REFUSALS:"
					   << static_cast<unsigned long long>(
							  status.PublicPreviewWriteRefusals)
					   << "\nPUBLIC_PREVIEW_EPOCH_STATUS:"
					   << static_cast<unsigned>(aRun.PublicPreview.SettledEpoch)
					   << "\nPUBLIC_PREVIEW_OCCURRENCES:"
					   << static_cast<unsigned long long>(aRun.PublicPreview.SettledOccurrenceCount)
					   << "\nPUBLIC_PREVIEW_HISTORY_INCOMPLETE:"
					   << (aRun.PublicPreview.SettledHistoryIncomplete ? "true" : "false")
					   << "\nPUBLIC_PREVIEW_EPOCH_LINE_HISTORY:"
					   << aRun.PublicPreview.SettledHistoryText
					   << "\nPUBLIC_PREVIEW_SMART_ACQUISITIONS:"
					   << static_cast<unsigned long long>(
							  status.PublicPreviewSmartAcquisitions)
					   << '\n'
					   << (enabled ? "PUBLIC_PREVIEW_ENABLED_OK\n"
								   : "PUBLIC_PREVIEW_ENABLED_FAILED\n");
				// [[BPR-0829]]. Named when the run ended still waiting, so an expired
				// budget reads as the retention it waited on.
				if (aRun.PublicPreview.awaits_historical_retention()
					&& !aRun.PublicPreview.HistoricalRetained) {
					stream << "PUBLIC_PREVIEW_WAITING_FOR:retained force-push occurrences\n";
				}
				if (aRun.PublicPreview.MissingHistoricalBase) {
					stream << (aRun.PublicPreview.MissingHistoricalBaseShown ? "PUBLIC_PREVIEW_MISSING_BASE_OK\n" : "PUBLIC_PREVIEW_MISSING_BASE_FAILED\n");
				}
				if (aRun.PublicPreview.RewrittenBase) {
					stream << "PUBLIC_PREVIEW_REWRITTEN_BASE_GATE:" << aRun.PublicPreview.RewrittenBaseGate << '\n'
						   << (aRun.PublicPreview.RewrittenBaseShown && aRun.PublicPreview.RewrittenBaseSelectionDenied
								   ? "PUBLIC_PREVIEW_REWRITTEN_BASE_UNAVAILABLE_OK\n"
								   : "PUBLIC_PREVIEW_REWRITTEN_BASE_UNAVAILABLE_FAILED\n");
				}
				// [[BPR-1340]]. After the enabled verdict, whose rows the public
				// path matches in one run of lines.
				stream << "PUBLIC_PREVIEW_EPOCH_LINE_LABELS:" << aRun.PublicPreview.SettledLineLabels.join(QStringLiteral(" | ")) << '\n';
				if (aRun.PublicPreview.DragCourse) {
					stream << "PUBLIC_PREVIEW_HANDLE_DRAG_GATE:" << aRun.PublicPreview.DragGate << '\n'
						   << "PUBLIC_PREVIEW_HANDLE_DRAG_STEPS:" << aRun.PublicPreview.DragSteps.join(QStringLiteral(" | ")) << '\n'
						   << "PUBLIC_PREVIEW_HANDLE_DRAG_MOVED:left=" << (aRun.PublicPreview.DragLeftMoved ? 1 : 0)
						   << ":right=" << (aRun.PublicPreview.DragRightMoved ? 1 : 0)
						   << ":key=" << (aRun.PublicPreview.DragKeyMoved ? 1 : 0) << '\n'
						   << (aRun.PublicPreview.DragRightMoved && aRun.PublicPreview.DragLeftMoved && aRun.PublicPreview.DragKeyMoved
								   ? "PUBLIC_PREVIEW_HANDLE_DRAG_OK\n"
								   : "PUBLIC_PREVIEW_HANDLE_DRAG_FAILED\n");
				}
				if (aRun.PublicPreview.HistoricalCourse) {
					stream << (aRun.PublicPreview.HistoricalHandleMoved
								   ? "PUBLIC_PREVIEW_HISTORICAL_HANDLE_OK\n"
								   : "PUBLIC_PREVIEW_HISTORICAL_HANDLE_FAILED\n");
				}
			} else if (aRun.PublicPreview.Enterprise && status.PublicPreviewComposed) {
				// The enterprise claim is the composition refusal's mirror:
				// the authority was composed and the core policy still refused
				// the mode, before a request was built.
				const auto refused = status.PublicPreviewComposed
					&& status.PublicPreviewPolicyRefused && !signedOut
					&& status.PublicPreviewRequests == 0U
					&& status.PublicPreviewHeaderEffects == 0U
					&& status.PublicPreviewVaultEffects == 0U
					&& status.PublicPreviewPublications > 0U;
				stream << (refused ? "PUBLIC_PREVIEW_REFUSED_OK\n"
								   : "PUBLIC_PREVIEW_REFUSED_FAILED\n");
			} else if (status.PublicPreviewComposed) {
				// [[BPR-0316]]. A selection that is enabled activates with no
				// request at all: the mode is entered from the composed
				// authority and nothing is read until a reviewer asks for
				// something. So the enabled verdict for a plain probe is
				// exactly the opposite of the fixture course's -- zero
				// requests rather than at least one -- and a build whose
				// selection ships enabled reports it without a course flag.
				const auto enabled = signedOut
					&& !status.PublicPreviewUnavailable
					&& !status.PublicPreviewPolicyRefused
					&& status.PublicPreviewRequests == 0U
					&& status.PublicPreviewHeaderEffects == 0U
					&& status.PublicPreviewVaultEffects == 0U
					&& status.PublicPreviewSmartAcquisitions == 0U
					&& status.PublicPreviewPublications > 0U;
				stream << (enabled ? "PUBLIC_PREVIEW_ENABLED_OK\n"
								   : "PUBLIC_PREVIEW_ENABLED_FAILED\n");
			} else {
				// The shipped selection where it is unavailable. Composed
				// nothing, answered `public_preview_unavailable`, said so
				// where a reviewer can see it, and sent nothing of any kind.
				const auto unavailable = !status.PublicPreviewComposed
					&& status.PublicPreviewUnavailable && !signedOut
					&& status.PublicPreviewRequests == 0U
					&& status.PublicPreviewHeaderEffects == 0U
					&& status.PublicPreviewVaultEffects == 0U
					&& status.PublicPreviewSmartAcquisitions == 0U
					&& status.PublicPreviewPublications > 0U;
				stream << (unavailable ? "PUBLIC_PREVIEW_UNAVAILABLE_OK\n"
									   : "PUBLIC_PREVIEW_UNAVAILABLE_FAILED\n");
			}
		}
#if defined(BPR_BUILD_TESTING)
		if (aRun.Fixture && !aRun.ReviewLedgerCompositionProbe.has_value()
			&& aRun.EpochPhase
				!= bpr::app::detail::github_epoch_fixture_phase::single) {
			const auto phase = aRun.EpochPhase
					== bpr::app::detail::github_epoch_fixture_phase::seed
				? QStringLiteral("SEED")
				: QStringLiteral("REUSE");
			stream << "EPOCH_FIXTURE_" << phase << (passed ? "_OK\n" : "_FAILED\n");
		}
		if (aRun.Fixture
			&& aRun.MaintenanceProbe
				!= automated_run::epoch_maintenance_probe::none) {
			const auto marker = aRun.MaintenanceProbe
					== automated_run::epoch_maintenance_probe::prune
				? QStringLiteral("EPOCH_MAINTENANCE_PRUNE")
				: aRun.MaintenanceProbe
					== automated_run::epoch_maintenance_probe::
						verify_pruned_and_delete
				? QStringLiteral("EPOCH_MAINTENANCE_PRUNED_RESTART_DELETE")
				: QStringLiteral("EPOCH_MAINTENANCE_DELETED_RESTART");
			stream << marker << (passed ? "_OK\n" : "_FAILED\n");
		}
#endif
		if (!passed) {
			const auto& window = aApplication.window();
			stream << "PUBLIC_PATH_STAGE:"
				   << (aRun.FailedStage >= 0 ? aRun.FailedStage
											 : static_cast<int>(aRun.Stage))
				   << '\n'
				   // The verdict is a conjunction of six facts, and five of
				   // them used to be invisible. A failure that reported only
				   // the stage named `shutdown` every time, because that is
				   // where the run ends regardless of which fact was false.
				   << "PUBLIC_PATH_VERDICT:"
				   << "presentation=" << (aRun.PresentationPassed ? 1 : 0)
				   << " shutdown_complete=" << (status.ShutdownComplete ? 1 : 0)
				   << " cleanup_failed=" << (status.ShutdownCleanupFailed ? 1 : 0)
				   << " epoch_projection_failed="
				   << (status.EpochProjectionDeliveryFailed ? 1 : 0)
				   << " epoch_handoff_failed="
				   << (status.EpochHandoffDeliveryFailed ? 1 : 0)
				   // [[BPR-0647]]. Last, because the native appearance contract
				   // matches the first three facts as one literal.
				   << " overview=" << (aRun.OverviewShown && aRun.OverviewReturned ? 1 : 0) << '\n'
				   // [[BPR-0875]]. Which cleanup refused, printed after the
				   // verdict so no existing expectation moves, and only when one
				   // did: `<source>:<path-or-window>:<error>`.
				   << QString::fromStdString(
						  status.ShutdownCleanupFailed
							  ? "PUBLIC_PATH_CLEANUP_SOURCE:"
								  + (aApplication.shutdown_cleanup_detail().empty()
										 ? std::string{ "unnamed" }
										 : aApplication.shutdown_cleanup_detail())
								  + "\n"
							  : std::string{ })
				   // Which of the four narrowing groups rejected the run. The
				   // first `0` names the group to look in.
				   << "PUBLIC_PATH_GROUPS:"
				   << "core=" << (passedCoreFacts ? 1 : 0)
				   << " fixture=" << (passedFixture ? 1 : 0)
				   << " maintenance=" << (passedMaintenance ? 1 : 0)
				   << " render=" << (renderSaved ? 1 : 0) << '\n'
				   << "PUBLIC_PATH_STATUS:"
				   << QString::fromStdString(window.github_status_text()) << '\n'
				   << "PUBLIC_PATH_DIAGNOSTIC:"
				   << QString::fromStdString(window.github_diagnostic_text()) << '\n'
				   << "PUBLIC_PATH_ACCOUNT:"
				   << QString::fromStdString(window.active_account_text()) << '\n'
				   << "PUBLIC_PATH_CONVERSATIONS:roots="
				   << aRun.LastConversationRows << ":identities=";
			for (const auto& identity : aRun.LastConversationIdentities) {
				stream << QString::fromStdString(identity) << ',';
			}
			stream << ":file=" << aRun.LastConversationFileAnchored << ':'
				   << aRun.LastConversationFileMatchesFixture << ":anchor=";
			if (aRun.LastConversationAnchor.has_value()) {
				stream << (aRun.LastConversationAnchor->Side
								   == bpr::core::diff_side::left
							   ? "left"
							   : "right")
					   << ':' << aRun.LastConversationAnchor->Line;
			} else {
				stream << "none";
			}
			stream << '\n'
				   << "PUBLIC_PATH_EPOCH_STATUS:"
				   << (aRun.LastEpochStatus.isEmpty()
						   ? window.epoch_selectors()->status_text()
						   : aRun.LastEpochStatus)
				   << '\n'
				   << "PUBLIC_PATH_EPOCH_COMPARISON:"
				   << (aRun.LastEpochComparison.isEmpty()
						   ? window.epoch_selectors()->comparison_text()
						   : aRun.LastEpochComparison)
				   << '\n'
				   << "PUBLIC_PATH_EPOCH_PAIR:"
				   << (aRun.LastEpochLeft.isEmpty()
						   ? window.epoch_selectors()->left_oid_editor()->text()
						   : aRun.LastEpochLeft)
				   << ':'
				   << (aRun.LastEpochRight.isEmpty()
						   ? window.epoch_selectors()->right_oid_editor()->text()
						   : aRun.LastEpochRight)
				   << ':'
				   << (aRun.LastEpochLeftRow >= 0
						   ? aRun.LastEpochLeftRow
						   : window.epoch_selectors()->left_selector()->currentIndex())
				   << ':'
				   << (aRun.LastEpochRightRow >= 0
						   ? aRun.LastEpochRightRow
						   : window.epoch_selectors()->right_selector()->currentIndex())
				   << ':'
				   << static_cast<unsigned long long>(
						  aRun.LastEpochCount != 0U
							  ? aRun.LastEpochCount
							  : window.epoch_selectors()
									->history_model()
									->epoch_count())
				   << ':'
				   << (aRun.LastEpochHistoryEnabled
							   || window.epoch_selectors()
									  ->load_history_action()
									  ->isEnabled()
						   ? 1
						   : 0)
				   << '\n'
				   << "PUBLIC_PATH_EPOCH_CORE_STATUS:"
				   << aRun.LastEpochCoreStatus << '\n';
#if defined(BPR_BUILD_TESTING)
			if (aRun.FailedStage
				== static_cast<int>(automated_run::stage::epoch_refresh)) {
				const auto* const title = window.findChild<QLabel*>(
					QStringLiteral("pullRequestTitle"));
				const auto identities = fixture_conversation_identities(
					*window.conversation_model());
				const auto& expectedIdentities
					= aRun.LastEpochRefreshFocused
					? aRun.Expectations.ExpectedFocusedConversationIdentities
					: aRun.Expectations.ExpectedConversationIdentities;
				const auto expectedThreadValid
					= !aRun.Expectations.ExpectedThreadId.has_value()
					|| window.conversation_model()
						   ->index_for_id(*aRun.Expectations.ExpectedThreadId)
						   .isValid();
				const auto causeRow = fixture_anchor_row(
					*window.epoch_selectors()->history_model(),
					2U,
					bpr::core::comparison_anchor_kind::epoch_head);
				const auto causeActual = causeRow >= 0
					? window.epoch_selectors()
						  ->history_model()
						  ->index(causeRow, 0)
						  .data(bpr::qt::epoch_history_model::primary_cause_role)
						  .toInt()
					: -1;
				const auto report      = [&stream](
											 const std::string_view aTerm,
											 const auto&            aExpected,
											 const auto&            aActual) {
					stream << "EPOCH_REFRESH_PRESENTATION_TERM:"
						   << QByteArray{ aTerm.data(), static_cast<qsizetype>(aTerm.size()) }
						   << ":expected=" << aExpected << ":actual=" << aActual << '\n';
				};
				report(
					"status",
					QStringLiteral("Pull request ready."),
					fixture_diagnostic_text(QString::fromStdString(
						window.github_status_text())));
				report(
					"account",
					QString::fromStdString(aRun.Expectations.ExpectedAccountText),
					fixture_diagnostic_text(QString::fromStdString(
						window.active_account_text())));
				report(
					"host",
					QString::fromStdString(aRun.ExpectedActiveHostText),
					fixture_diagnostic_text(QString::fromStdString(
						window.active_host_text())));
				report("open-action", true, window.github_open_action()->isEnabled());
				report(
					"refresh-action",
					true,
					window.github_refresh_action()->isEnabled());
				report("title-present", true, title != nullptr);
				report(
					"title-text",
					QString::fromStdString(aRun.Expectations.ExpectedTitle),
					fixture_diagnostic_text(
						title != nullptr ? title->text() : QString{ }));
				report(
					"conversation-roots",
					aRun.LastEpochRefreshFocused ? aRun.Expectations.ExpectedFocusedConversationRows : aRun.Expectations.ExpectedConversationRows,
					window.conversation_model()->rowCount());
				report(
					"expected-thread-valid",
					true,
					expectedThreadValid);
				report(
					"github-full-resets",
					0U,
					window.statistics().GithubFullResets);
				report(
					"epoch-cause",
					static_cast<int>(
						bpr::core::epoch_primary_cause::force_push_rebase),
					causeActual);
				stream << "EPOCH_REFRESH_IDENTITY:" << aRun.LastEpochRefreshIdentity << '\n';
				stream << "EPOCH_REFRESH_PRESENTATION_IDENTITIES:expected=";
				for (const auto& identity : expectedIdentities) {
					stream << QString::fromStdString(identity) << ',';
				}
				stream << ":actual=";
				for (const auto& identity : identities) {
					stream << QString::fromStdString(identity) << ',';
				}
				stream << ":passed=" << (identities == expectedIdentities)
					   << ":cause_row=" << causeRow << '\n';
			}
			if (aRun.MaintenanceProbe
				!= automated_run::epoch_maintenance_probe::none) {
				const auto maintenance = bpr::app::detail::
					github_application_fixture_access::maintenance_evidence(
						aApplication, aRun.MaintenanceTarget);
				// What the probe was still waiting for. Without it a stalled
				// maintenance run reported only `PUBLIC_PATH_STAGE:14`, which
				// names the stage every probe waits in and none of the ten
				// conditions it waits on. BPR-0447.
				stream << "PUBLIC_PATH_MAINTENANCE_GATE:"
					   << (aRun.MaintenanceGate != nullptr ? aRun.MaintenanceGate
														   : "none")
					   << '\n';
				stream << "PUBLIC_PATH_MAINTENANCE_EVIDENCE:"
					   << maintenance.PruneIntentDispatchCount << ':'
					   << maintenance.DeleteIntentDispatchCount << ':'
					   << maintenance.CatalogRevision << ':'
					   << maintenance.TargetBaseRefPresent << ':'
					   << maintenance.TargetHeadRefPresent << ':'
					   << maintenance.NonTargetBaseRefPresent << ':'
					   << maintenance.NonTargetHeadRefPresent << ':'
					   << maintenance.RepositoryPresent << ':'
					   << maintenance.CacheDeletionMarkerPresent << ':'
					   << maintenance.TargetBaseCacheDeleted << ':'
					   << maintenance.TargetHeadCacheDeleted << ':'
					   << maintenance.RetiredRepositoryPresent << ':'
					   << maintenance.RetiredCacheDeletionMarkerPresent << ':'
					   << maintenance.TargetBaseAvailability << ':'
					   << maintenance.TargetHeadAvailability << '\n';
			}
#endif
		}
#if defined(BPR_BUILD_TESTING)
		if (fixtureCourseRan) {
			stream << (aRun.ReviewLedgerCompositionProbe.has_value()
						   ? fixtureFactsPassed
							   ? "GITHUB_FIXTURE_REVIEW_LEDGER_OK:"
							   : "GITHUB_FIXTURE_REVIEW_LEDGER_FAILED:"
						   : fixtureFactsPassed ? "GITHUB_FIXTURE_OK:"
												: "GITHUB_FIXTURE_FAILED:")
				   << QString::fromStdString(aRun.FixtureName) << '\n';
			if (!passed) {
				stream << "GITHUB_FIXTURE_EVIDENCE:"
					   << fixtureEvidence.RecordingConsumed
					   << fixtureEvidence.CapabilityProbeConsumed
					   << fixtureEvidence.BootstrapTransportSelected
					   << fixtureEvidence.AccountTransportSelected
					   << fixtureEvidence.CredentialStored
					   << fixtureEvidence.CredentialRetrieved
					   << fixtureEvidence.CredentialDeleted
					   << fixtureEvidence.SecretRetained << ':'
					   << fixtureEvidence.RecordingFailure << ':'
					   << fixtureEvidence.AccountReadCount << ':'
					   << fixtureEvidence.LastReadOperation << '\n';
				stream << "GITHUB_FIXTURE_SMART_EVIDENCE:"
					   << fixtureEvidence.SmartAcquireCount << ':'
					   << fixtureEvidence.SmartDiscoveryCount << ':'
					   << fixtureEvidence.SmartLsRefsCount << ':'
					   << fixtureEvidence.SmartFetchCount << '\n';
			}
		}
		if (aRun.DiffProbe) {
			stream << (passed ? "DIFF_WORKBENCH_OK\n"
							  : "DIFF_WORKBENCH_FAILED\n");
			stream << (aRun.DiffInteractionEvidencePassed
						   ? "DIFF_INTERACTION_EVIDENCE_OK\n"
						   : "DIFF_INTERACTION_EVIDENCE_FAILED\n");
			stream << (aRun.ConversationAnchorEvidencePassed
						   ? "CONVERSATION_ANCHOR_EVIDENCE_OK\n"
						   : "CONVERSATION_ANCHOR_EVIDENCE_FAILED\n");
			stream << (aRun.SyntaxThemeRepaintPassed
						   ? "SYNTAX_THEME_REPAINT_OK\n"
						   : "SYNTAX_THEME_REPAINT_FAILED\n");
			if (aRun.ThemeCustomizationPath.has_value()) {
				stream << (aRun.ThemeCustomizationPassed
							   ? "APPEARANCE_THEME_CUSTOMIZATION_OK\n"
							   : "APPEARANCE_THEME_CUSTOMIZATION_FAILED\n");
			}
		}
		if (aRun.DiffShutdownProbe) {
			stream << (passed ? "DIFF_WORKBENCH_SHUTDOWN_OK\n"
							  : "DIFF_WORKBENCH_SHUTDOWN_FAILED\n");
		}
		if (aRun.WorkbenchCompositionProbe) {
			const auto& evidence = aRun.WorkbenchCompositionEvidence;
			stream
				<< (evidence.ExactAuthority
						? "WORKBENCH_AUTHORITY_WIRE_OK\n"
						: "WORKBENCH_AUTHORITY_WIRE_FAILED\n")
				<< (evidence.BoundedObservation
						? "WORKBENCH_BOUNDED_OBSERVATION_OK\n"
						: "WORKBENCH_BOUNDED_OBSERVATION_FAILED\n")
				<< (evidence.IntentDispatch
						? "WORKBENCH_INTENT_WIRE_OK\n"
						: "WORKBENCH_INTENT_WIRE_FAILED\n")
				<< (evidence.ProjectionDelivery
						? "WORKBENCH_PROJECTION_WIRE_OK\n"
						: "WORKBENCH_PROJECTION_WIRE_FAILED\n")
				<< (evidence.FileGesture
						? "WORKBENCH_FILE_GESTURE_OK\n"
						: "WORKBENCH_FILE_GESTURE_FAILED\n")
				<< (evidence.SelectedDiffRequest
						? "WORKBENCH_SELECTED_DIFF_REQUEST_OK\n"
						: "WORKBENCH_SELECTED_DIFF_REQUEST_FAILED\n")
				<< (evidence.ExactComparison
						? "WORKBENCH_EXACT_COMPARISON_OK\n"
						: "WORKBENCH_EXACT_COMPARISON_FAILED\n")
				<< (evidence.ChangeDispatch
						? "WORKBENCH_CHANGE_WIRE_OK\n"
						: "WORKBENCH_CHANGE_WIRE_FAILED\n")
				<< (evidence.DrawerWidthDispatch
						? "WORKBENCH_DRAWER_WIDTH_WIRE_OK\n"
						: "WORKBENCH_DRAWER_WIDTH_WIRE_FAILED\n")
				<< (evidence.SessionSettingsFallback
						? "WORKBENCH_SESSION_FALLBACK_OK\n"
						: "WORKBENCH_SESSION_FALLBACK_FAILED\n")
				<< (evidence.MismatchPreserved
						? "WORKBENCH_IDENTITY_MISMATCH_OK\n"
						: "WORKBENCH_IDENTITY_MISMATCH_FAILED\n")
				<< (evidence.InvalidationSuperseded
						? "WORKBENCH_INVALIDATION_WIRE_OK\n"
						: "WORKBENCH_INVALIDATION_WIRE_FAILED\n")
				<< (evidence.FailureDelivery
						? "WORKBENCH_FAILURE_WIRE_OK\n"
						: "WORKBENCH_FAILURE_WIRE_FAILED\n")
				<< (evidence.FixtureDiffHelperUnused
						? "WORKBENCH_FIXTURE_DIFF_HELPER_UNUSED_OK\n"
						: "WORKBENCH_FIXTURE_DIFF_HELPER_UNUSED_FAILED\n")
				<< (aRun.WorkbenchCompositionPassed
						? "WORKBENCH_COMPOSITION_TRACE_OK\n"
						: "WORKBENCH_COMPOSITION_TRACE_FAILED\n");
		}
		if (aRun.UIforEtwSelectedDiffProbe) {
			const auto& evidence = aRun.UIforEtwSelectedDiffEvidence;
			stream
				<< (evidence.ExactCommitPair
						? "UIFORETW_EXACT_COMMIT_PAIR_OK\n"
						: "UIFORETW_EXACT_COMMIT_PAIR_FAILED\n")
				<< (evidence.ResourceGesture
						? "UIFORETW_RESOURCE_GESTURE_OK\n"
						: "UIFORETW_RESOURCE_GESTURE_FAILED\n")
				<< (evidence.ResourceExactBlobs
						? "UIFORETW_RESOURCE_BLOBS_OK\n"
						: "UIFORETW_RESOURCE_BLOBS_FAILED\n")
				<< (evidence.ResourceIntralinePair
						? "UIFORETW_RESOURCE_INTRALINE_OK\n"
						: "UIFORETW_RESOURCE_INTRALINE_FAILED\n")
				<< (evidence.ResourceRolePaint
						? "UIFORETW_RESOURCE_ROLE_OK\n"
						: "UIFORETW_RESOURCE_ROLE_FAILED\n")
				<< (evidence.RcGesture ? "UIFORETW_RC_GESTURE_OK\n"
									   : "UIFORETW_RC_GESTURE_FAILED\n")
				<< (evidence.RcExactBlobs ? "UIFORETW_RC_BLOBS_OK\n"
										  : "UIFORETW_RC_BLOBS_FAILED\n")
				<< (evidence.RcIntralinePairs
						? "UIFORETW_RC_INTRALINE_OK\n"
						: "UIFORETW_RC_INTRALINE_FAILED\n")
				<< (evidence.RcRolePaint ? "UIFORETW_RC_ROLE_OK\n"
										 : "UIFORETW_RC_ROLE_FAILED\n")
				<< (evidence.FocusedReviewLayout
						? "UIFORETW_FOCUSED_REVIEW_LAYOUT_OK\n"
						: "UIFORETW_FOCUSED_REVIEW_LAYOUT_FAILED\n")
				<< (evidence.FixtureDiffHelperUnused
						? "UIFORETW_FIXTURE_DIFF_HELPER_UNUSED_OK\n"
						: "UIFORETW_FIXTURE_DIFF_HELPER_UNUSED_FAILED\n")
				<< (aRun.UIforEtwSelectedDiffPassed
						? "UIFORETW_SELECTED_DIFF_TRACE_OK\n"
						: "UIFORETW_SELECTED_DIFF_TRACE_FAILED\n")
				<< (aRun.UIforEtwSelectedDiffCaptured
						? "UIFORETW_SELECTED_DIFF_EVIDENCE_OK\n"
						: "UIFORETW_SELECTED_DIFF_EVIDENCE_FAILED\n");
		}
		if (aRun.ReviewLedgerCompositionProbe.has_value()) {
			const auto  course   = *aRun.ReviewLedgerCompositionProbe;
			const auto  name     = course
					== bpr::app::detail::review_ledger_composition_probe::seed
				? QStringLiteral("SEED")
				: course == bpr::app::detail::review_ledger_composition_probe::reopen
				? QStringLiteral("REOPEN")
				: QStringLiteral("UNAVAILABLE");
			const auto& evidence = aRun.ReviewLedgerCompositionEvidence;
			stream << "REVIEW_LEDGER_COMPOSITION_" << name
				   << (aRun.ReviewLedgerCompositionPassed ? "_OK\n" : "_FAILED\n")
				   << "REVIEW_LEDGER_COMPOSITION_EVIDENCE:"
				   << evidence.ExactAuthority << evidence.HostComposed
				   << evidence.RealFileGesture << evidence.RealSelectedDiff
				   << evidence.ExactMaterial
				   << evidence.ExpectedPreGesturePersistence
				   << evidence.ReceiptLoadedOnEntry << evidence.GestureSequence
				   << evidence.DurableReceipt << evidence.ActionabilityProjection
				   << evidence.PrivateRecords << evidence.PublicPathAvailable
				   << evidence.UnavailableVisible << evidence.HostOnlyProbe
				   << evidence.ReadStateObserved << '\n';
			if (!evidence.ProgressMark.empty()) {
				stream << "REVIEW_LEDGER_PROGRESS_MARK:" << QString::fromStdString(evidence.ProgressMark) << '\n';
			}
		}
		if (aRun.ThreadedReplyProbe) {
			const auto& evidence = aRun.ThreadedReplyEvidence;
			stream << (aRun.ThreadedReplyPassed ? "THREADED_REPLY_OK\n" : "THREADED_REPLY_FAILED\n")
				   << "THREADED_REPLY_EVIDENCE:" << evidence.ReplyDrafted << evidence.ReplyPublished
				   << evidence.ReplyUnderThread << evidence.ResolveAsked << evidence.ThreadResolved << '\n';
			stream << "THREADED_REPLY_DIAGNOSTIC:" << QString::fromStdString(aRun.ThreadedReplyDiagnostic) << '\n';
			// [[BPR-1841]]. Resolve and reopen ask GitHub for the two changes
			// and nothing else, and reset nothing.
			if (evidence.ResolveCostMeasured) {
				stream << (evidence.ResolveMinimal ? "THREAD_RESOLUTION_MINIMAL_OK\n" : "THREAD_RESOLUTION_MINIMAL_FAILED\n")
					   << "THREAD_RESOLUTION_COST:reads=" << evidence.ResolveReads << " resolutions=" << evidence.ResolveProviderCalls
					   << " modelResets=" << evidence.ResolveModelResets << " rowsChanged=" << evidence.ResolveRowsChanged
					   << " finderRebuilds=" << evidence.ResolveFinderRebuilds << " cardLayouts=" << evidence.ResolveCardLayouts
					   << " refreshInFlight=" << (evidence.ResolveRefreshInFlight ? 1 : 0) << " overviewBuilds=" << evidence.ResolveOverviewBuilds
					   << " overviewUpdates=" << evidence.ResolveOverviewUpdates << " overviewCounted=" << (evidence.ResolveOverviewCounted ? 1 : 0) << '\n';
			}
			if (evidence.ReactionsRead || evidence.Reopened || evidence.ReopenShownAtOnce) {
				stream << (evidence.ReactionReconciled ? "REACTION_OK\n" : "REACTION_FAILED\n")
					   << "REACTION_EVIDENCE:" << evidence.ReopenShownAtOnce << evidence.Reopened << evidence.ReactionsRead << evidence.ReactionShown
					   << evidence.ReactionConfirmed << evidence.ReactionRemoved << evidence.PickerReacted << evidence.ReactionReconciled << '\n';
			}
			if (evidence.DescriptionOffered) {
				stream << (evidence.DescriptionNewerLoaded ? "DESCRIPTION_EDIT_OK\n" : "DESCRIPTION_EDIT_FAILED\n")
					   << "DESCRIPTION_EDIT_EVIDENCE:" << evidence.DescriptionOffered << evidence.DescriptionSavedOnce << evidence.DescriptionShownAfterRead
					   << evidence.DescriptionConflictRefused << evidence.DescriptionNewerLoaded << '\n';
			}
			if (evidence.CommentEditOffered) {
				stream << (evidence.CommentEditNewerLoaded ? "COMMENT_EDIT_OK\n" : "COMMENT_EDIT_FAILED\n")
					   << "COMMENT_EDIT_EVIDENCE:" << evidence.CommentEditOffered << evidence.CommentEditSavedOnce << evidence.CommentEditShownAfterRead
					   << evidence.CommentEditConflictRefused << evidence.CommentEditNewerLoaded << '\n';
			}
			if (evidence.ReviewerOffered) {
				stream << (evidence.ReviewerNotRepeated ? "REVIEWER_REQUEST_OK\n" : "REVIEWER_REQUEST_FAILED\n")
					   << "REVIEWER_REQUEST_EVIDENCE:" << evidence.ReviewerOffered << evidence.ReviewerSearched << evidence.ReviewerRequestedOnce
					   << evidence.ReviewerNotRepeated << '\n';
				// [[BPR-1849]]. A request shows in People at once and reads nothing.
				if (evidence.ReviewerCostMeasured) {
					stream << (evidence.ReviewerMinimal ? "REVIEWER_REQUEST_MINIMAL_OK\n" : "REVIEWER_REQUEST_MINIMAL_FAILED\n")
						   << "REVIEWER_REQUEST_COST:reads=" << evidence.ReviewerReads << " overviewBuilds=" << evidence.ReviewerOverviewBuilds
						   << " peopleUpdates=" << evidence.ReviewerOverviewUpdates << " refreshInFlight=" << (evidence.ReviewerRefreshInFlight ? 1 : 0)
						   << " shownAtOnce=" << (evidence.ReviewerShownAtOnce ? 1 : 0) << " confirmed=" << (evidence.ReviewerConfirmed ? 1 : 0)
						   << " rolledBack=" << (evidence.ReviewerRolledBack ? 1 : 0) << " shownMicros=" << evidence.ReviewerShownMicros
						   << " answeredMicros=" << evidence.ReviewerAnsweredMicros << '\n';
				}
				// [[BPR-1809]]. Remove on People's request writes once.
				if (evidence.ReviewerRemoveOffered) {
					stream << (evidence.ReviewerRemovalNotRepeated ? "REVIEWER_REMOVAL_OK\n" : "REVIEWER_REMOVAL_FAILED\n")
						   << "REVIEWER_REMOVAL_EVIDENCE:" << evidence.ReviewerRemoveOffered << evidence.ReviewerRemovingAtOnce << evidence.ReviewerRemovedOnce
						   << evidence.ReviewerRemovalNotRepeated << '\n';
				}
				stream << (evidence.TeamReviewCompleted ? "TEAM_REVIEW_OK\n" : "TEAM_REVIEW_FAILED\n");
				// [[BPR-2601]]. A reviewer chosen is offered a re-request first.
				stream << "REVIEWER_REREQUEST_EVIDENCE:" << evidence.ReviewerRerequestOffered << evidence.ReviewerRerequestAsked << '\n';
			}
		}
		if (aRun.ThreadedReplyProbe && aRun.ThreadedReplyEvidence.DraftOffered) {
			// [[BPR-1852]]. Ready for review shows at once, writes once and
			// reads nothing; a refused Convert to draft is withdrawn.
			const auto& evidence = aRun.ThreadedReplyEvidence;
			stream << (evidence.DraftRolledBack ? "DRAFT_STATE_OK\n" : "DRAFT_STATE_FAILED\n")
				   << "DRAFT_STATE_EVIDENCE:" << evidence.DraftOffered << evidence.DraftShownAtOnce << evidence.DraftReadyOnce << evidence.DraftRolledBack << '\n'
				   << (evidence.DraftMinimal ? "DRAFT_STATE_MINIMAL_OK\n" : "DRAFT_STATE_MINIMAL_FAILED\n")
				   << "DRAFT_STATE_COST:reads=" << evidence.DraftReads << " overviewBuilds=" << evidence.DraftOverviewBuilds << " inPlace=" << evidence.DraftOverviewUpdates
				   << " refreshInFlight=" << (evidence.DraftRefreshInFlight ? 1 : 0) << " answeredMicros=" << evidence.DraftAnsweredMicros << '\n';
		}
		if (aRun.LabelAuthoringProbe) {
			const auto& evidence = aRun.LabelAuthoringEvidence;
			stream << (aRun.LabelAuthoringPassed ? "LABEL_AUTHORING_OK\n" : "LABEL_AUTHORING_FAILED\n")
				   << "LABEL_AUTHORING_EVIDENCE:" << evidence.ReviewEmptyDirected << evidence.FileShown << evidence.ThreadMarksDrawn << evidence.CommentEditable
				   << evidence.CodeStaysLiteral << evidence.ChipApplied << evidence.ShortcutApplied << evidence.Published
				   << evidence.PublishedMarked << evidence.PatchMarkedNative << evidence.PatchPublishedExact << evidence.ProseUnmarkedExact
				   << evidence.RefusedTextKept << evidence.RefusedMarkedTextOnly << evidence.ReplyMarkedNative << evidence.IssueOffersTracking
				   << evidence.TrackedOnlyByGesture << evidence.RelabelKeptDefect << evidence.ResolveOnlyEvidence << evidence.TourStopLabelled << '\n';
			// [[BPR-1212]]. The keyboard line cursor and Return in the code.
			stream << "LINE_DRAFT_EVIDENCE:" << evidence.LeftLineRefused << evidence.SingleLineOpenedPlain << evidence.KeyboardRangeSelected
				   << evidence.SuggestionPrefilled << evidence.RangePublishedExact << evidence.NoLineExplained << evidence.MouseRangeOpened
				   << evidence.MouseRangePublishedExact << '\n';
			// [[BPR-1212]] v002. A comment on a base line, as `side: LEFT`.
			stream << "BASE_LINE_DRAFT_EVIDENCE:" << evidence.BaseNumberedKnown << evidence.BaseNumberingKept << evidence.BaseLineOpened << evidence.BasePublishedLeft << '\n';
			stream << "LABEL_AUTHORING_DIAGNOSTIC:" << QString::fromStdString(aRun.LabelAuthoringDiagnostic) << '\n';
		}
		if (aRun.PublishedFileSwitchProbe) {
			const auto& evidence = aRun.PublishedFileSwitchEvidence;
			stream << (aRun.PublishedFileSwitchPassed ? "PUBLISHED_FILE_SWITCH_OK\n" : "PUBLISHED_FILE_SWITCH_FAILED\n")
				   << "PUBLISHED_FILE_SWITCH_EVIDENCE:" << evidence.Written << evidence.ShownBefore << evidence.OtherFileShown
				   << evidence.Kept << evidence.ShownAfterReturn << '\n';
			stream << "PUBLISHED_FILE_SWITCH_DIAGNOSTIC:" << QString::fromStdString(aRun.PublishedFileSwitchDiagnostic) << '\n';
		}
		if (aRun.ReplyDraftCourse.has_value()) {
			const auto& evidence = aRun.ReplyDraftEvidence;
			stream << (aRun.ReplyDraftPassed ? "REPLY_DRAFT_OK\n" : "REPLY_DRAFT_FAILED\n")
				   << "REPLY_DRAFT_EVIDENCE:" << evidence.Written << evidence.ServerShown << evidence.Kept << evidence.Presented << evidence.Flagged
				   << evidence.Acted << evidence.NothingSent << '\n';
			stream << "REPLY_DRAFT_DIAGNOSTIC:" << QString::fromStdString(aRun.ReplyDraftDiagnostic) << '\n';
		}
		if (aRun.FeedbackResponseCourse) {
			const auto& evidence = aRun.FeedbackResponseEvidence;
			stream << (aRun.FeedbackResponsePassed ? "FEEDBACK_RESPONSE_OK\n" : "FEEDBACK_RESPONSE_FAILED\n")
				   << "FEEDBACK_RESPONSE_EVIDENCE:" << evidence.Observed << evidence.Drafted << evidence.Changed << evidence.Refused << evidence.Lost << evidence.ReadFirst
				   << evidence.Posted << evidence.Resolved << evidence.Requested << evidence.ReadAll << '\n';
			stream << "FEEDBACK_RESPONSE_DIAGNOSTIC:" << QString::fromStdString(aRun.FeedbackResponseDiagnostic) << '\n';
		}
		if (aRun.RefreshPickCourse.has_value()) {
			const auto& evidence = aRun.RefreshPickEvidence;
			stream << (aRun.RefreshPickPassed ? "REFRESH_PICK_OK\n" : "REFRESH_PICK_FAILED\n")
				   << "REFRESH_PICK_EVIDENCE:" << evidence.Raced << evidence.Kept << evidence.Stayed << '\n'
				   << "REFRESH_PICK_DIAGNOSTIC:" << QString::fromStdString(aRun.RefreshPickDiagnostic) << '\n';
		}
		if (aRun.DraftDeleteCourse.has_value()) {
			const auto& evidence = aRun.DraftDeleteEvidence;
			stream << (aRun.DraftDeletePassed ? "DRAFT_DELETE_OK\n" : "DRAFT_DELETE_FAILED\n")
				   << "DRAFT_DELETE_EVIDENCE:" << evidence.Written << evidence.Asked << evidence.ViewGone << evidence.StoreGone << evidence.Stayed;
			if (aRun.DraftDeleteCourse == std::optional{ bpr::app::detail::draft_delete_course::agent }) {
				stream << evidence.Released << evidence.Fresh;
			}
			stream << '\n'
				   << "DRAFT_DELETE_DIAGNOSTIC:" << QString::fromStdString(aRun.DraftDeleteDiagnostic) << '\n';
		}
		if (aRun.StartReviewCourse.has_value()) {
			const auto& evidence = aRun.StartReviewEvidence;
			stream << (aRun.StartReviewPassed ? "START_REVIEW_OK\n" : "START_REVIEW_FAILED\n");
			switch (*aRun.StartReviewCourse) {
			case bpr::app::detail::start_review_course::pending:
				stream << "START_REVIEW_PENDING_EVIDENCE:" << evidence.Started << evidence.Added << evidence.Drawn << evidence.SingleAlone << evidence.NavigationKept << '\n';
				break;
			case bpr::app::detail::start_review_course::finish:
				stream << "START_REVIEW_FINISH_EVIDENCE:" << evidence.UnreadSaidLoading << evidence.UnreadUpdated << evidence.Restored << evidence.FinishOpened << evidence.CommentWithoutSummary << evidence.SubmittedExact << evidence.MarkedPublished << evidence.RereadAfterPublish << evidence.NoteKept << evidence.ReopenedAsLeft << '\n';
				break;
			case bpr::app::detail::start_review_course::refused:
				stream << "START_REVIEW_REFUSED_EVIDENCE:" << evidence.Started << evidence.FinishOpened << evidence.RefusedKept << evidence.DiscardDeleted << '\n';
				break;
			case bpr::app::detail::start_review_course::again:
				stream << "START_REVIEW_AGAIN_EVIDENCE:" << evidence.Started << evidence.Added << evidence.FinishOpened << evidence.RowRevealed << evidence.RowDeleted << evidence.DiscardDeleted
					   << evidence.SecondDiscard << evidence.AgainStarted << evidence.AgainOffered << evidence.AgainSubmitted << '\n';
				break;
			case bpr::app::detail::start_review_course::uncertain:
				stream << "START_REVIEW_UNCERTAIN_EVIDENCE:" << evidence.Started << evidence.FinishOpened << evidence.UncertainHeld << evidence.ReasonShown << evidence.ReasonReplaced << evidence.Reconciled
					   << evidence.ReasonCleared << '\n';
				break;
			case bpr::app::detail::start_review_course::kept:
				stream << "START_REVIEW_KEPT_EVIDENCE:" << evidence.Started << evidence.FinishOpened << evidence.UncertainHeld << evidence.ReasonShown << '\n';
				break;
			case bpr::app::detail::start_review_course::restored:
				stream << "START_REVIEW_RESTORED_EVIDENCE:" << evidence.ReasonRestored << evidence.ReasonReplaced << '\n';
				break;
			case bpr::app::detail::start_review_course::showcase:
			case bpr::app::detail::start_review_course::drafts_showcase:
				break;
			}
			stream << "START_REVIEW_DIAGNOSTIC:" << QString::fromStdString(aRun.StartReviewDiagnostic) << '\n';
		}
		if (aRun.ReviewProgressPushProbe.has_value()) {
			stream << (aRun.ReviewProgressPushPassed ? "REVIEW_PROGRESS_PUSH_OK\n" : "REVIEW_PROGRESS_PUSH_FAILED\n")
				   << "REVIEW_PROGRESS_PUSH_MARKS:" << QString::fromStdString(aRun.ReviewProgressPushMarks) << '\n'
				   << "REVIEW_PROGRESS_PUSH_DIAGNOSTIC:" << QString::fromStdString(aRun.ReviewProgressPushDiagnostic) << '\n';
		}
		if (aRun.ReviewRoundTripCompositionProbe) {
			const auto& evidence = aRun.ReviewRoundTripCompositionEvidence;
			stream << (aRun.ReviewRoundTripCompositionPassed
						   ? "REVIEW_ROUND_TRIP_COMPOSITION_OK\n"
						   : "REVIEW_ROUND_TRIP_COMPOSITION_FAILED\n")
				   << "REVIEW_ROUND_TRIP_COMPOSITION_EVIDENCE:"
				   << evidence.ExactDesignatedTarget << evidence.EditorComposed
				   << evidence.SemanticEdit << evidence.StaleHeadRefused
				   << evidence.LostResultRefreshed << evidence.SelectionDeferred
				   << evidence.LatestSelectionWins << evidence.PendingCleared
				   << evidence.DeferredDraftExact
				   << evidence.StaleTerminalWithheld << evidence.RetryIdempotent
				   << evidence.CapabilityFallback << evidence.ServerAuthority
				   << evidence.TypedQtProjection << '\n';
			if (dormantSelection.has_value()) {
				stream << "DORMANT_LIVE_PROVIDER_SELECTION:"
					   << dormantSelection->ExactTupleAccepted << ':'
					   << static_cast<unsigned long long>(
							  dormantSelection->MismatchedTuplesRejected)
					   << '/'
					   << static_cast<unsigned long long>(
							  dormantSelection->ExpectedMismatchRejections)
					   << ':' << dormantSelection->FixtureProviderSelected
					   << ':' << dormantSelection->LiveProviderAbsent
					   << '\n';
			}
		}
		if (aRun.DefectCompositionProbe.has_value()) {
			const auto  name     = *aRun.DefectCompositionProbe
					== bpr::app::detail::defect_composition_probe::seed
				? QStringLiteral("SEED")
				: QStringLiteral("REOPEN");
			const auto& evidence = aRun.DefectCompositionEvidence;
			stream << "DEFECT_COMPOSITION_" << name
				   << (aRun.DefectCompositionPassed ? "_OK\n" : "_FAILED\n")
				   << "DEFECT_COMPOSITION_EVIDENCE:" << evidence.ExactThreads
				   << evidence.LocalClassification << evidence.CorrelatedEvidence
				   << evidence.ExplicitVerification << evidence.DurableHistory
				   << evidence.MultiDefectNavigation << evidence.SharedActionSeparate
				   << evidence.RestartRestored << evidence.ZeroReopenWrites
				   << evidence.VisibleProjection
				   << evidence.PersistFailureFailsClosed << '\n';
		}
#endif
		auto reportRender = aRun.RenderPath.has_value();
#if defined(BPR_BUILD_TESTING)
		reportRender = reportRender
			&& (!aRun.Appearance.Enabled || aRun.Appearance.StageEntered);
#endif
		if (reportRender) {
			stream << (renderSaved ? "RENDER_OK\n" : "RENDER_FAILED\n");
		}
#if defined(BPR_BUILD_TESTING)
		// `automated_run::Fixture` and the ledger fields only exist in a
		// tests-enabled build, so this block cannot be compiled without the
		// guard. It was outside one, and the tests-disabled Release
		// composition has not compiled since; `application_composition_contract`
		// reported Passed throughout because its `PASS_REGULAR_EXPRESSION "OK"`
		// matched the `REVIEW_LEDGER_OK` literal a few lines below.
		if (fixtureCourseRan && !aRun.WorkbenchCompositionProbe
			&& !aRun.UIforEtwSelectedDiffProbe
			&& !aRun.Appearance.Enabled
			&& !aRun.ReviewRoundTripCompositionProbe && !aRun.ThreadedReplyProbe
			&& !aRun.LabelAuthoringProbe && !aRun.PublishedFileSwitchProbe
			&& !aRun.StartReviewCourse.has_value()
			&& !aRun.ReplyDraftCourse.has_value()
			&& !aRun.FeedbackResponseCourse
			&& !aRun.RefreshPickCourse.has_value()
			&& !aRun.DraftDeleteCourse.has_value()
			&& !aRun.ReviewProgressPushProbe.has_value()
			&& !aRun.DefectCompositionProbe.has_value()) {
			// After the render marker rather than inside its block: the
			// public-path expectation matches its markers contiguously, so a
			// line in the middle breaks a contract that has nothing to do with
			// the ledger — and the render block is skipped entirely by the
			// epoch phases, which is where the restart evidence comes from.
			//
			// Reported from the run that composed the ledger, so the evidence
			// is about the database the application actually opened. The
			// present-on-entry flag is what lets a later process against the
			// same application data root tell persistence from a fresh write.
			stream << "REVIEW_LEDGER_PRESENT_ON_ENTRY:"
				   << (aRun.LedgerPresentOnEntry ? 1 : 0) << '\n'
				   << (aRun.LedgerRoundTripped ? "REVIEW_LEDGER_OK\n"
											   : "REVIEW_LEDGER_FAILED\n");
		}
#endif
		// The runtime half of the composed-host evidence. `nm` proves the
		// workbench host is linked; only the running application can say its
		// constructor ran. Disabling the construction leaves every symbol in
		// place, so a symbol check alone would still report success.
		stream << (aApplication.status().WorkbenchHostComposed
					   ? "WORKBENCH_HOST_COMPOSED_OK\n"
					   : "WORKBENCH_HOST_COMPOSED_FAILED\n")
			   << (aApplication.status().AppearanceHostComposed
					   ? "APPEARANCE_HOST_COMPOSED_OK\n"
					   : "APPEARANCE_HOST_COMPOSED_FAILED\n")
			   << (aApplication.status().SyntaxClassifierComposed
					   ? "SYNTAX_CLASSIFIER_COMPOSED_OK\n"
					   : "SYNTAX_CLASSIFIER_COMPOSED_FAILED\n");
		// Classifications the panes took, and the complete-blob passes the
		// host had to run to produce them. Reported together because they
		// answer different questions: the first says a surface received an
		// answer, the second says how much lexical work that cost.
		stream << "SYNTAX_CLASSIFICATION:"
			   << aApplication.status().AdoptedClassifications << ':'
			   << aApplication.status().ClassificationSubmissions << '\n';
		// Where the deliveries that did not reach a pane went, and whether the
		// comparison on screen right now carries spans per side (BPR-0368).
		// The counters above are history; the reviewer looks at the present,
		// which is how a monochrome pane hid behind an all-green marker set.
		stream << "SYNTAX_DELIVERY:"
			   << aApplication.status().ClassificationCacheHits << ':'
			   << aApplication.status().CoalescedClassifications << ':'
			   << aApplication.status().DroppedClassifications << ':'
			   << aApplication.status().ClassificationFailures << ':'
			   << aApplication.status().ClassificationTerminals << '\n';
		// "Right now" is the moment the course ended, not after teardown: the
		// closing window releases its read host and with it the comparison,
		// so the status captured at the shutdown transition is the one that
		// still describes the screen (BPR-0723).
		const auto& displayed = aRun.CourseEndStatus ? *aRun.CourseEndStatus : status;
		stream << "SYNTAX_DISPLAYED:"
			   << displayed.DisplayedLeftClassified << ':'
			   << displayed.DisplayedRightClassified << '\n';
		// How many spans those panes carry, and how many adoptions were taken on
		// the display turn rather than on delivery. Presence is too weak to be
		// the check: `definition_for_path` falls back to plain text rather than
		// failing, and a plain-text classification still publishes a non-null
		// list, so a pane can hold a span list and be entirely uncoloured. A
		// count separates "classified" from "a list arrived" (BPR-0390).
		stream << "SYNTAX_DISPLAYED_SPANS:"
			   << displayed.DisplayedLeftSpans << ':'
			   << displayed.DisplayedRightSpans << ':'
			   << displayed.DisplayAdoptedClassifications << ':'
			   << (displayed.DisplayedComparison ? 1 : 0) << '\n';
		// The settings in effect. A composition starts from `system` and a tab
		// width of four, so a run that made no gesture and reports anything
		// else read it from the durable record - which is the restart claim.
		stream << "APPEARANCE_SETTINGS:"
			   << QString::fromStdString(aApplication.status().AppearanceMode)
			   << ':' << aApplication.status().AppearanceTabWidth << '\n';
		const auto dif = aApplication.status().DifResolution;
		stream << "DIF_PREFERENCES:"
			   << (dif.Preferences.Visibility == bpr::core::dif_visibility::shown
					   ? "shown"
					   : "hidden")
			   << ':'
			   << (dif.Preferences.Motion == bpr::core::motion_mode::system
					   ? "system"
					   : dif.Preferences.Motion == bpr::core::motion_mode::full
					   ? "full"
					   : "reduced")
			   << ':'
			   << (dif.EffectiveMotion == bpr::core::motion_mode::full
					   ? "full"
					   : "reduced")
			   << '\n';
		// Must stay zero. The host and the presentation profile validate with
		// the same core function, so a non-zero count means they disagree about
		// legality - reported rather than hidden, because a divergence nobody
		// prints is a divergence nobody finds.
		// Composed delivery path, and what the desktop allows. A refused or
		// absent notification surface is a normal outcome and is reported as
		// one; only a missing delivery path is a failure.
		stream << (aApplication.status().NotificationDeliveryComposed
					   ? "NOTIFICATION_DELIVERY_COMPOSED_OK\n"
					   : "NOTIFICATION_DELIVERY_COMPOSED_FAILED\n");
		stream << "NOTIFICATION_PERMISSION:"
			   << notification_permission_name(
					  aApplication.status().NotificationPermission)
			   << '\n';
		// The precondition the permission above cannot express. A `none` here
		// makes every other notification marker moot: nothing the desktop could
		// have shown was ever addressed to a registered application.
		stream << "NOTIFICATION_BUNDLE_IDENTITY:"
			   << notification_bundle_identity() << '\n';
		stream << "APPEARANCE_DIVERGENCE:"
			   << aApplication.status().AppearanceDivergences << '\n';
		// What was observed and what it resolved to, beside what was applied.
		// Without this a System-mode window painted light on a dark desktop is
		// indistinguishable from a correctly resolved light one, which is how
		// BPR-0216 survived an entirely green marker set.
		stream << "APPEARANCE_OBSERVED:"
			   << os_color_scheme_name(aApplication.status().ObservedScheme)
			   << ':'
			   << appearance_variant_name(aApplication.status().ResolvedVariant)
			   << ':' << aApplication.status().CustomisedRoles << '\n';
#if defined(BPR_BUILD_TESTING)
		if (aRun.AppearanceGestureProbe) {
			stream << (aRun.AppearanceGesturePassed
						   ? "APPEARANCE_GESTURE_OK\n"
						   : "APPEARANCE_GESTURE_FAILED\n")
				   << (aRun.AppearanceRefusalPassed
						   ? "APPEARANCE_REFUSAL_OK\n"
						   : "APPEARANCE_REFUSAL_FAILED\n");
		}
#endif
		// Reports the colours actually on the window, so a reader can check
		// that presentation came from the appearance palette rather than from
		// the platform style.
		stream << "APPEARANCE_APPLIED:"
			   << QString::fromStdString(
					  aApplication.status().AppliedSelectionColor)
			   << ':'
			   << QString::fromStdString(aApplication.status().AppliedBaseColor)
			   << (aApplication.status().AppliedFromProfile ? ":from-profile"
															: ":from-platform")
			   << '\n';
		stream << (aApplication.status().AppearancePersistenceAvailable
					   ? "APPEARANCE_PERSISTENCE_AVAILABLE\n"
					   : "APPEARANCE_PERSISTENCE_UNAVAILABLE\n");
		stream << "APPEARANCE_DURABLE_WRITES:"
			   << static_cast<unsigned long long>(
					  aApplication.status().AppearanceDurableWrites)
			   << '\n';
#if defined(BPR_BUILD_TESTING)
		if (aRun.Appearance.Enabled) {
			const auto& selected = aRun.Appearance.SelectedDiffEvidence;
			stream << native_selected_diff_result_marker(
				aRun.Appearance.SelectedDiffResult)
				   << "NATIVE_APPEARANCE_SELECTED_DIFF_REASON:"
				   << native_selected_diff_reason_name(selected.Reason) << '\n'
				   << "NATIVE_APPEARANCE_SELECTED_DIFF_BINDING:"
				   << selected.ExactAuthority << selected.ExactRevisions
				   << selected.ExactFile << selected.ExactBlobs
				   << selected.ExactOptions << selected.PresentationReady << '\n'
				   << (selected.SelectionGesture && selected.SelectionIntent
						   ? "NATIVE_APPEARANCE_SELECTION_WIRE_OK\n"
						   : "NATIVE_APPEARANCE_SELECTION_WIRE_FAILED\n")
				   << (selected.FixtureDiffHelperUnused
						   ? "NATIVE_APPEARANCE_FIXTURE_DIFF_HELPER_UNUSED_OK\n"
						   : "NATIVE_APPEARANCE_FIXTURE_DIFF_HELPER_UNUSED_FAILED\n");
			if (aRun.Appearance.PreconditionRefusal
				!= native_appearance_precondition_refusal::none) {
				stream << "NATIVE_APPEARANCE_PRECONDITION_REFUSED:"
					   << native_appearance_precondition_name(
							  aRun.Appearance.PreconditionRefusal)
					   << ':' << native_selected_diff_reason_name(selected.Reason)
					   << '\n';
			}
			if (aRun.Appearance.InitialCaptureDisposition
				!= native_appearance_capture_disposition::
					not_attempted_state_precondition) {
				stream << "NATIVE_APPEARANCE_INITIAL_CAPTURE:"
					   << native_appearance_capture_disposition_name(
							  aRun.Appearance.InitialCaptureDisposition)
					   << '\n';
			}
			if (aRun.Appearance.StageEntered) {
				stream << (aRun.Appearance.ProfileFollowsPassed
							   ? "APPEARANCE_SYSTEM_FOLLOWS_OK\n"
							   : "APPEARANCE_SYSTEM_FOLLOWS_FAILED\n")
					   << (aRun.Appearance.ExplicitIgnoresPassed
							   ? "APPEARANCE_EXPLICIT_IGNORES_OK\n"
							   : "APPEARANCE_EXPLICIT_IGNORES_FAILED\n")
					   << "APPEARANCE_VARIANTS:"
					   << aRun.Appearance.VariantBeforeChange << ':'
					   << aRun.Appearance.VariantAfterChange << ':'
					   << aRun.Appearance.VariantUnderExplicit << ':'
					   << aRun.Appearance.VariantBackOnSystem << '\n';
				stream << "NATIVE_APPEARANCE_TRANSITION:"
					   << color_scheme_name(
							  aRun.Appearance.InitialColorScheme)
					   << "->"
					   << color_scheme_name(
							  aRun.Appearance.ObservedColorScheme)
					   << '\n'
					   << "NATIVE_APPEARANCE_GLOBAL_TRANSITION:"
					   << color_scheme_name(
							  aRun.Appearance.InitialGlobalColorScheme)
					   << "->"
					   << color_scheme_name(
							  aRun.Appearance.ObservedGlobalColorScheme)
					   << '\n'
					   << "NATIVE_APPEARANCE_PLATFORM:"
					   << aRun.Appearance.InitialPlatformName << '\n'
					   << "NATIVE_APPEARANCE_STYLE:"
					   << aRun.Appearance.InitialStyleClass << '\n'
					   << "NATIVE_APPEARANCE_OWNER_WINDOW_ACTIVE:"
					   << observed_boolean_name(
							  aRun.Appearance.OwnerReturnEvaluated,
							  aRun.Appearance.OwnerWindowActive)
					   << '\n'
					   << "NATIVE_APPEARANCE_OWNER_APPLICATION_ACTIVE_WINDOW:"
					   << observed_boolean_name(
							  aRun.Appearance.OwnerReturnEvaluated,
							  aRun.Appearance.OwnerApplicationActiveWindow)
					   << '\n'
					   << "NATIVE_APPEARANCE_OWNER_EXACT_FOCUS:"
					   << observed_boolean_name(
							  aRun.Appearance.OwnerReturnEvaluated,
							  aRun.Appearance.OwnerExactFocus)
					   << '\n'
					   << "NATIVE_APPEARANCE_CHANGED_CAPTURE:"
					   << native_appearance_capture_disposition_name(
							  aRun.Appearance.ChangedCaptureDisposition)
					   << '\n'
					   << "NATIVE_APPEARANCE_PERSISTENCE:"
					   << native_appearance_persistence_disposition_name(
							  nativeAppearancePersistence)
					   << '\n'
					   << (aRun.Appearance.SignalObserved
							   ? "NATIVE_APPEARANCE_SIGNAL_OK\n"
							   : "NATIVE_APPEARANCE_SIGNAL_FAILED\n")
					   << (aRun.Appearance.StatePassed
							   ? "NATIVE_APPEARANCE_STATE_OK\n"
							   : "NATIVE_APPEARANCE_STATE_FAILED\n")
					   << (aRun.Appearance.PixelsDiffer
							   ? "NATIVE_APPEARANCE_PIXELS_DIFFER_OK\n"
							   : "NATIVE_APPEARANCE_PIXELS_DIFFER_FAILED\n")
					   << "NATIVE_APPEARANCE_DIFF_PALETTE_BEFORE:"
					   << native_palette_fingerprint(
							  aRun.Appearance.InitialDiffPalette)
					   << '\n'
					   << "NATIVE_APPEARANCE_DIFF_PALETTE_AFTER:"
					   << native_palette_fingerprint(
							  aRun.Appearance.ObservedDiffPalette)
					   << '\n'
					   << "NATIVE_APPEARANCE_DIFF_FONT_BEFORE:"
					   << aRun.Appearance.InitialDiffFont.toString() << '\n'
					   << "NATIVE_APPEARANCE_DIFF_FONT_AFTER:"
					   << aRun.Appearance.ObservedDiffFont.toString() << '\n'
					   << "NATIVE_APPEARANCE_DIFF_GEOMETRY_REBUILD_DELTA:"
					   << aRun.Appearance.DiffGeometryRebuildDelta << '\n';
				stream << "NATIVE_APPEARANCE_DIFF_GEOMETRY_REBUILD_CAUSES:"
					   << static_cast<unsigned long long>(
							  aRun.Appearance.DiffGeometryRebuildCauseCount);
				for (
					auto index = std::size_t{ 0U };
					index < aRun.Appearance.DiffGeometryRebuildCauseCount;
					++index) {
					const auto& cause
						= aRun.Appearance.DiffGeometryRebuildCauses[index];
					stream << ':'
						   << static_cast<std::uint32_t>(cause.Changes) << '/'
						   << static_cast<std::uint32_t>(cause.Triggers);
				}
				stream << '\n'
					   << (aRun.Appearance.DiffGeometryAttributionComplete
							   ? "NATIVE_APPEARANCE_DIFF_GEOMETRY_ATTRIBUTION_OK\n"
							   : "NATIVE_APPEARANCE_DIFF_GEOMETRY_ATTRIBUTION_FAILED\n")
					   << (aRun.Appearance.InitialDiffPalette
									   != aRun.Appearance.ObservedDiffPalette
								   && aRun.Appearance.StatePassed
							   ? "NATIVE_APPEARANCE_DIFF_PALETTE_INHERITED_OK\n"
							   : "NATIVE_APPEARANCE_DIFF_PALETTE_INHERITED_FAILED\n")
					   << (aRun.Appearance.InitialDiffFont
									   == aRun.Appearance.ObservedDiffFont
								   && aRun.Appearance.StatePassed
							   ? "NATIVE_APPEARANCE_DIFF_FONT_INHERITED_OK\n"
							   : "NATIVE_APPEARANCE_DIFF_FONT_INHERITED_FAILED\n")
					   << (aRun.Appearance.DiffGeometryRebuildDelta == 0U
								   && aRun.Appearance.StatePassed
							   ? "NATIVE_APPEARANCE_DIFF_GEOMETRY_REBUILD_OK\n"
							   : "NATIVE_APPEARANCE_DIFF_GEOMETRY_REBUILD_FAILED\n")
					   << (aRun.Appearance.StatePassed
							   ? "NATIVE_APPEARANCE_DIFF_SELECTION_OK\n"
							   : "NATIVE_APPEARANCE_DIFF_SELECTION_FAILED\n")
					   << (renderSaved
							   ? "NATIVE_APPEARANCE_CHANGED_RENDER_OK\n"
							   : "NATIVE_APPEARANCE_CHANGED_RENDER_FAILED\n");
			}
		}
#endif
		aApplication.request_quit(passed ? EXIT_SUCCESS : EXIT_FAILURE);
	}

	void transition_to_shutdown(
		bpr::app::github_application& aApplication,
		automated_run&                aRun)
	{
		// What the course left on screen, read before shutdown. Since
		// BPR-0697 and BPR-0705 a closing window releases its read host,
		// which invalidates the comparison it held, so a status read after
		// teardown reports an empty surface for every course (BPR-0723).
		aRun.CourseEndStatus = aApplication.status();
		aApplication.begin_shutdown();
		aRun.Stage = automated_run::stage::shutdown;
	}

	void fail_automated_run(
		bpr::app::github_application& aApplication,
		automated_run&                aRun)
	{
		// The stage is recorded here as well as on timeout. Without it a failed
		// check reported `shutdown`, because the printed stage falls back to
		// the current one and shutdown is always where the run ends up. Every
		// failure then looked identical and named the one stage that could not
		// have caused it.
		aRun.PresentationPassed = false;
		aRun.FailedStage        = static_cast<int>(aRun.Stage);
		transition_to_shutdown(aApplication, aRun);
	}

#if defined(BPR_BUILD_TESTING)
	void advance_workbench_composition_probe(
		bpr::app::github_application& aApplication,
		automated_run&                aRun)
	{
		const auto outcome = bpr::app::detail::github_application_fixture_access::
			exercise_workbench_composition(aApplication);
		aRun.WorkbenchCompositionEvidence = bpr::app::detail::
			github_application_fixture_access::workbench_composition_evidence(
				aApplication);
		if (outcome
			== bpr::app::detail::workbench_composition_probe_result::pending) {
			return;
		}
		aRun.WorkbenchCompositionPassed = outcome
			== bpr::app::detail::workbench_composition_probe_result::passed;
		aRun.PresentationPassed = aRun.WorkbenchCompositionPassed;
		if (aRun.WorkbenchCompositionPassed) {
			transition_to_shutdown(aApplication, aRun);
		} else {
			fail_automated_run(aApplication, aRun);
		}
	}

	// [[BPR-1083]]. `--attended-open-file`: before a person looks, the
	// fixture's account signs in, the pull request opens from the Home bar and
	// the named file is selected in Review, the way a reviewer would get there.
	// It then leaves the window to the person and prints one line saying
	// whether it got there. [[BPR-1287]]. With no path
	// (`--attended-open-pull-request`) it stops once the pull request is open.
	void schedule_attended_preflight_look(bpr::app::github_application& aApplication, std::string aLook);
	void schedule_attended_workshop_look(bpr::app::github_application& aApplication);
	void schedule_attended_unknown_review_look(bpr::app::github_application& aApplication);
	void schedule_attended_finish_review_look(bpr::app::github_application& aApplication);
	void schedule_attended_local_comments_look(bpr::app::github_application& aApplication);
	void schedule_attended_local_draft_look(bpr::app::github_application& aApplication);
	/// RFC-BPR-0108. The worktree `--attended-local-draft` opens.
	std::string AttendedLocalDraftPath;
	/// RFC-BPR-0110. The look prepares a description and a tour through the
	/// page, and asks a scripted agent once.
	bool AttendedLocalDraftTour = false;
	/// The owner's redesign, 2026-11-12: author state, with GitHub checked
	/// once as the author would, and optionally the draft associated with a
	/// pull request so the window is a pull request opened by its author.
	bool AttendedLocalDraftAuthor = false;
	/// RFC-BPR-0120. The look plans and runs checks with the Fixture agent.
	bool AttendedLocalDraftCheck = false;
	/// [[BPR-2672]]. The file the author look opens in the Edit view, unchanged.
	std::string AttendedLocalDraftEdit;
	void        prepare_attended_local_draft_check(bpr::app::github_application& aApplication, QTimer* aTimer);
	/// RFC-BPR-0112. A workflow file the look imports and selects on the draft.
	std::string   AttendedLocalDraftWorkflow;
	std::uint64_t AttendedLocalDraftPullRequest = 0U;
	void          prepare_attended_local_draft_tour(bpr::app::github_application& aApplication, QTimer* aTimer);
	void          schedule_attended_prompt_editor_look(bpr::app::github_application& aApplication);
	void          schedule_attended_share_look(bpr::app::github_application& aApplication);
	void          schedule_attended_profiles_look(bpr::app::github_application& aApplication);
	void          schedule_attended_launch_options_look(bpr::app::github_application& aApplication);
	void          schedule_attended_launch_fix_look(bpr::app::github_application& aApplication);
	void          schedule_attended_tour_look(bpr::app::github_application& aApplication, bool aBriefOnly = false, std::function<void()> aThen = { });
	void          schedule_attended_tour_moved_look(bpr::app::github_application& aApplication, std::shared_ptr<bpr::app::detail::review_submission_fixture_state> aServer, bool aLeftover);
	void          schedule_attended_drawer_context_look(bpr::app::github_application& aApplication);
	void          schedule_attended_tour_follower_look(bpr::app::github_application& aApplication);
	void          schedule_attended_conversation_look(bpr::app::github_application& aApplication);
	#if defined(BPR_AGENT_INTEGRATIONS)
	std::string AttendedSessionTitlesAgent;
	void        schedule_attended_session_titles(bpr::app::github_application& aApplication);
	void        schedule_attended_agent_look(bpr::app::github_application& aApplication);
	void        schedule_attended_fixture_agent_check(bpr::app::github_application& aApplication, std::string aPath, bool aAtNextPush);
	void        schedule_attended_agent_helpers_look(bpr::app::github_application& aApplication);
	void        schedule_attended_repository_look(bpr::app::github_application& aApplication);
	#endif

	/// [[BPR-2361]]. The launcher's ready line waits for the actual cold Status
	/// action, after the accepted provider assessment has reached the drawer.
	[[nodiscard]] auto attended_update_conflict_ready(bpr::qt::workbench_window& aWindow) -> bool
	{
		auto* const page = aWindow.overview_page();
		if (!aWindow.showing_overview() || page == nullptr || !page->projection() || !page->projection()->SuggestUpdateFromTarget) {
			return false;
		}
		auto* const action = page->findChild<QPushButton*>(QStringLiteral("overviewSuggestUpdateFromTarget"));
		if (action == nullptr) {
			return false;
		}
		auto* const conflict  = page->conflicts_row();
		const auto  statusTab = bpr::qt::overview_drawer_tab::status;
		if (page->status_drawer()->current_tab() != statusTab || !action->isVisible()) {
			aWindow.open_overview_tab(statusTab);
			return false;
		}
		return conflict && conflict->isVisible() && action->isEnabled() && action->visibleRegion().contains(action->rect())
			&& action->palette().color(QPalette::Active, QPalette::ButtonText) == bpr::qt::agent_accent(page->palette());
	}

	/// \brief [[BPR-2666]]. Whether Qt still owes `aControl`, or a widget
	/// between it and `aWindow`, the show it queued when the widget was laid
	/// out under a parent already on screen.
	///
	/// \details A row the window rebuilds while its tab is showing is hidden
	/// until the next pass of the event loop delivers that show, before
	/// anything is painted. A widget hidden on purpose carries
	/// `WA_WState_ExplicitShowHide` and is not owed one.
	auto show_pending(const QWidget& aControl, const QWidget& aWindow) -> bool
	{
		for (const auto* widget = &aControl; widget != nullptr && widget != &aWindow; widget = widget->parentWidget()) {
			if (widget->isHidden() && !widget->testAttribute(Qt::WA_WState_ExplicitShowHide)) {
				return true;
			}
		}
		return false;
	}

	/// [[BPR-2460]]. With `--author-worktree-clone`, the clone a course made
	/// for the fixture's pull request: the look's stage then sets a worktree
	/// up from it through the window's own row and dialog.
	std::string AttendedAuthorWorktreeClone;
	/// [[BPR-2510]]. With `--author-clone-folder`, a folder a course made
	/// whose clone already has a worktree on the pull request: the look adds
	/// it to Settings' clone folders, as the author would, and uses the
	/// worktree the row then finds.
	std::string AttendedAuthorCloneFolder;
	/// RFC-BPR-0122 ([[BPR-2105]]). With `--address-feedback-worktree`, a
	/// folder a course made where the pull request's branch is (or is not)
	/// checked out: the look presses Address feedback in the pull request's
	/// header and names that folder when the window asks for it.
	std::string AttendedAddressFeedbackWorktree;
	/// [[BPR-2632]]. How many times the look's folder chooser was asked, from
	/// the press of Address feedback on: the press itself must ask none.
	int AttendedAddressFeedbackChooserAsked = 0;

	/// \brief [[BPR-2460]]. One tick of the author-worktree look: the
	/// viewer's own pull request, read from the fixture's host, with no
	/// worktree on this computer.
	///
	/// \details Ready (`ATTENDED_AUTHOR_WORKTREE_SHOWN`, then the launcher's
	/// `ATTENDED_PULL_REQUEST_OPENED`) once Author's Workflow tab has the
	/// worktree row with its offer; a tab that still says the pull request is
	/// not on GitHub, or offers to create it, fails the look. A
	/// course that names a clone goes on through the window's own gestures:
	/// Set Up a Worktree…, the clone in the dialog, Set Up Worktree, and the
	/// window showing the worktree's draft (`ATTENDED_AUTHOR_WORKTREE_SET_UP`).
	/// \returns Whether the look has ended.
	template <typename TFinish>
	auto step_attended_author_worktree(bpr::qt::workbench_window& aWindow, int& aStage, const TFinish& aFinish) -> bool
	{
		const auto  text     = [](const std::string& aText) { return QString::fromStdString(aText); };
		const auto& worktree = aWindow.author_worktree();
		auto* const workflow = aWindow.local_draft()->workflow();
		switch (aStage) {
		case 0: {
			if (aWindow.showing_home() || !aWindow.author_case().has_value() || !worktree.PullRequest || !worktree.Offer.ChooseExisting) {
				return false;
			}
			if (aWindow.current_modality() != bpr::qt::review_modality::author) {
				aWindow.choose_modality(bpr::qt::review_modality::author);
				return false;
			}
			if (workflow->findChild<QPushButton*>(QStringLiteral("authorChooseWorktree")) == nullptr) {
				return false;
			}
			const auto  words       = workflow->text();
			const auto& pullRequest = *worktree.PullRequest;
			if (words.contains(QStringLiteral("Not on GitHub")) || words.contains(QStringLiteral("Create draft pull request")) || workflow->control(QStringLiteral("localDraftPublicationCheck")) != nullptr
				|| !words.contains(QStringLiteral("pull request is on GitHub"))) {
				aFinish(QStringLiteral("ATTENDED_AUTHOR_WORKTREE_FAILED:not-on-github"));
				return true;
			}
			const auto shown = QStringLiteral("ATTENDED_AUTHOR_WORKTREE_SHOWN:%1/%2/%3#%4:branch=%5:set-up=%6:headline=%7")
								   .arg(text(pullRequest.Repository.Host), text(pullRequest.Repository.Owner), text(pullRequest.Repository.Name))
								   .arg(pullRequest.Number)
								   .arg(text(pullRequest.HeadRef))
								   .arg(worktree.Offer.SetUp ? 1 : 0)
								   .arg(workflow->headline()->text());
			QTextStream{ stdout } << shown << '\n';
			if (!AttendedAuthorCloneFolder.empty()) {
				// [[BPR-2510]]. Settings' clone folders, as the author lists one.
				auto* const panel = aWindow.clone_folders();
				if (panel == nullptr) {
					return false;
				}
				panel->folders()->add_row();
				if (auto* const item = panel->folders()->list()->currentItem(); item != nullptr) {
					item->setText(QString::fromStdString(AttendedAuthorCloneFolder));
				}
				aStage = 10;
				return false;
			}
			if (!AttendedAddressFeedbackWorktree.empty()) {
				aStage = 20;
				return false;
			}
			if (AttendedAuthorWorktreeClone.empty()) {
				// The launcher's own ready line for a look that opens a pull request.
				aFinish(QStringLiteral("ATTENDED_PULL_REQUEST_OPENED:author-worktree"));
				return true;
			}
			auto* const setUp = workflow->findChild<QPushButton*>(QStringLiteral("authorSetUpWorktree"));
			if (setUp == nullptr) {
				aFinish(QStringLiteral("ATTENDED_AUTHOR_WORKTREE_FAILED:set-up-not-offered"));
				return true;
			}
			aWindow.set_author_folder_chooser([](const QString&, const QString&) { return QString::fromStdString(AttendedAuthorWorktreeClone); });
			setUp->click();
			aStage = 1;
			return false;
		}
		case 1: {
			auto* const dialog = aWindow.author_worktree_setup();
			if (dialog == nullptr) {
				return false;
			}
			if (auto* const choose = dialog->findChild<QPushButton*>(QStringLiteral("authorWorktreeCloneChoose")); choose != nullptr) {
				choose->click();
				aStage = 2;
			}
			return false;
		}
		case 2: {
			auto* const dialog = aWindow.author_worktree_setup();
			if (dialog == nullptr) {
				aFinish(QStringLiteral("ATTENDED_AUTHOR_WORKTREE_FAILED:dialog-closed"));
				return true;
			}
			if (dialog->set_up_button()->isEnabled()) {
				QTextStream{ stdout } << "ATTENDED_AUTHOR_WORKTREE_PLAN:" << dialog->commands()->toPlainText().replace(QLatin1Char{ '\n' }, QLatin1Char{ ' ' }) << '\n';
				dialog->set_up_button()->click();
				aStage = 3;
			} else if (worktree.Planning && !worktree.Planning->Plan) {
				aFinish(QStringLiteral("ATTENDED_AUTHOR_WORKTREE_FAILED:no-plan:%1").arg(dialog->clone_state()->text()));
				return true;
			}
			return false;
		}
		case 10: {
			// [[BPR-2510]]. The row finds the worktree and offers it, not a set-up.
			const auto* const discovery = worktree.Discovery ? &*worktree.Discovery : nullptr;
			if (discovery == nullptr || discovery->State != bpr::application::worktree_discovery_state::done) {
				return false;
			}
			auto* const use = workflow->findChild<QPushButton*>(QStringLiteral("authorUseFoundWorktree"));
			if (discovery->Selection.State == bpr::core::worktree_selection_state::none || use == nullptr) {
				if (discovery->Clone.empty()) {
					return false;
				}
				aFinish(QStringLiteral("ATTENDED_AUTHOR_WORKTREE_FAILED:not-found:clone=%1").arg(text(discovery->Clone)));
				return true;
			}
			QTextStream{ stdout } << "ATTENDED_AUTHOR_WORKTREE_FOUND:clone=" << text(discovery->Clone) << ":linked=" << (discovery->Linked ? 1 : 0)
								  << ":selection=" << QString::fromUtf8(bpr::core::stable_name(discovery->Selection.State).data())
								  << ":basis=" << QString::fromUtf8(bpr::core::stable_name(discovery->Selection.Candidates.front().Basis).data())
								  << ":worktree=" << text(discovery->Selection.Candidates.front().Path) << ":set-up=" << (worktree.Offer.SetUp ? 1 : 0)
								  << ":set-up-button=" << (workflow->findChild<QPushButton*>(QStringLiteral("authorSetUpWorktree")) != nullptr ? 1 : 0)
								  << ":button=" << use->text() << '\n';
			// Owner, 2026-12-08. The only one found is used on this press;
			// several open the dialog to choose.
			const auto atOnce = worktree.Offer.UseFoundAtOnce;
			use->click();
			aStage = atOnce ? 3 : 11;
			return false;
		}
		case 11: {
			auto* const dialog = aWindow.author_worktree_setup();
			if (dialog == nullptr || !dialog->use_button()->isVisible() || !dialog->use_button()->isEnabled()) {
				return false;
			}
			QTextStream{ stdout } << "ATTENDED_AUTHOR_WORKTREE_DIALOG:clone=" << dialog->clone_field()->text() << ":found=" << dialog->found_label()->text()
								  << ":set-up-shown=" << (dialog->set_up_button()->isVisible() ? 1 : 0) << '\n';
			dialog->use_button()->click();
			aStage = 3;
			return false;
		}
		case 20: {
			// RFC-BPR-0122 ([[BPR-2105]]). Address feedback in the header: the
			// Overview's title line and the Pull Request menu offer it.
			auto* const page    = aWindow.overview_page();
			auto* const address = page == nullptr ? nullptr : page->address_feedback_button();
			auto* const action  = aWindow.address_feedback_action();
			if (address == nullptr || action == nullptr || !address->isVisibleTo(page) || !action->isVisible()) {
				return false;
			}
			QTextStream{ stdout } << "ATTENDED_ADDRESS_FEEDBACK_OFFERED:header=1:menu=1:mode=" << (aWindow.current_modality() == bpr::qt::review_modality::author ? "author" : "other")
								  << '\n';
			// [[BPR-2632]]. The press opens Author on Workflow and no chooser;
			// Choose Existing… there asks for the folder.
			AttendedAddressFeedbackChooserAsked = 0;
			aWindow.set_author_folder_chooser([](const QString&, const QString&) {
				++AttendedAddressFeedbackChooserAsked;
				return QString::fromStdString(AttendedAddressFeedbackWorktree);
			});
			address->click();
			aStage = 27;
			return false;
		}
		case 27: {
			// [[BPR-2666]]. What the press opened, read once Qt has shown the
			// worktree row: one the window rebuilt while Workflow was showing
			// is hidden until the event loop's next pass, and this tick can
			// come in the same pass as that rebuild.
			auto* const choose = workflow->findChild<QPushButton*>(QStringLiteral("authorChooseWorktree"));
			if (choose != nullptr && show_pending(*choose, aWindow)) {
				return false;
			}
			auto* const tabs = aWindow.author_tabs();
			QTextStream{ stdout } << "ATTENDED_ADDRESS_FEEDBACK_ASKED:chooser=" << AttendedAddressFeedbackChooserAsked
								  << ":mode=" << (aWindow.current_modality() == bpr::qt::review_modality::author ? "author" : "other")
								  << ":tab=" << (tabs == nullptr ? QString{ } : tabs->tabText(tabs->currentIndex()))
								  << ":choose=" << (choose != nullptr && choose->isVisibleTo(&aWindow) ? 1 : 0) << '\n';
			if (choose == nullptr) {
				aFinish(QStringLiteral("ATTENDED_ADDRESS_FEEDBACK_FAILED:no Choose Existing… in Author's worktree row"));
				return true;
			}
			choose->click();
			aStage = 21;
			return false;
		}
		case 21:
		case 23: {
			if (worktree.Activity != bpr::core::worktree_activity::idle) {
				return false;
			}
			if (aStage == 21 && worktree.Outcome && worktree.Outcome->Refusal != bpr::core::worktree_refusal::none) {
				const auto reason = bpr::qt::author_worktree_notice_text(worktree).remove(QChar{ 0x200B });
				aFinish(QStringLiteral("ATTENDED_ADDRESS_FEEDBACK_REFUSED:refusal=%1:mode=%2:feedback=%3:words=%4")
							.arg(QString::fromUtf8(bpr::core::stable_name(worktree.Outcome->Refusal).data()))
							.arg(aWindow.current_modality() == bpr::qt::review_modality::author ? QStringLiteral("author") : QStringLiteral("other"))
							.arg(aWindow.showing_local_draft() ? 1 : 0)
							.arg(reason.simplified()));
				return true;
			}
			const auto& draft = aWindow.local_draft()->projection().Draft;
			const auto  head  = aWindow.feedback_head_shown();
			auto* const tabs  = aWindow.author_tabs();
			if (!aWindow.showing_local_draft() || !draft || !draft->Association || tabs == nullptr || head.State == bpr::core::feedback_head_state::unobserved) {
				return false;
			}
			// [[BPR-2106]]. And its items, each conversation placed or not.
			const auto& items = aWindow.feedback_shown();
			if (!items.ThreadsRead || aWindow.feedback_placing()) {
				return false;
			}
			// [[BPR-2634]]. And its report is the document in front, opened
			// through the window's own tab host.
			if (!aWindow.feedback_report_shown() || !aWindow.author_feedback_page()->isVisible()) {
				return false;
			}
			auto places = std::map<std::string, int>{ };
			for (const auto& placement : aWindow.feedback_placements_shown()) {
				++places[std::string{ bpr::core::stable_name(placement.State) }];
			}
			auto placesText = QString{ };
			for (const auto& [state, count] : places) {
				placesText += QStringLiteral("%1%2=%3").arg(placesText.isEmpty() ? QString{ } : QStringLiteral(","), QString::fromStdString(state)).arg(count);
			}
			const auto  itemsText = QStringLiteral(":items=%1:awaiting=%2:resolved=%3:places=%4").arg(items.Items.size()).arg(items.Awaiting.size()).arg(items.Resolved).arg(placesText);
			auto* const feedback  = aWindow.author_feedback_page();
			auto* const state     = feedback->findChild<QLabel*>(QStringLiteral("workbenchFeedbackHeadState"));
			auto* const detail    = feedback->findChild<QLabel*>(QStringLiteral("workbenchFeedbackHeadDetail"));
			const auto  line      = QStringLiteral("location=%1:pull-request=%2/%3#%4:mode=%5:tab=%6:head=%7:words=%8 | %9")
										.arg(text(draft->Worktree.Location), text(draft->Association->Owner), text(draft->Association->Name))
										.arg(draft->Association->Number)
										.arg(aWindow.current_modality() == bpr::qt::review_modality::author ? QStringLiteral("author") : QStringLiteral("other"))
										.arg(tabs->tabText(tabs->currentIndex()))
										.arg(QString::fromUtf8(bpr::core::stable_name(head.State).data()))
										.arg(state->text(), detail->text().remove(QChar{ 0x200B }).simplified());
			if (aStage == 23) {
				aFinish(QStringLiteral("ATTENDED_ADDRESS_FEEDBACK_REOPENED:") + line);
				return true;
			}
			QTextStream{ stdout } << "ATTENDED_ADDRESS_FEEDBACK_ITEMS" << itemsText << '\n';
			QTextStream{ stdout } << "ATTENDED_ADDRESS_FEEDBACK_OPENED:" << line << '\n';
			// [[BPR-2643]]. The head counts what is undecided, and an item's
			// place opens its lines beside the report, through the window's
			// own tab host: the report's tab stays and Author stays.
			QTextStream{ stdout } << "ATTENDED_ADDRESS_FEEDBACK_UNDECIDED:words=" << aWindow.feedback_undecided_label()->text() << ":next="
								  << (aWindow.feedback_next_undecided_button()->isVisibleTo(feedback) ? 1 : 0) << '\n';
			if (auto* const show = feedback->findChild<QAbstractButton*>(QStringLiteral("workbenchFeedbackShow")); show != nullptr) {
				show->click();
				aStage = 24;
				return false;
			}
			aFinish(QStringLiteral("ATTENDED_ADDRESS_FEEDBACK_FAILED:no placed item offers its lines"));
			return true;
		}
		case 24:
		case 25:
		case 26: {
			// [[BPR-2643]]. 24: the lines' file is in front and the report is
			// kept. 25: in Review the report's tab is gone. 26: back in
			// Author it is there again, behind the code.
			const auto& strip  = aWindow.document_tabs()->tabs();
			const auto  file   = std::ranges::find(strip, true, &bpr::qt::document_tab_presentation::Local);
			const auto  report = std::ranges::find(strip, true, &bpr::qt::document_tab_presentation::Report);
			const auto  author = aWindow.current_modality() == bpr::qt::review_modality::author;
			const auto  said   = [&] {
				return QStringLiteral("mode=%1:report=%2:file=%3")
					.arg(author ? QStringLiteral("author") : QStringLiteral("other"), report == strip.end() ? QStringLiteral("none") : report->Active ? QStringLiteral("front")
																																					  : QStringLiteral("behind"),
						 file == strip.end() ? QStringLiteral("none") : file->Active ? QStringLiteral("front")
																					 : QStringLiteral("behind"));
			};
			if (file == strip.end() || !file->Active) {
				return false;
			}
			if (aStage == 24) {
				if (report == strip.end() || aWindow.feedback_report_shown()) {
					return false;
				}
				QTextStream{ stdout } << "ATTENDED_ADDRESS_FEEDBACK_CODE:" << said() << '\n';
				aWindow.choose_modality(bpr::qt::review_modality::review);
				aStage = 25;
				return false;
			}
			if (aStage == 25) {
				if (report != strip.end() || author) {
					return false;
				}
				QTextStream{ stdout } << "ATTENDED_ADDRESS_FEEDBACK_LEFT:" << said() << '\n';
				aWindow.choose_modality(bpr::qt::review_modality::author);
				aStage = 26;
				return false;
			}
			if (report == strip.end() || !author) {
				return false;
			}
			QTextStream{ stdout } << "ATTENDED_ADDRESS_FEEDBACK_RETURNED:" << said() << '\n';
			// Again, from the pull request: its draft is associated now, so
			// it opens on Feedback without asking for a folder.
			aWindow.set_author_folder_chooser([](const QString&, const QString&) { return QString{ }; });
			aWindow.leave_local_draft();
			aStage = 22;
			return false;
		}
		case 22: {
			if (aWindow.showing_local_draft() || !worktree.Associated) {
				return false;
			}
			if (auto* const tabs = aWindow.author_tabs(); tabs != nullptr) {
				tabs->setCurrentIndex(0);
			}
			aWindow.choose_modality(bpr::qt::review_modality::overview);
			aWindow.overview_page()->address_feedback_button()->click();
			aStage = 23;
			return false;
		}
		default: {
			if (worktree.Activity != bpr::core::worktree_activity::idle) {
				return false;
			}
			if (worktree.Outcome && worktree.Outcome->Refusal != bpr::core::worktree_refusal::none) {
				aFinish(QStringLiteral("ATTENDED_AUTHOR_WORKTREE_FAILED:%1:%2")
							.arg(QString::fromUtf8(bpr::core::stable_name(worktree.Outcome->Refusal).data()), text(worktree.Outcome->Message).replace(QLatin1Char{ '\n' }, QLatin1Char{ ' ' })));
				return true;
			}
			const auto& draft = aWindow.local_draft()->projection().Draft;
			if (aStage == 3 && worktree.Outcome) {
				// Once: what the set-up came to, before the window follows it.
				QTextStream{ stdout } << "ATTENDED_AUTHOR_WORKTREE_OUTCOME:created=" << (worktree.Outcome->Created ? 1 : 0) << ":accepted=" << (worktree.Outcome->accepted() ? 1 : 0)
									  << ":relation=" << QString::fromUtf8(bpr::core::stable_name(worktree.Outcome->Relation).data()) << '\n';
				aStage = 4;
			}
			if (!aWindow.showing_local_draft() || !draft || !draft->Association || aWindow.author_worktree_setup() != nullptr) {
				return false;
			}
			// The worktree is read once before the look ends: This update has
			// listed it.
			const auto& local = aWindow.local_draft()->local_projection();
			if (!local.Observed || local.Running != bpr::application::local_changes_operation::none) {
				return false;
			}
			auto* const leftTabs = aWindow.file_search_tabs();
			const auto  leftTab  = leftTabs == nullptr ? QString{ } : leftTabs->tabText(leftTabs->currentIndex());
			// [[BPR-2507]]. The checklist's publish steps are judged too: an
			// associated draft is offered no check or creation.
			const auto offered = workflow->control(QStringLiteral("localDraftPublicationCheck")) != nullptr || workflow->control(QStringLiteral("localDraftPublicationCreate")) != nullptr
				|| workflow->text().contains(QStringLiteral("Not on GitHub")) || workflow->text().contains(QStringLiteral("Create draft pull request"));
			// [[BPR-2684]]. With `--author-worktree-progress` the course goes on
			// through the bar before it ends: one of the pull request's files
			// in front, the title row's name and chip, the track live once
			// that file's receipt is read, Accept pressed, and the file's row
			// in Files marked accepted (`ATTENDED_AUTHOR_WORKTREE_PROGRESS`,
			// then `ATTENDED_AUTHOR_WORKTREE_ACCEPTED`).
			if (aStage < 3000 && QCoreApplication::arguments().contains(QStringLiteral("--author-worktree-progress"))) {
				constexpr auto polls  = 900;
				auto* const    accept = aWindow.findChild<QToolButton*>(QStringLiteral("workbenchAcceptFileButton"));
				auto* const    seen   = aWindow.findChild<QToolButton*>(QStringLiteral("workbenchProgressSeenStep"));
				const auto     path   = local.WholePullRequest.empty() ? std::string{ } : local.WholePullRequest.front().Path;
				const auto     index  = aWindow.files_tree()->tree_model()->index_for_file(bpr::core::local_presentation_file(draft->Id.Value, path));
				const auto     mark   = index.isValid() ? index.data(bpr::qt::files_tree_model::progress_role).toInt() : -2;
				if (aStage < 1000) {
					if (path.empty() || accept == nullptr || seen == nullptr || !aWindow.open_local_file(text(path))) {
						aFinish(QStringLiteral("ATTENDED_AUTHOR_WORKTREE_PROGRESS_FAILED:no-file:%1").arg(text(path)));
						return true;
					}
					aStage = 1000;
					return false;
				}
				if (aStage < 2000) {
					if (!seen->isVisible() || !accept->isEnabled()) {
						if (++aStage == 1000 + polls) {
							aFinish(QStringLiteral("ATTENDED_AUTHOR_WORKTREE_PROGRESS_FAILED:resting:shown=%1:%2").arg(seen->isVisible() ? 1 : 0).arg(seen->toolTip()));
							return true;
						}
						return false;
					}
					auto* const chip = qobject_cast<QLabel*>(aWindow.strip_draft_chip());
					QTextStream{ stdout } << "ATTENDED_AUTHOR_WORKTREE_PROGRESS:file=" << text(path) << ":title=" << aWindow.identity_label()->text()
										  << ":chip=" << (aWindow.strip_draft_shown() && chip != nullptr ? chip->text() : QStringLiteral("none")) << ":seen=" << (seen->isChecked() ? 1 : 0)
										  << ":accepted=" << (accept->defaultAction()->isChecked() ? 1 : 0) << ":mark=" << mark << ":headline=" << workflow->headline()->text()
										  << ":handoff=" << aWindow.local_draft()->create_button()->text() << '\n';
					accept->click();
					aStage = 2000;
					return false;
				}
				if (!accept->defaultAction()->isChecked() || mark != static_cast<int>(bpr::core::file_progress_mark::accepted)) {
					if (++aStage == 2000 + polls) {
						aFinish(QStringLiteral("ATTENDED_AUTHOR_WORKTREE_PROGRESS_FAILED:not-accepted:checked=%1:mark=%2").arg(accept->defaultAction()->isChecked() ? 1 : 0).arg(mark));
						return true;
					}
					return false;
				}
				QTextStream{ stdout } << "ATTENDED_AUTHOR_WORKTREE_ACCEPTED:file=" << text(path) << ":mark=" << mark << '\n';
				aStage = 3000;
			}
			// [[BPR-2684]]. The look as it ends, for the attended question's
			// image: offscreen only, and only where a folder is named.
			if (const auto folder = qEnvironmentVariable("BPR_ATTENDED_SAMPLE_RENDERS"); !folder.isEmpty() && QGuiApplication::platformName() == QStringLiteral("offscreen")) {
				static_cast<void>(aWindow.grab().save(QDir{ folder }.filePath(QStringLiteral("author-worktree.png")), "PNG"));
			}
			QTextStream{ stdout } << "ATTENDED_AUTHOR_WORKTREE_LOADED:left=" << leftTab << ":whole=" << local.WholePullRequest.size() << '\n';
			aFinish(QStringLiteral("ATTENDED_AUTHOR_WORKTREE_SET_UP:location=%1:branch=%2:pull-request=%3/%4/%5#%6:mode=%7:publish-steps=%8:checked=%9")
						.arg(text(draft->Worktree.Location), text(draft->Branch), text(draft->Association->Host), text(draft->Association->Owner), text(draft->Association->Name))
						.arg(draft->Association->Number)
						.arg(aWindow.current_modality() == bpr::qt::review_modality::author ? QStringLiteral("author") : QStringLiteral("other"))
						.arg(offered ? QStringLiteral("not-on-github") : QStringLiteral("on-github"))
						.arg(aWindow.local_draft()->projection().Publishing.Checked || aWindow.local_draft()->projection().Publishing.Checking ? 1 : 0));
			return true;
		}
		}
	}

	void schedule_attended_reveal(
		bpr::app::github_application& aApplication,
		std::string                   aPath,
		QString                       aPullRequest,
		std::optional<std::string>    aLook         = std::nullopt,
		std::optional<std::string>    aReadState    = std::nullopt,
		const bool                    aOpenOnGithub = false)
	{
		enum class step : std::uint8_t {
			connect,
			compact_home,
			open,
			reveal,
			agent_ready,
			draft,
		};
		struct reveal_state
		{
			step                        Step = step::connect;
			automated_clock::time_point Started;
			/// [[BPR-2460]]. How far the author-worktree look's course has gone.
			int Worktree = 0;
		};
		auto        state = std::make_shared<reveal_state>(reveal_state{ .Started = automated_clock::now() });
		auto* const timer = new QTimer{ &aApplication.window() };
		timer->setInterval(50);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, state, path = std::move(aPath), pullRequest = std::move(aPullRequest), look = std::move(aLook), readState = std::move(aReadState), aOpenOnGithub, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			auto&      window       = aApplication.window();
			const auto renderSample = [&window](const QString& aName) {
				const auto folder = qEnvironmentVariable("BPR_ATTENDED_SAMPLE_RENDERS");
				return folder.isEmpty() || (QGuiApplication::platformName() == QStringLiteral("offscreen") && window.grab().save(QDir{ folder }.filePath(aName), "PNG"));
			};
			const auto finish = [timer](const QString& aLine) {
				QTextStream{ stdout } << aLine << '\n';
				timer->stop();
				timer->deleteLater();
			};
			if (automated_clock::now() - state->Started > std::chrono::seconds{ 90 }) {
				finish(QStringLiteral("ATTENDED_FILE_FAILED:timeout:step=%1").arg(static_cast<int>(state->Step)));
				return;
			}
			switch (state->Step) {
			case step::connect:
				if (look == "compact-home") {
					// [[BPR-2548]]. Focus before narrowing so the smaller
					// view exercises retention, not a second focus request.
					window.resize(1'000, 600);
					window.home_open_bar()->setFocus(Qt::OtherFocusReason);
					state->Step = step::compact_home;
					return;
				}
				if (window.github_connect_action()->isEnabled()) {
					window.github_connect_action()->trigger();
					state->Step = step::open;
				}
				return;
			case step::compact_home: {
				const auto* const art = window.dif();
				// [[BPR-2206]]. Account setup replaces the landing card in
				// the complete app. Dif keeps the accepted corner slot.
				if (art == nullptr || !window.showing_home() || !window.home_open_bar()->isVisible() || !window.account_setup()->isVisible()) {
					return;
				}
				const auto narrow = window.width() == 900;
				if (window.focusWidget() != window.home_open_bar() || QGuiApplication::font().stretch() != 125
					|| (!narrow && window.width() != 1'000) || !art->isVisible() || art->size() != QSize{ 28, 28 }
					|| !renderSample(QStringLiteral("home-%1.png").arg(window.width()))) {
					finish(QStringLiteral("ATTENDED_HOME_FAILED:width=%1:stretch=%2:focus=%3:art=%4").arg(window.width()).arg(QGuiApplication::font().stretch()).arg(window.focusWidget() == window.home_open_bar()).arg(art->isVisible() ? art->width() : 0));
					return;
				}
				if (!narrow && qEnvironmentVariableIntValue("BPR_ATTENDED_HOME_WIDTH") == 900) {
					window.resize(900, 600);
					return;
				}
				finish(QStringLiteral("ATTENDED_SAMPLE_SHOWN:home-width=%1:stretch=125:input-focused:corner=%2").arg(window.width()).arg(art->width()));
				return;
			}
			case step::open:
				if (window.github_status_text() == "GitHub account connected." && window.github_open_action()->isEnabled()) {
					window.home_open_bar()->setText(pullRequest);
					window.home_open_action()->trigger();
					state->Step = step::reveal;
				}
				return;
			case step::reveal:
				if (path.empty()) {
					if (look == "suggest-change") {
						// [[BPR-2078]]. The first added line of renderer.cpp
						// in check-failure-v1 is draw_scene() on line six.
						const auto file = QStringLiteral("src/engine/renderer.cpp");
						if (window.active_document_path() != file) {
							static_cast<void>(window.open_file_in_review(file));
							return;
						}
						window.open_agent_question();
						state->Step = step::agent_ready;
						return;
					}
					if (look == "update-conflict") {
						if (!attended_update_conflict_ready(window)) {
							return;
						}
						const auto root = qEnvironmentVariable("BPR_ATTENDED_UPDATE_RENDER_ROOT");
						if (!root.isEmpty() && !window.grab().save(QDir{ root }.filePath(QStringLiteral("status-update.png")), "PNG")) {
							finish(QStringLiteral("ATTENDED_UPDATE_RENDER_FAILED"));
							return;
						}
						QTextStream{ stdout } << "ATTENDED_HEAD:" << QString::fromStdString(bpr::app::detail::github_application_fixture_access::accepted_head(aApplication)) << '\n';
						finish(QStringLiteral("ATTENDED_PULL_REQUEST_OPENED:status-conflict:agent-accent:qt=%1").arg(QString::fromLatin1(qVersion())));
						return;
					}
					if (look == "author-worktree") {
						if (step_attended_author_worktree(window, state->Worktree, finish)) {
							return;
						}
						return;
					}
					if (!window.showing_home() && (!aOpenOnGithub || window.open_on_github_action()->isEnabled())) {
						if (QCoreApplication::arguments().contains(QStringLiteral("--attended-saved-prompts"))) {
							const auto* const notice = window.findChild<QDialog*>(QStringLiteral("savedPromptsDialog"));
							if (notice && notice->isVisible()) {
								finish(QStringLiteral("ATTENDED_PROMPT_COPIES_SHOWN"));
							}
							return;
						}
						if (aOpenOnGithub) {
							// [[BPR-1338]]. The window's own action, as the title
							// row's button triggers it; the status bar says a
							// refusal, and nothing when the page was handed over.
							window.open_on_github_action()->trigger();
							QTextStream{ stdout } << "ATTENDED_OPEN_ON_GITHUB_TRIGGERED:status=" << window.statusBar()->currentMessage() << '\n';
						}
						finish(look == "checks" ? QStringLiteral("ATTENDED_SAMPLE_SHOWN:checks") : QStringLiteral("ATTENDED_PULL_REQUEST_OPENED"));
					}
					return;
				}
				switch (bpr::app::detail::github_application_fixture_access::reveal_fixture_file(aApplication, path)) {
				case bpr::app::detail::fixture_file_reveal_result::pending:
					return;
				case bpr::app::detail::fixture_file_reveal_result::shown:
					if (const auto render = qEnvironmentVariable("BPR_ATTENDED_LATER_FILE_RENDER"); window.testAttribute(Qt::WA_DontShowOnScreen) && !render.isEmpty()) {
						const auto* const surface = window.comparison_surface();
						const auto&       result  = surface->current_result();
						if (surface->geometry_pending()) {
							return;
						}
						if (!result || !result->Alignment.Key.EarlierUnavailable || !result->RightDocument || !window.grab().save(render, "PNG")) {
							finish(QStringLiteral("ATTENDED_FILE_FAILED:later-file-render"));
							return;
						}
						QTextStream{ stdout } << "ATTENDED_LATER_FILE_RENDERED\n";
					}
					// [[BPR-1293]]. The fixture's read state, recorded through the
					// review ledger before the person looks.
					if (readState) {
						const auto marked = bpr::app::detail::github_application_fixture_access::apply_fixture_read_state(aApplication, *readState);
						QTextStream{ stdout } << (marked ? QStringLiteral("ATTENDED_READ_STATE:%1").arg(*marked) : QStringLiteral("ATTENDED_READ_STATE_FAILED")) << '\n';
					}
					// [[BPR-1331]]. Which head is shown, so a launcher can tell
					// the first head from a pushed one.
					QTextStream{ stdout } << "ATTENDED_HEAD:" << QString::fromStdString(bpr::app::detail::github_application_fixture_access::accepted_head(aApplication)) << '\n';
					finish(QStringLiteral("ATTENDED_FILE_SHOWN:%1").arg(QString::fromStdString(path)));
	#if defined(BPR_AGENT_INTEGRATIONS)
					// [[BPR-2239]]. `1` is a look at the next push, whose own
					// path is What changed since my review; `file` is a look
					// on a file with no push, where it is not offered.
					if (const auto check = qEnvironmentVariable("BPR_ATTENDED_FIXTURE_AGENT_CHECK"); check == QStringLiteral("1") || check == QStringLiteral("file")) {
						schedule_attended_fixture_agent_check(aApplication, path, check == QStringLiteral("1"));
					}
	#endif
					if (look == "workshop") {
						schedule_attended_workshop_look(aApplication);
					} else if (look == "unknown-review") {
						schedule_attended_unknown_review_look(aApplication);
					} else if (look == "finish-review") {
						schedule_attended_finish_review_look(aApplication);
					} else if (look == "local-comments") {
						schedule_attended_local_comments_look(aApplication);
					} else if (look == "local-draft") {
						schedule_attended_local_draft_look(aApplication);
					} else if (look == "conversation") {
						schedule_attended_conversation_look(aApplication);
					} else if (look == "tour") {
						schedule_attended_tour_look(aApplication);
					} else if (look == "drawer-context") {
						// [[BPR-2458]]. The tour first, then a report beside it.
						schedule_attended_tour_look(aApplication, false, [&aApplication] { schedule_attended_drawer_context_look(aApplication); });
					} else if (look == "tour-follower") {
						schedule_attended_tour_follower_look(aApplication);
					} else if (look == "tour-authoring") {
						schedule_attended_tour_look(aApplication, true);
					} else if (look == "prompt-editor") {
						schedule_attended_prompt_editor_look(aApplication);
					} else if (look == "share") {
						schedule_attended_share_look(aApplication);
					} else if (look == "profiles") {
						schedule_attended_profiles_look(aApplication);
					} else if (look == "launch-options") {
						schedule_attended_launch_options_look(aApplication);
					} else if (look == "launch-fix") {
						schedule_attended_launch_fix_look(aApplication);
	#if defined(BPR_AGENT_INTEGRATIONS)
					} else if (look == "session-titles") {
						schedule_attended_session_titles(aApplication);
					} else if (look == "agent") {
						schedule_attended_agent_look(aApplication);
					} else if (look == "agent-helpers") {
						schedule_attended_agent_helpers_look(aApplication);
					} else if (look == "repository") {
						schedule_attended_repository_look(aApplication);
	#endif
					} else if (look) {
						schedule_attended_preflight_look(aApplication, *look);
					}
					return;
				case bpr::app::detail::fixture_file_reveal_result::failed:
					finish(QStringLiteral("ATTENDED_FILE_FAILED:%1").arg(QString::fromStdString(path)));
					return;
				}
				return;
			case step::agent_ready:
				if (window.agent_tab()->setup_readiness() == bpr::qt::agent_setup_readiness::ready
					&& bpr::app::detail::github_application_fixture_access::agent_conversation_loaded(aApplication).value_or(true)
					&& window.comparison_surface()->current_result() && window.comparison_surface()->select_conversation_line(bpr::core::diff_side::right, 5U)) {
					state->Step = step::draft;
				}
				return;
			case step::draft: {
				const auto& draft = window.review_editor()->shown_draft();
				if (!draft || draft->Anchor.Side != bpr::core::diff_side::right || draft->Anchor.Line != 5U) {
					return;
				}
				auto* const cards = window.conversation_panel()->cards();
				if (!cards->writing_draft()) {
					window.add_comment_action()->trigger();
					return;
				}
				auto* const editor = cards->draft_editor();
				if (!editor || !editor->isVisible()) {
					return;
				}
				if (editor->toPlainText().isEmpty()) {
					editor->setPlainText(QStringLiteral("Explain why we draw before presenting."));
					editor->setFocus(Qt::OtherFocusReason);
					return;
				}
				if (draft->Body != "Explain why we draw before presenting." || !window.agent_suggestion_presentation_now().Offered) {
					return;
				}
				finish(renderSample(QStringLiteral("suggest-change.png")) ? QStringLiteral("ATTENDED_SAMPLE_SHOWN:suggest-change:renderer.cpp:6") : QStringLiteral("ATTENDED_FILE_FAILED:suggest-render"));
				return;
			}
			}
		});
		timer->start();
	}

	// RFC-BPR-0032 amendment r1. `--attended-account-setup-look`: the window
	// stays signed out on Home, where the account setup stands. One line says
	// when it shows. A code that has been shown for twelve seconds is approved
	// by the fixture, standing in for the reviewer finishing on GitHub, so the
	// browser way reaches its Confirm and Ready steps; a new code waits again.
	void schedule_attended_account_setup_look(bpr::app::github_application& aApplication, std::shared_ptr<std::atomic_bool> aApproval)
	{
		struct look_state
		{
			bool                                       Shown = false;
			std::string                                Code;
			std::optional<automated_clock::time_point> CodeShown;
			automated_clock::time_point                Started;
		};
		auto        state = std::make_shared<look_state>(look_state{ .Started = automated_clock::now() });
		auto* const timer = new QTimer{ &aApplication.window() };
		timer->setInterval(100);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, state, approval = std::move(aApproval), alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			auto* const setup = aApplication.window().account_setup();
			if (!state->Shown) {
				if (setup != nullptr && setup->isVisible() && setup->projection().State.Phase == bpr::core::account_setup_phase::choosing_server) {
					state->Shown = true;
					QTextStream{ stdout } << "ATTENDED_ACCOUNT_SETUP_SHOWN\n";
				} else if (automated_clock::now() - state->Started > std::chrono::seconds{ 90 }) {
					QTextStream{ stdout } << "ATTENDED_ACCOUNT_SETUP_FAILED:timeout\n";
					timer->stop();
					timer->deleteLater();
				}
				return;
			}
			if (setup == nullptr || !approval) {
				return;
			}
			const auto& projection = setup->projection();
			if (projection.State.Phase != bpr::core::account_setup_phase::awaiting_browser || projection.Device.UserCode.empty()) {
				state->Code.clear();
				state->CodeShown.reset();
				approval->store(true);
				return;
			}
			if (projection.Device.UserCode != state->Code) {
				state->Code      = projection.Device.UserCode;
				state->CodeShown = automated_clock::now();
				approval->store(true);
				return;
			}
			if (state->CodeShown && automated_clock::now() - *state->CodeShown > std::chrono::seconds{ 12 }) {
				approval->store(false);
			}
		});
		timer->start();
	}

	// RFC-BPR-0138 ([[BPR-2553]]). `--attended-home-babysitting`: the look's
	// babysitting. Three of the moves fixture's pull requests of mine are
	// babysat (Returned, Failing, Waiting) and one, which Home no longer
	// lists, merged two days ago. Each log already holds quiet notes, raises
	// and lifecycle entries, in the core's own words, and I last looked three
	// hours ago. What the babysat read then finds on its first read is decided
	// live: the memory is empty, so Returned and Failing are raised for real.
	[[nodiscard]] auto attended_babysitting_state(const std::map<std::int64_t, bpr::core::pull_request_ref>& aRefs, const bpr::core::babysat_options& aDefaults) -> bpr::core::babysitting_state
	{
		using namespace bpr::core;
		const auto now   = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
		const auto hour  = std::int64_t{ 60 } * 60;
		const auto day   = 24 * hour;
		auto       state = babysitting_state{ .Defaults = aDefaults };
		const auto add   = [&](const pull_request_ref& aRef, std::string aTitle, const std::int64_t aStarted, std::vector<babysat_log_entry> aLog) -> babysat_pull_request& {
			auto started = start_babysitting(std::move(state), aRef, true, true, aDefaults, aStarted);
			state        = title_babysat(std::move(started.State), aRef, std::move(aTitle));
			auto& pull   = *std::ranges::find(state.PullRequests, aRef, &babysat_pull_request::Ref);
			append_babysat_log(pull.Log, aLog);
			pull.Base              = "main";
			pull.Memory.Baseline   = true;
			pull.Memory.Head       = std::string(40U, 'a');
			pull.Memory.LastReadAt = now - 30;
			pull.LastLookedAt      = now - 3 * hour;
			return pull;
		};
		const auto quiet = [](const std::int64_t aAt, std::string aText) { return babysat_log_entry{ .At = aAt, .Kind = babysat_log_kind::quiet, .Reason = babysat_reason::checks_running, .Text = std::move(aText) }; };
		const auto raise = [](const std::int64_t aAt, const babysat_reason aReason, std::string aText) { return babysat_log_entry{ .At = aAt, .Kind = babysat_log_kind::raise, .Reason = aReason, .Text = std::move(aText) }; };
		const auto back  = [](const std::int64_t aAt, std::string aText) { return babysat_log_entry{ .At = aAt, .Kind = babysat_log_kind::withdrawn, .Reason = babysat_reason::failing, .Text = std::move(aText) }; };
		add(aRefs.at(4030), "Render retained frames before presenting", now - 2 * day,
			{ quiet(now - 2 * day, "First read: head 81be07d, 6 checks"), quiet(now - day, "Required checks passed"), quiet(now - 20 * hour, "2 comments from bots"),
			  raise(now - 6 * hour, babysat_reason::returned, "Returned: 2 comments from cy"), quiet(now - 5 * hour, "New head 3f9a2c1"), quiet(now - 2 * hour, "6 checks running") });
		add(aRefs.at(4033), "Pool frames by size class", now - day,
			{ quiet(now - day, "First read: head 5c01d9e, 4 checks"), raise(now - 9 * hour, babysat_reason::failing, "Failing: build-mac"), quiet(now - 8 * hour, "build-mac passed on a second run"),
			  back(now - 8 * hour, "No longer failing: build-mac"), quiet(now - 4 * hour, "Optional check lint failed"), quiet(now - 90 * 60, "build-windows failed, also failing on main") });
		add(aRefs.at(4037), "Resize without dropping the retained frame", now - 3 * day,
			{ quiet(now - 3 * day, "First read: head 77d2b10, 5 checks"), quiet(now - 2 * day, "Required checks passed"), quiet(now - 26 * hour, "alice approved"),
			  quiet(now - 40 * 60, "Waiting on cy for 3 d 0 h") });
		// RFC-BPR-0139 ([[BPR-2557]] AC12). Both acts turned on for the waiting
		// pull request, a day ago, and the log holding one rerun and one merge
		// of the base, each in the core's own words.
		{
			const auto& waiting = aRefs.at(4037);
			auto        acts    = std::ranges::find(state.PullRequests, waiting, &babysat_pull_request::Ref)->Options;
			acts.Rerun          = babysat_rerun::did_not_finish;
			acts.MergeBase      = true;
			state               = set_babysat_options(std::move(state), waiting, acts, now - 30 * hour);
			auto& memory        = std::ranges::find(state.PullRequests, waiting, &babysat_pull_request::Ref)->Memory;
			memory.Checks       = { babysat_check{ .Name = "build-linux", .Required = true, .Conclusion = babysat_check_conclusion::did_not_finish, .OnBase = std::nullopt, .Rerun = { } } };
			state               = begin_babysat_act(std::move(state), waiting, babysat_act{ .Kind = babysat_act_kind::rerun_check, .Head = std::string(40U, 'a'), .Check = "build-linux", .Rerun = "4242", .BaseHead = { } }, now - 28 * hour)
									  .State;
			state               = begin_babysat_act(std::move(state), waiting, babysat_act{ .Kind = babysat_act_kind::merge_base, .Head = std::string(40U, 'a'), .Check = { }, .Rerun = { }, .BaseHead = std::string(40U, 'b') }, now - 20 * hour)
									  .State;
			auto&      pull     = *std::ranges::find(state.PullRequests, waiting, &babysat_pull_request::Ref);
			const auto merged   = std::vector{ babysat_log_entry{ .At = now - 20 * hour + 90, .Kind = babysat_log_kind::quiet, .Reason = babysat_reason::merged_base, .Text = "Merged main in: head 9d4e1b2" } };
			append_babysat_log(pull.Log, merged);
			// The acts were seeded after the later notes; the log reads in
			// time order, as the host writes it.
			std::ranges::stable_sort(pull.Log, { }, &babysat_log_entry::At);
			pull.Memory.Checks.clear();
		}
		auto merged   = aRefs.at(4030);
		merged.Number = 4029;
		auto& ended   = add(merged, "Drop the legacy swapchain path", now - 6 * day,
							{ quiet(now - 6 * day, "First read: head 0e4f7aa, 5 checks"), raise(now - 3 * day, babysat_reason::ready, "Ready to merge"),
							  babysat_log_entry{ .At = now - 2 * day, .Kind = babysat_log_kind::lifecycle, .Reason = babysat_reason::merged, .Text = "Merged; babysitting ended" } });
		ended.EndedAt = now - 2 * day;
		ended.End     = babysat_end::merged;
		return state;
	}

	// [[BPR-1357]]. `--attended-home-look`: before a person looks, the
	// fixture's account signs in, opens its pull request once from the Home
	// bar (so Recently viewed holds it), saves its repository from Settings ›
	// Repositories (so discovery lists Home's rows), and returns to Home. Only
	// then is the slow network armed, so everything the person opens from Home
	// waits `aDelay` milliseconds on each of its first two answers. One line
	// says whether it got there.
	void schedule_attended_home_look(
		bpr::app::github_application&                                aApplication,
		QString                                                      aPullRequest,
		std::shared_ptr<bpr::app::detail::github_read_delay_fixture> aDelay,
		const std::uint32_t                                          aMilliseconds,
		const bool                                                   aBabysitting = false)
	{
		enum class step : std::uint8_t {
			connect,
			open,
			opened,
			save,
			saved,
			babysit,
		};
		struct look_state
		{
			step                        Step = step::connect;
			automated_clock::time_point Started;
			bool                        Refreshing = false;
			bool                        Refreshed  = false;
			automated_clock::time_point RefreshAt;
		};
		auto        state = std::make_shared<look_state>(look_state{ .Started = automated_clock::now() });
		auto* const timer = new QTimer{ &aApplication.window() };
		timer->setInterval(50);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, state, pullRequest = std::move(aPullRequest), delay = std::move(aDelay), aMilliseconds, aBabysitting, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			auto&      window = aApplication.window();
			const auto finish = [timer](const QString& aLine) {
				QTextStream{ stdout } << aLine << '\n';
				timer->stop();
				timer->deleteLater();
			};
			if (automated_clock::now() - state->Started > std::chrono::seconds{ 90 }) {
				finish(QStringLiteral("ATTENDED_HOME_FAILED:timeout:step=%1").arg(static_cast<int>(state->Step)));
				return;
			}
			const auto rows = [&window] {
				auto count = 0;
				for (const auto group : { bpr::qt::home_group::needs_you, bpr::qt::home_group::my_pull_requests, bpr::qt::home_group::waiting_on_others, bpr::qt::home_group::following }) {
					if (auto* const model = window.home_list()->state_model(group); model != nullptr) {
						count += model->rowCount();
					}
				}
				return count;
			};
			switch (state->Step) {
			case step::connect:
				if (window.github_connect_action()->isEnabled()) {
					window.github_connect_action()->trigger();
					state->Step = step::open;
				}
				return;
			case step::open:
				if (window.github_status_text() == "GitHub account connected." && window.github_open_action()->isEnabled()) {
					window.home_open_bar()->setText(pullRequest);
					window.home_open_action()->trigger();
					state->Step = step::opened;
				}
				return;
			case step::opened:
				if (!window.showing_home() && window.github_status_text() == "Pull request ready.") {
					window.home_action()->trigger();
					state->Step = step::save;
				}
				return;
			case step::save:
				if (window.showing_home() && window.add_saved_repository_action() != nullptr) {
					window.open_repository_addition();
					window.saved_repository_name()->setText(pullRequest.section(QLatin1Char{ '#' }, 0, 0));
					if (auto* const add = window.repository_addition_draft()->findChild<QPushButton*>(QStringLiteral("repositoryAdditionAdd")); add != nullptr && add->isEnabled()) {
						add->click();
						state->Step = step::saved;
					}
				}
				return;
			case step::saved:
				if (!window.repository_addition_draft()->isVisible() && rows() >= 2) {
					window.settings()->hide();
					window.home_action()->trigger();
					delay->Milliseconds = aMilliseconds;
					if (aBabysitting) {
						state->Step = step::babysit;
						return;
					}
					finish(QStringLiteral("ATTENDED_HOME_SHOWN:rows=%1:delay=%2ms").arg(rows()).arg(aMilliseconds));
				}
				return;
			case step::babysit: {
				// Home's action is a toggle, and the step before may have left
				// the review showing: the look opens on Home.
				if (!window.showing_home()) {
					window.home_action()->trigger();
					return;
				}
				// Home's moves come from a refresh's batched read, as a person's
				// first Refresh would give them: once, and the step waits for it
				// to settle.
				if (!state->Refreshed) {
					if (!state->Refreshing && window.queue_refresh_action()->isEnabled()) {
						window.queue_refresh_action()->trigger();
						state->Refreshing = true;
						state->RefreshAt  = automated_clock::now();
					} else if (state->Refreshing && (!window.queue_refresh_action()->isEnabled() || automated_clock::now() - state->RefreshAt > std::chrono::seconds{ 5 })) {
						state->Refreshed = true;
					}
					return;
				}
				if (!window.queue_refresh_action()->isEnabled()) {
					return;
				}
				// RFC-BPR-0138 ([[BPR-2553]]). The rows Home lists, by number.
				auto refs = std::map<std::int64_t, bpr::core::pull_request_ref>{ };
				for (const auto group : { bpr::qt::home_group::my_pull_requests, bpr::qt::home_group::waiting_on_others }) {
					auto* const view = window.home_list()->state_view(group);
					for (auto row = 0; view != nullptr && row < view->model()->rowCount(); ++row) {
						view->setCurrentIndex(view->model()->index(row, 0));
						if (const auto item = window.home_list()->current_queue_item(); item.has_value()) {
							refs.emplace(item->Ref.Number, item->Ref);
						}
					}
				}
				auto* const host = bpr::app::detail::github_application_fixture_access::babysitting(aApplication);
				if (host == nullptr || !refs.contains(4030) || !refs.contains(4033) || !refs.contains(4037)) {
					return;
				}
				host->restore(attended_babysitting_state(refs, host->defaults()));
				// The owner, 2026-12-08 ([[BPR-2557]]): "I don't like that
				// babysitting is scrolled off the top by default." Reading the
				// refs above selected every row in turn, and each selection
				// scrolled its row into view; the look opens on Home's top, the
				// Babysitting section first, with no row chosen.
				for (const auto group : { bpr::qt::home_group::my_pull_requests, bpr::qt::home_group::waiting_on_others }) {
					if (auto* const view = window.home_list()->state_view(group); view != nullptr && view->selectionModel() != nullptr) {
						view->selectionModel()->clear();
					}
				}
				window.home_list()->verticalScrollBar()->setValue(0);
				// Offscreen captures of this candidate for the review page, only
				// when asked: Home once the first read landed, then a log.
				if (const auto render = qEnvironmentVariable("BPR_ATTENDED_HOME_RENDER"); !render.isEmpty()) {
					QTimer::singleShot(4000, &window, [&window, render, ref = refs.at(4037), alive] {
						if (alive.expired()) {
							return;
						}
						window.resize(1280, 860);
						QCoreApplication::processEvents();
						QTextStream{ stdout } << "ATTENDED_HOME_SCROLL:" << window.home_list()->verticalScrollBar()->value() << '\n';
						static_cast<void>(window.grab().save(render + QStringLiteral("/babysitting-home.png"), "PNG"));
						window.open_babysitting_log(ref);
						QCoreApplication::processEvents();
						static_cast<void>(window.babysitting_log()->grab().save(render + QStringLiteral("/babysitting-log.png"), "PNG"));
						window.babysitting_log()->close();
						// The row menu and Babysitting Options… of a babysat row.
						for (const auto group : { bpr::qt::home_group::my_pull_requests, bpr::qt::home_group::waiting_on_others }) {
							auto* const view = window.home_list()->state_view(group);
							for (auto row = 0; view != nullptr && row < view->model()->rowCount(); ++row) {
								const auto index = view->model()->index(row, 0);
								if (index.data(bpr::qt::home_row_role::identity).toString().endsWith(QStringLiteral("#%1").arg(ref.Number))) {
									view->setFocus();
									view->setCurrentIndex(index);
								}
							}
						}
						QCoreApplication::processEvents();
						auto* const menu = window.home_row_menu();
						menu->popup(window.mapToGlobal(QPoint{ 320, 240 }));
						QCoreApplication::processEvents();
						static_cast<void>(menu->grab().save(render + QStringLiteral("/babysitting-menu.png"), "PNG"));
						menu->hide();
						window.home_babysitting_options_action()->trigger();
						QCoreApplication::processEvents();
						static_cast<void>(window.babysitting_options()->grab().save(render + QStringLiteral("/babysitting-options.png"), "PNG"));
						window.babysitting_options()->reject();
						// [[BPR-2557]]. The section line's menu, and Show in Home.
						if (auto* const section = window.babysitting_section(); section != nullptr) {
							const auto& lines = section->lines();
							const auto  line  = std::ranges::find_if(lines, [&ref](const bpr::qt::home_babysat_line& aLine) { return aLine.Ref == ref; });
							if (line != lines.end() && section->show_line_menu(static_cast<std::size_t>(line - lines.begin()), window.mapToGlobal(QPoint{ 320, 240 }))) {
								QCoreApplication::processEvents();
								static_cast<void>(section->line_menu()->grab().save(render + QStringLiteral("/babysitting-line-menu.png"), "PNG"));
								section->line_menu()->hide();
							}
						}
						window.show_babysat_in_home(ref);
						QCoreApplication::processEvents();
						static_cast<void>(window.grab().save(render + QStringLiteral("/babysitting-shown-in-home.png"), "PNG"));
						window.home_list()->verticalScrollBar()->setValue(0);
						QCoreApplication::processEvents();
						// The header's own Pause, pressed: Paused beside Resume.
						static_cast<void>(window.home_list()->babysitting_panel()->grab().save(render + QStringLiteral("/babysitting-panel.png"), "PNG"));
						window.babysitting_section()->pause_button()->click();
						QTimer::singleShot(1000, &window, [&window, render, alive] {
							if (alive.expired()) {
								return;
							}
							QCoreApplication::processEvents();
							static_cast<void>(window.grab().save(render + QStringLiteral("/babysitting-paused.png"), "PNG"));
							static_cast<void>(window.home_list()->babysitting_panel()->grab().save(render + QStringLiteral("/babysitting-panel-paused.png"), "PNG"));
							window.babysitting_section()->pause_button()->click();
							QTextStream{ stdout } << "ATTENDED_HOME_RENDERED\n";
						});
					});
				}
				finish(QStringLiteral("ATTENDED_HOME_SHOWN:rows=%1:delay=%2ms:babysat=3").arg(rows()).arg(aMilliseconds));
				return;
			}
			}
		});
		timer->start();
	}

	// RFC-BPR-0140 ([[BPR-2559]]). `--attended-babysat-update`, on the babysat
	// update fixtures. At the first head (`--epoch-fixture-phase single`) the
	// reviewer's marks are made before anyone looks: the pull request opens,
	// every file is accepted but the notes, which are excluded, and a review
	// submitted with the setting on babysits it there; one line says so. At
	// the update (`reuse`, over the same data) Home lists the pull request,
	// a first refresh reads it, and the babysat read finds the update, which
	// the reader reads and the core decides with no press; one line says what
	// it decided, and Home is left to the person.
	void schedule_attended_babysat_update(bpr::app::github_application& aApplication, QString aPullRequest, const bool aUpdate)
	{
		using access = bpr::app::detail::github_application_fixture_access;
		enum class step : std::uint8_t {
			connect,
			open,
			opened,
			prepare,
			save,
			saved,
			refresh,
			decide,
			render_open,
			render_file,
		};
		struct look_state
		{
			step                        Step = step::connect;
			automated_clock::time_point Started;
			automated_clock::time_point Shown;
			bool                        Refreshing = false;
			automated_clock::time_point RefreshAt;
			int                         Interval = 0;
		};
		auto        state = std::make_shared<look_state>(look_state{ .Started = automated_clock::now() });
		auto* const timer = new QTimer{ &aApplication.window() };
		timer->setInterval(50);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, state, pullRequest = std::move(aPullRequest), aUpdate, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			auto&      window = aApplication.window();
			const auto finish = [timer](const QString& aLine) {
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
				timer->stop();
				timer->deleteLater();
			};
			if (automated_clock::now() - state->Started > std::chrono::seconds{ 150 }) {
				finish(QStringLiteral("ATTENDED_BABYSAT_UPDATE_FAILED:timeout:step=%1").arg(static_cast<int>(state->Step)));
				return;
			}
			const auto number = pullRequest.section(QLatin1Char{ '#' }, 1).toLongLong();
			const auto pulled = [&aApplication, number]() -> const bpr::core::babysat_pull_request* {
				auto* const host = access::babysitting(aApplication);
				if (host == nullptr) {
					return nullptr;
				}
				const auto& pulls = host->state().PullRequests;
				const auto  found = std::ranges::find_if(pulls, [number](const bpr::core::babysat_pull_request& aPull) { return aPull.Ref.Number == number; });
				return found == pulls.end() ? nullptr : &*found;
			};
			switch (state->Step) {
			case step::connect:
				if (window.github_connect_action()->isEnabled()) {
					window.github_connect_action()->trigger();
					state->Step = aUpdate ? step::save : step::open;
				}
				return;
			case step::open:
				if (window.github_status_text() == "GitHub account connected." && window.github_open_action()->isEnabled()) {
					window.home_open_bar()->setText(pullRequest);
					window.home_open_action()->trigger();
					state->Step = step::opened;
				}
				return;
			case step::opened:
				if (!window.showing_home() && window.github_status_text() == "Pull request ready." && !access::accepted_head(aApplication).empty()) {
					state->Step = step::prepare;
				}
				return;
			case step::prepare: {
				const auto prepared = access::exercise_babysat_update_preparation(aApplication);
				if (prepared == bpr::app::detail::review_progress_push_result::failed) {
					finish(QStringLiteral("ATTENDED_BABYSAT_UPDATE_FAILED:prepare:%1").arg(QString::fromStdString(access::babysat_update_preparation_diagnostic(aApplication))));
				} else if (prepared == bpr::app::detail::review_progress_push_result::passed) {
					QTextStream{ stdout } << "ATTENDED_HEAD:" << QString::fromStdString(access::accepted_head(aApplication)) << '\n';
					finish(QStringLiteral("ATTENDED_BABYSAT_PREPARED"));
				}
				return;
			}
			case step::save:
				if (window.github_status_text() == "GitHub account connected." && window.add_saved_repository_action() != nullptr) {
					window.open_repository_addition();
					window.saved_repository_name()->setText(pullRequest.section(QLatin1Char{ '#' }, 0, 0));
					if (auto* const add = window.repository_addition_draft()->findChild<QPushButton*>(QStringLiteral("repositoryAdditionAdd")); add != nullptr && add->isEnabled()) {
						add->click();
						state->Step = step::saved;
					}
				}
				return;
			case step::saved:
				if (!window.repository_addition_draft()->isVisible()) {
					window.settings()->hide();
					if (!window.showing_home()) {
						window.home_action()->trigger();
					}
					state->Step = step::refresh;
				}
				return;
			case step::refresh:
				// Home's facts come from a refresh's batched read, as a
				// person's first Refresh would give them.
				if (!state->Refreshing && window.queue_refresh_action()->isEnabled()) {
					window.queue_refresh_action()->trigger();
					state->Refreshing = true;
					state->RefreshAt  = automated_clock::now();
				} else if (const auto items = access::queue_items(aApplication);
						   state->Refreshing && window.queue_refresh_action()->isEnabled() && automated_clock::now() - state->RefreshAt > std::chrono::seconds{ 1 }
						   && std::ranges::any_of(items, [number](const bpr::core::queue_item& aItem) { return aItem.Ref.Number == number && !aItem.Facts.Waiting.Head.empty(); })) {
					// Home lists the pull request at its new head first: the
					// update's Seen is said on its row.
					// Babysitting reads now rather than at its next interval.
					if (auto* const babysat = access::babysitting_timer(aApplication); babysat != nullptr) {
						state->Interval = babysat->interval();
						babysat->setInterval(0);
						babysat->start();
					}
					state->Step = step::decide;
				}
				return;
			case step::decide: {
				const auto* const pull = pulled();
				if (pull == nullptr || !pull->Memory.Update || pull->Memory.Update->Head != pull->Memory.Head) {
					return;
				}
				if (auto* const babysat = access::babysitting_timer(aApplication); babysat != nullptr && state->Interval > 0) {
					babysat->setInterval(state->Interval);
				}
				const auto& update  = *pull->Memory.Update;
				auto        reasons = QStringList{ };
				for (const auto& file : update.Uninteresting) {
					reasons.append(QString::fromStdString(file.Path) + QLatin1Char{ '=' } + QString::fromUtf8(bpr::core::name(file.Reason).data(), static_cast<qsizetype>(bpr::core::name(file.Reason).size())));
				}
				if (!window.showing_home()) {
					window.home_action()->trigger();
				}
				QTextStream{ stdout } << "ATTENDED_HEAD:" << QString::fromStdString(update.Head) << '\n';
				const auto shown = QStringLiteral("ATTENDED_BABYSAT_UPDATE_SHOWN:changed=%1:interesting=%2:seen=%3:%4").arg(update.Changed).arg(update.Interesting).arg(update.Seen ? 1 : 0).arg(reasons.join(QLatin1Char{ ',' }));
				// Offscreen captures for the review page, only when asked:
				// Home, the setting, and the update's carried file.
				const auto render = qEnvironmentVariable("BPR_ATTENDED_BABYSAT_RENDER");
				if (render.isEmpty()) {
					finish(shown);
					return;
				}
				QTextStream{ stdout } << shown << '\n';
				QCoreApplication::processEvents();
				static_cast<void>(window.grab().save(render + QStringLiteral("/home.png")));
				for (auto* const widget : QApplication::allWidgets()) {
					if (widget->objectName() == QStringLiteral("babysittingSettingsGroup")) {
						static_cast<void>(widget->grab().save(render + QStringLiteral("/setting.png")));
					}
				}
				// The whole Home & queue page, as Settings shows it.
				window.open_settings(bpr::qt::settings_page::home_and_queue);
				QCoreApplication::processEvents();
				if (auto* const shell = window.settings(); shell != nullptr) {
					shell->resize(shell->size().expandedTo(QSize{ 860, 1180 }));
					QCoreApplication::processEvents();
					static_cast<void>(shell->grab().save(render + QStringLiteral("/settings-page.png")));
					shell->hide();
				}
				if (update.Interesting == 0U) {
					finish(QStringLiteral("ATTENDED_BABYSAT_RENDERED"));
					return;
				}
				window.home_open_bar()->setText(pullRequest);
				window.home_open_action()->trigger();
				state->Step = step::render_open;
				return;
			}
			case step::render_open:
				if (!window.showing_home() && window.github_status_text() == "Pull request ready.") {
					if (window.go_to_file_line(QStringLiteral("src/app/render.cpp"), 1U, false)) {
						state->Shown = automated_clock::now();
						state->Step  = step::render_file;
					}
				}
				return;
			case step::render_file:
				// A file asked for while the review still settles can be left
				// unopened; it is asked for again, as a reviewer clicks again.
				if (window.comparison_surface()->current_result() == nullptr) {
					if (automated_clock::now() - state->Shown > std::chrono::seconds{ 5 }) {
						state->Step = step::render_open;
					}
					return;
				}
				if (automated_clock::now() - state->Shown > std::chrono::seconds{ 2 }) {
					static_cast<void>(window.grab().save(qEnvironmentVariable("BPR_ATTENDED_BABYSAT_RENDER") + QStringLiteral("/review.png")));
					finish(QStringLiteral("ATTENDED_BABYSAT_RENDERED"));
				}
				return;
			}
		});
		timer->start();
	}

	// [[BPR-1289]]. `--attended-open-settings`: before a person looks,
	// Settings opens over the window through the workbench's own Settings
	// action, as Command-comma opens it, and one line says whether it showed.
	void schedule_attended_settings(bpr::app::github_application& aApplication)
	{
		QTimer::singleShot(0, &aApplication.window(), [&aApplication, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			auto& window = aApplication.window();
			window.settings_action()->trigger();
			QTextStream{ stdout } << (window.settings()->isVisible() ? "ATTENDED_SETTINGS_SHOWN" : "ATTENDED_SETTINGS_FAILED") << '\n';
		});
	}

	// [[BPR-1916]], [[BPR-1917]]. `--attended-prompt-editor`: once the file
	// shows, Settings opens on Agents with the built-in prompts,
	// and Tour outline is changed through its own Save to name the
	// fixture home's `/fixture-technical-writer`, so the look starts on a
	// changed prompt whose Reset and Preview the person tries. The skill
	// catalog is the fixture home's (`--attended-skill-home`), never the
	// person's. One line says it is shown.
	void schedule_attended_prompt_editor_look(bpr::app::github_application& aApplication)
	{
		auto* const timer   = new QTimer{ &aApplication.window() };
		const auto  started = automated_clock::now();
		timer->setInterval(50);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, started, saved = false, alive = aApplication.liveness()]() mutable {
			if (alive.expired()) {
				return;
			}
			auto&       window = aApplication.window();
			auto* const hooks  = window.flow_editor();
			const auto  finish = [timer](const QString& aLine) {
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
				timer->stop();
				timer->deleteLater();
			};
			if (automated_clock::now() - started > std::chrono::seconds{ 30 }) {
				finish(QStringLiteral("ATTENDED_PROMPT_EDITOR_FAILED:timeout"));
				return;
			}
			auto* const text   = hooks != nullptr ? hooks->findChild<QPlainTextEdit*>(QStringLiteral("writingHookInstructions")) : nullptr;
			auto* const save   = hooks != nullptr ? hooks->findChild<QPushButton*>(QStringLiteral("writingHookSave")) : nullptr;
			auto* const badge  = hooks != nullptr ? hooks->findChild<QLabel*>(QStringLiteral("writingHookBadge")) : nullptr;
			auto* const skills = hooks != nullptr ? hooks->findChild<QLabel*>(QStringLiteral("writingHookSkills")) : nullptr;
			if (text == nullptr || save == nullptr || badge == nullptr || skills == nullptr) {
				finish(QStringLiteral("ATTENDED_PROMPT_EDITOR_FAILED:surfaces"));
				return;
			}
			if (!saved) {
				// The skill catalog answers on the decision lane; wait for it.
				if (!skills->text().contains(QStringLiteral("Type /"))) {
					return;
				}
				window.settings_action()->trigger();
				window.settings()->present(bpr::qt::settings_page::agents_and_context);
				hooks->select_hook(bpr::core::writing_hook::outline);
				hooks->show_preview(false);
				text->setPlainText(text->toPlainText() + QStringLiteral("\n\nWrite it the way /fixture-technical-writer says: short paragraphs, a list where steps are a list."));
				save->click();
				saved = true;
				return;
			}
			if (badge->text() != QStringLiteral("Changed from built-in")) {
				return;
			}
			hooks->ensurePolished();
			finish(QStringLiteral("ATTENDED_PROMPT_EDITOR_SHOWN:skills=%1").arg(skills->text()));
		});
		timer->start();
	}

	// RFC-BPR-0134 ([[BPR-2483]], [[BPR-2484]]). `--attended-launch-options-look
	// PROGRAM`: once the file shows, Settings opens on Agents with a custom
	// agent, Work Claude, whose program is the fixture agent at PROGRAM acting
	// as a launcher that drops the system prompt, and whose command line is
	// two changes from its Standard; Edit agent then opens on its Launch
	// Options tab. Test this agent runs that fixture agent, never a real one.
	// One line says it is shown. An agent already there is opened as it is.
	/// The fixture agent the look's agent runs.
	std::string AttendedLaunchOptionsAgent;

	void schedule_attended_launch_options_look(bpr::app::github_application& aApplication)
	{
		auto* const timer   = new QTimer{ &aApplication.window() };
		const auto  started = automated_clock::now();
		timer->setInterval(50);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, started, step = 0, alive = aApplication.liveness()]() mutable {
			if (alive.expired()) {
				return;
			}
			auto&       window = aApplication.window();
			auto* const agents = window.agent_programs();
			const auto  finish = [timer](const QString& aLine) {
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
				timer->stop();
				timer->deleteLater();
			};
			if (automated_clock::now() - started > std::chrono::seconds{ 30 }) {
				finish(QStringLiteral("ATTENDED_LAUNCH_OPTIONS_FAILED:timeout:step=%1").arg(step));
				return;
			}
			if (agents == nullptr) {
				finish(QStringLiteral("ATTENDED_LAUNCH_OPTIONS_FAILED:surfaces"));
				return;
			}
			const auto row = [agents] {
				for (auto index = 0; index < agents->agent_list()->count(); ++index) {
					if (agents->roster_row_text(index).startsWith(QStringLiteral("Work Claude"))) {
						return index;
					}
				}
				return -1;
			};
			if (step == 0) {
				window.settings_action()->trigger();
				window.settings()->present(bpr::qt::settings_page::agents_and_context);
				if (row() < 0) {
					auto entry       = bpr::core::agent_entry{ .Name = "Work Claude", .Protocol = bpr::core::agent_protocol::claude_stream_json, .Program = AttendedLaunchOptionsAgent };
					entry.Arguments  = { "--fixture-quirk", "drops-system-prompt" };
					auto launch      = bpr::core::standard_launch_profile(bpr::core::launch_standard::claude_launcher);
					launch.Rules     = bpr::core::launch_list_form::commas;
					launch.LongPrint = true;
					entry.Launch     = bpr::core::launch_profile_differences(std::move(launch));
					const auto kept  = agents->entry_editor();
					agents->set_editor([entry](const bpr::core::agent_entry&, QWidget*) { return std::optional{ entry }; });
					agents->add_agent(std::nullopt);
					agents->set_editor(kept);
				}
				step = 1;
				return;
			}
			if (step == 1) {
				const auto found = row();
				if (found < 0) {
					return;
				}
				agents->agent_list()->setCurrentRow(found);
				step = 2;
				QTimer::singleShot(0, agents->edit_button(), &QAbstractButton::click);
				return;
			}
			for (auto* const widget : QApplication::topLevelWidgets()) {
				if (widget->objectName() == QStringLiteral("agentEntryDialog") && widget->isVisible()) {
					auto* const dialog = static_cast<bpr::qt::agent_entry_dialog*>(widget);
					dialog->show_launch_options(true);
					finish(QStringLiteral("ATTENDED_LAUNCH_OPTIONS_SHOWN:%1").arg(dialog->launch_tab()->text()));
					return;
				}
			}
		});
		timer->start();
	}

	// RFC-BPR-0134 ([[BPR-2487]]). `--attended-launch-fix-look FOLDER`: once
	// the file shows, Settings opens on Agents with three custom agents whose
	// programs are the fixture agents in FOLDER, each a launcher with a rule
	// its command line breaks: Work Claude and Team Claude are signed in only
	// with `-p` first and are written with print mode late ([[BPR-2306]]);
	// Antigravity launcher passes its settings folder on only directly after
	// `acp` and is written with the folder after the restrictions
	// ([[BPR-2495]]). The failure card's Fix, Test this agent and Find a
	// command line that works then have something to offer. Check all runs
	// once, on the fixture agents only. One line says it is shown. An agent
	// already there is left as it is.
	/// The folder holding the fixture `claude` and `agy` the look's agents run.
	std::string AttendedLaunchFixAgents;

	/// One step of the launch fix look's capture: Test this agent and Find a
	/// command line that works for Team Claude, Test this agent for
	/// Antigravity launcher, then a question to Work Claude and to
	/// Antigravity launcher on the Agent tab, each failure card and its Try
	/// this fix. True once every image is saved.
	auto attended_launch_fix_capture(bpr::qt::workbench_window& aWindow, const QString& aFolder, int& aStep, automated_clock::time_point& aSince, std::size_t& aTurns) -> bool
	{
		auto* const agents = aWindow.agent_programs();
		const auto  save   = [&aFolder](QWidget* aWidget, const QString& aName) {
			QDir{ }.mkpath(aFolder);
			QApplication::processEvents();
			static_cast<void>(aWidget->grab().save(aFolder + QStringLiteral("/") + aName + QStringLiteral(".png")));
			QTextStream{ stdout } << "ATTENDED_LAUNCH_FIX_CAPTURED:" << aName << '\n';
			QTextStream{ stdout }.flush();
		};
		const auto next = [&aStep, &aSince] {
			++aStep;
			aSince = automated_clock::now();
		};
		const auto waited = [&aSince](const int aMilliseconds) { return automated_clock::now() - aSince > std::chrono::milliseconds{ aMilliseconds }; };
		const auto dialog = []() -> bpr::qt::agent_entry_dialog* {
			for (auto* const widget : QApplication::topLevelWidgets()) {
				if (widget->objectName() == QStringLiteral("agentEntryDialog") && widget->isVisible()) {
					return static_cast<bpr::qt::agent_entry_dialog*>(widget);
				}
			}
			return nullptr;
		};
		const auto edit = [agents](const QString& aName) {
			for (auto index = 0; index < agents->agent_list()->count(); ++index) {
				if (agents->roster_row_text(index).startsWith(aName)) {
					agents->agent_list()->setCurrentRow(index);
					QTimer::singleShot(0, agents->edit_button(), &QAbstractButton::click);
					return;
				}
			}
		};
		auto* const tab = aWindow.agent_tab();
		const auto  ask = [&aWindow, tab, &aTurns](const QString& aAgent) {
			aTurns               = tab->turn_count();
			auto* const selector = aWindow.agent_panel()->profile_selector();
			selector->setCurrentIndex(selector->findText(aAgent));
			QApplication::processEvents();
			tab->question_editor()->setPlainText(QStringLiteral("Which file changes most?"));
			QApplication::processEvents();
			tab->ask_button()->click();
		};
		const auto last = [tab] { return tab->turn_count() == 0U ? nullptr : tab->turn_fix(tab->turn_count() - 1U); };
		// The card's Fix row scrolled into view, a little above its top.
		const auto reveal = [tab](QWidget* aBox) {
			auto* const scroll = tab->findChild<QScrollArea*>(QStringLiteral("agentConversationScroll"));
			if (scroll != nullptr && scroll->widget() != nullptr && aBox != nullptr) {
				scroll->verticalScrollBar()->setValue(std::max(0, aBox->mapTo(scroll->widget(), QPoint{ 0, 0 }).y() - 96));
				QApplication::processEvents();
			}
		};
		const auto idle = [tab] { return tab->turn_count() > 0U && tab->state() != bpr::qt::agent_tab_state::working && tab->turn_outcome(tab->turn_count() - 1U).has_value(); };
		// Steps 0-5: Team Claude, then Antigravity launcher, on Edit agent.
		const auto testOf = [&](const QString& aAgent, const QString& aName, const bool aFind) -> bool {
			const auto base = aAgent == QStringLiteral("Fixture agent (Team Claude)") ? 0 : 10;
			if (aStep == base) {
				if (waited(aAgent == QStringLiteral("Fixture agent (Team Claude)") ? 3000 : 500) && agents->stop_check_button()->isHidden()) {
					edit(aAgent);
					next();
				}
				return false;
			}
			auto* const shown = dialog();
			if (aStep == base + 1 && shown != nullptr) {
				shown->show_launch_options(true);
				shown->test_button()->click();
				next();
				return false;
			}
			if (aStep == base + 2 && shown != nullptr && shown->test_window() != nullptr && shown->test_window()->isVisible() && shown->test_button()->text() == QStringLiteral("Test this agent")) {
				save(shown->test_window(), aName + QStringLiteral("-test"));
				if (aFind && shown->find_button()->isVisible()) {
					shown->find_button()->click();
				}
				next();
				return false;
			}
			if (aStep == base + 3 && shown != nullptr && (!aFind || !shown->find_button()->isVisible())) {
				if (aFind) {
					save(shown->test_window(), aName + QStringLiteral("-find"));
				}
				shown->test_window()->close();
				shown->reject();
				aStep  = base + 10;
				aSince = automated_clock::now();
				return true;
			}
			return false;
		};
		if (aStep < 10) {
			static_cast<void>(testOf(QStringLiteral("Fixture agent (Team Claude)"), QStringLiteral("team-claude"), true));
			return false;
		}
		if (aStep < 20) {
			static_cast<void>(testOf(QStringLiteral("Fixture agent (Antigravity launcher)"), QStringLiteral("antigravity"), true));
			return false;
		}
		// Steps 20-: a question to each launcher on the Agent tab.
		const auto cardOf = [&](const int aBase, const QString& aAgent, const QString& aName) {
			if (aStep == aBase && waited(500) && dialog() == nullptr) {
				aWindow.settings()->close();
				aWindow.open_agent_question();
				next();
			} else if (aStep == aBase + 1 && aWindow.agent_panel()->profile_selector()->findText(aAgent) >= 0 && waited(1000)) {
				ask(aAgent);
				next();
			} else if (aStep == aBase + 2) {
				// A send before the window lent the session its authority is
				// refused; it is sent again.
				if (tab->state() == bpr::qt::agent_tab_state::working || tab->turn_count() > aTurns) {
					next();
				} else if (waited(2000)) {
					ask(aAgent);
					aSince = automated_clock::now();
				}
			} else if (aStep == aBase + 3 && idle() && last() != nullptr && last()->findChild<QPushButton*>(QStringLiteral("agentTurnTryFix")) != nullptr
					   && last()->findChild<QPushButton*>(QStringLiteral("agentTurnTryFix"))->isEnabled()) {
				reveal(last());
				save(&aWindow, aName + QStringLiteral("-fix"));
				last()->findChild<QPushButton*>(QStringLiteral("agentTurnTryFix"))->click();
				next();
			} else if (aStep == aBase + 4 && waited(1500) && idle() && last() != nullptr && last()->findChild<QPushButton*>(QStringLiteral("agentTurnKeepFix")) != nullptr) {
				reveal(last());
				save(&aWindow, aName + QStringLiteral("-keep"));
				aStep  = aBase + 10;
				aSince = automated_clock::now();
			}
		};
		if (aStep < 30) {
			cardOf(20, QStringLiteral("Fixture agent (Work Claude)"), QStringLiteral("work-claude"));
			return false;
		}
		if (aStep < 40) {
			cardOf(30, QStringLiteral("Fixture agent (Antigravity launcher)"), QStringLiteral("antigravity"));
			return false;
		}
		return true;
	}

	void schedule_attended_launch_fix_look(bpr::app::github_application& aApplication)
	{
		auto* const timer   = new QTimer{ &aApplication.window() };
		const auto  started = automated_clock::now();
		timer->setInterval(50);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, started, step = 0, captureStep = 0, captureSince = automated_clock::now(), captureTurns = std::size_t{ 0U }, alive = aApplication.liveness()]() mutable {
			if (alive.expired()) {
				return;
			}
			auto&       window = aApplication.window();
			auto* const agents = window.agent_programs();
			const auto  finish = [timer](const QString& aLine) {
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
				timer->stop();
				timer->deleteLater();
			};
			if (automated_clock::now() - started > std::chrono::seconds{ 240 }) {
				finish(QStringLiteral("ATTENDED_LAUNCH_FIX_FAILED:timeout:step=%1:capture=%2").arg(step).arg(captureStep));
				return;
			}
			if (agents == nullptr) {
				finish(QStringLiteral("ATTENDED_LAUNCH_FIX_FAILED:surfaces"));
				return;
			}
			const auto listed = [agents](const QString& aName) {
				for (auto index = 0; index < agents->agent_list()->count(); ++index) {
					if (agents->roster_row_text(index).startsWith(aName)) {
						return true;
					}
				}
				return false;
			};
			const auto folder    = std::filesystem::path{ AttendedLaunchFixAgents };
			const auto printLate = [&folder](const char* aName) {
				auto entry      = bpr::core::agent_entry{ .Name = aName, .Protocol = bpr::core::agent_protocol::claude_stream_json, .Program = (folder / "claude").string() };
				entry.Arguments = { "--fixture-quirk", "print-first" };
				auto launch     = bpr::core::standard_launch_profile(bpr::core::launch_standard::claude_launcher);
				auto order      = bpr::core::resolved_launch_order(launch);
				std::erase(order, bpr::core::launch_part::print);
				order.insert(std::ranges::find(order, bpr::core::launch_part::settings_read), bpr::core::launch_part::print);
				launch.Order = std::move(order);
				entry.Launch = bpr::core::launch_profile_differences(std::move(launch));
				return entry;
			};
			const auto folderLate = [&folder] {
				auto entry      = bpr::core::agent_entry{ .Name = "Fixture agent (Antigravity launcher)", .Protocol = bpr::core::agent_protocol::antigravity_acp, .Program = (folder / "agy").string() };
				entry.Arguments = { "--fixture-quirk", "folder-must-follow-acp" };
				auto launch     = bpr::core::standard_launch_profile(bpr::core::launch_standard::antigravity_acp);
				launch.Order    = { bpr::core::launch_part::subcommand, bpr::core::launch_part::restrictions, bpr::core::launch_part::settings_folder, bpr::core::launch_part::review_agent };
				entry.Launch    = bpr::core::launch_profile_differences(std::move(launch));
				return entry;
			};
			const auto add = [agents](const bpr::core::agent_entry& aEntry) {
				const auto kept = agents->entry_editor();
				agents->set_editor([aEntry](const bpr::core::agent_entry&, QWidget*) { return std::optional{ aEntry }; });
				agents->add_agent(std::nullopt);
				agents->set_editor(kept);
			};
			// One agent a step, each once the one before is listed.
			const auto names = std::array{ QStringLiteral("Fixture agent (Work Claude)"), QStringLiteral("Fixture agent (Team Claude)"), QStringLiteral("Fixture agent (Antigravity launcher)") };
			if (step == 0) {
				window.settings_action()->trigger();
				window.settings()->present(bpr::qt::settings_page::agents_and_context);
				step = 1;
				return;
			}
			if (step >= 1 && step <= 3) {
				const auto& name = names.at(static_cast<std::size_t>(step - 1));
				if (!listed(name)) {
					add(step == 3 ? folderLate() : printLate(step == 1 ? "Fixture agent (Work Claude)" : "Fixture agent (Team Claude)"));
					step += 10;
					return;
				}
				step += 1;
				return;
			}
			if (step >= 11 && step <= 13) {
				if (listed(names.at(static_cast<std::size_t>(step - 11)))) {
					step -= 9;
				}
				return;
			}
			if (step == 4) {
				if (agents->check_button() != nullptr && agents->check_button()->isEnabled()) {
					agents->check_button()->click();
				}
				step = 5;
				return;
			}
			auto count = 0;
			for (const auto& name : names) {
				count += listed(name) ? 1 : 0;
			}
			// `BPR_ATTENDED_LAUNCH_FIX_CAPTURE=DIR` (the driver's launch check,
			// offscreen on a scratch profile): before the line, each surface
			// the owner is asked about is reached as they would reach it and
			// saved as an image in DIR. The owner's own launch sets nothing.
			const auto capture = qEnvironmentVariable("BPR_ATTENDED_LAUNCH_FIX_CAPTURE");
			if (!capture.isEmpty() && !attended_launch_fix_capture(window, capture, captureStep, captureSince, captureTurns)) {
				return;
			}
			finish(QStringLiteral("ATTENDED_LAUNCH_FIX_SHOWN:agents=%1%2").arg(count).arg(capture.isEmpty() ? QString{ } : QStringLiteral(":captured")));
		});
		timer->start();
	}

	// [[BPR-2198]]. `--attended-profiles-look`: once the file shows, signed
	// in on the fixture, the profile gets what Export's sections show (a
	// saved repository and a followed one) through Settings' own controls, a
	// second profile, Work, is created through the profile intent if there is
	// none, and Settings opens on Profiles. One line says when it shows. A
	// profile that already has them is left as it is; nothing runs.
	void schedule_attended_profiles_look(bpr::app::github_application& aApplication)
	{
		auto* const timer   = new QTimer{ &aApplication.window() };
		const auto  started = automated_clock::now();
		timer->setInterval(50);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, started, step = 0, alive = aApplication.liveness()]() mutable {
			if (alive.expired()) {
				return;
			}
			auto&       window   = aApplication.window();
			auto* const profiles = window.profiles_settings();
			const auto  finish   = [timer](const QString& aLine) {
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
				timer->stop();
				timer->deleteLater();
			};
			if (automated_clock::now() - started > std::chrono::seconds{ 30 }) {
				finish(QStringLiteral("ATTENDED_PROFILES_FAILED:timeout:step=%1").arg(step));
				return;
			}
			if (profiles == nullptr) {
				finish(QStringLiteral("ATTENDED_PROFILES_FAILED:surfaces"));
				return;
			}
			const auto named = [profiles](const QString& aName) {
				for (auto row = 0; row < profiles->profiles()->count(); ++row) {
					if (profiles->profiles()->item(row)->text() == aName) {
						return true;
					}
				}
				return false;
			};
			if (step == 0) {
				const auto saved = window.saved_repository_list() != nullptr ? window.saved_repository_list()->count() : 0;
				if (saved == 0 && window.saved_repository_name() != nullptr && window.add_saved_repository_action() != nullptr) {
					window.saved_repository_name()->setText(QStringLiteral("MikeMarcin/BPR-Test"));
					window.add_saved_repository_action()->trigger();
				}
				if (window.queue_rule_pattern_editor() != nullptr && window.add_queue_rule_action() != nullptr) {
					window.queue_rule_pattern_editor()->setText(QStringLiteral("octo-org/widgets"));
					window.add_queue_rule_action()->trigger();
				}
				step = 1;
				return;
			}
			if (step == 1) {
				if (profiles->profiles()->count() == 0 || !profiles->create_button()->isEnabled()) {
					return;
				}
				if (!named(QStringLiteral("Work"))) {
					window.dispatch_profile_management(bpr::application::create_bpr_profile_intent{ "Work" });
				}
				step = 2;
				return;
			}
			if (step == 2 && named(QStringLiteral("Work"))) {
				window.present_profiles_settings();
				QApplication::processEvents();
				finish(QStringLiteral("ATTENDED_PROFILES_SHOWN:profiles=%1:page=%2:share=%3")
						   .arg(profiles->profiles()->count())
						   .arg(window.settings()->current_page() == bpr::qt::settings_page::profiles ? QStringLiteral("profiles") : QStringLiteral("other"))
						   .arg(profiles->export_button()->isVisible() ? QStringLiteral("shown") : QStringLiteral("hidden")));
			}
		});
		timer->start();
	}

	// [[BPR-2017]], RFC-BPR-0107. `--attended-share-look`: once the file
	// shows, the profile is given what a person shares, through Settings' own
	// surfaces: two custom agents added through Add agent… (one asking for
	// relaxed checks, builds and its scratch folder off) and two prompts
	// edited and saved. Settings then opens on Profiles, where Import
	// Profile Settings… and Export Profile Settings… are. Nothing is run or
	// checked. A profile that already has them is left as it is.
	void schedule_attended_share_look(bpr::app::github_application& aApplication)
	{
		auto* const timer   = new QTimer{ &aApplication.window() };
		const auto  started = automated_clock::now();
		timer->setInterval(50);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, started, step = 0, alive = aApplication.liveness()]() mutable {
			if (alive.expired()) {
				return;
			}
			auto&       window = aApplication.window();
			auto* const hooks  = window.flow_editor();
			auto* const agents = window.agent_programs();
			// [[BPR-2198]]. The share buttons are on Settings › Profiles.
			auto* const share  = window.profiles_settings();
			const auto  finish = [timer](const QString& aLine) {
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
				timer->stop();
				timer->deleteLater();
			};
			if (automated_clock::now() - started > std::chrono::seconds{ 30 }) {
				finish(QStringLiteral("ATTENDED_SHARE_FAILED:timeout"));
				return;
			}
			auto* const text = hooks != nullptr ? hooks->findChild<QPlainTextEdit*>(QStringLiteral("writingHookInstructions")) : nullptr;
			auto* const save = hooks != nullptr ? hooks->findChild<QPushButton*>(QStringLiteral("writingHookSave")) : nullptr;
			if (text == nullptr || save == nullptr || agents == nullptr || share == nullptr) {
				finish(QStringLiteral("ATTENDED_SHARE_FAILED:surfaces"));
				return;
			}
			// `BPR_ATTENDED_SHARE_CHECK=recipient`: a second, fresh profile
			// imports that file, binding each custom agent to
			// `BPR_ATTENDED_CONFIGURATION_PROGRAM` through Choose program….
			const auto recipient = qEnvironmentVariable("BPR_ATTENDED_SHARE_CHECK") == QStringLiteral("recipient");
			if (recipient) {
				const auto said  = share->exchange_note()->text();
				auto*      found = static_cast<QWidget*>(nullptr);
				for (auto* const widget : QApplication::topLevelWidgets()) {
					if (widget->objectName() == QStringLiteral("agentConfigurationImport") && widget->isVisible()) {
						found = widget;
					}
				}
				if (step == 0) {
					window.settings_action()->trigger();
					window.settings()->present(bpr::qt::settings_page::profiles);
					share->import_button()->click();
					step = 1;
				} else if (step == 1 && found != nullptr) {
					auto* const importing = static_cast<bpr::qt::agent_configuration_import_dialog*>(found);
					for (std::size_t item = 0U; item < importing->preview().File.Agents.size(); ++item) {
						importing->select_agent(item);
						if (!importing->program_button()->isHidden()) {
							importing->program_button()->click();
						}
					}
					const auto choices = importing->agent_choices();
					const auto strict  = std::ranges::all_of(choices, [](const bpr::core::agent_import_choice& aChoice) { return !aChoice.AcceptRelaxedChecks && !aChoice.AcceptBuilds; });
					if (choices.size() != 2U || !strict) {
						finish(QStringLiteral("ATTENDED_SHARE_FAILED:bind:%1").arg(importing->summary()->text()));
						return;
					}
					importing->apply_button()->click();
					step = 2;
				} else if (step == 2 && said.startsWith(QStringLiteral("Imported"))) {
					if (agents->agent_list()->count() != 2) {
						return;
					}
					hooks->select_hook(bpr::core::writing_hook::feedback);
					finish(QStringLiteral("ATTENDED_SHARE_RECEIVED:agents=%1:rows=%2|%3:feedback=%4:said=%5")
							   .arg(agents->agent_list()->count())
							   .arg(agents->roster_row_text(0).replace(QLatin1Char('\n'), QStringLiteral(" / ")), agents->roster_row_text(1).replace(QLatin1Char('\n'), QStringLiteral(" / ")))
							   .arg(text->toPlainText().startsWith(QStringLiteral("Lead with the risk")) ? QStringLiteral("imported") : QStringLiteral("missing"))
							   .arg(said));
				} else if (step == 2 && !said.isEmpty() && !said.startsWith(QStringLiteral("Imported"))) {
					finish(QStringLiteral("ATTENDED_SHARE_FAILED:recipient:%1").arg(said));
				}
				return;
			}
			if (step == 0) {
				window.settings_action()->trigger();
				window.settings()->present(bpr::qt::settings_page::agents_and_context);
				if (agents->agent_list()->count() == 0) {
					auto work            = bpr::core::agent_entry{ .Name = "Work Claude", .Protocol = bpr::core::agent_protocol::claude_stream_json, .Program = "/usr/local/bin/work-claude" };
					work.Arguments       = { "--profile", "work" };
					work.Model           = "opus";
					work.Effort          = "high";
					work.StrictRunChecks = false;
					work.BuildsAndTests  = true;
					work.ScratchStarts   = false;
					auto lint            = bpr::core::agent_entry{ .Name = "Lint bot", .Protocol = bpr::core::agent_protocol::external_terminal, .Program = "/opt/tools/lint-bot" };
					lint.Arguments       = { "--fast" };
					for (const auto& entry : { work, lint }) {
						agents->set_editor([entry](const bpr::core::agent_entry&, QWidget*) { return std::optional{ entry }; });
						agents->add_agent(std::nullopt);
					}
					agents->set_editor(bpr::qt::default_agent_entry_editor());
					hooks->select_hook(bpr::core::writing_hook::outline);
					hooks->show_preview(false);
					text->setPlainText(QStringLiteral("Say what is wrong today in two sentences: who meets it and what it costs them. Name the ticket if there is one."));
					save->click();
					hooks->select_hook(bpr::core::writing_hook::enhance_writing);
					text->setPlainText(text->toPlainText() + QStringLiteral("\n\nKeep the reviewer's own voice. Never add praise they did not write."));
					save->click();
				}
				step = 1;
				return;
			}
			if (agents->agent_list()->count() < 2) {
				return;
			}
			// `BPR_ATTENDED_SHARE_CHECK=1` with `BPR_ATTENDED_CONFIGURATION_FILE`:
			// the round trip the owner makes, through the same buttons and
			// dialogs. Every prompt is exported, the shipped Review feedback is
			// improved in the file, imported back and becomes the edited prompt.
			const auto file = qEnvironmentVariable("BPR_ATTENDED_CONFIGURATION_FILE");
			if (qEnvironmentVariable("BPR_ATTENDED_SHARE_CHECK") != QStringLiteral("1") || file.isEmpty()) {
				hooks->select_hook(bpr::core::writing_hook::outline);
				window.settings()->present(bpr::qt::settings_page::profiles);
				share->import_button()->setFocus();
				finish(QStringLiteral("ATTENDED_SHARE_SHOWN:agents=%1").arg(agents->agent_list()->count()));
				return;
			}
			const auto dialog = [](const QString& aName) -> QWidget* {
				for (auto* const widget : QApplication::topLevelWidgets()) {
					if (widget->objectName() == aName && widget->isVisible()) {
						return widget;
					}
				}
				return nullptr;
			};
			const auto said     = share->exchange_note()->text();
			const auto improved = QStringLiteral("Lead with the risk, then the fix. One point per comment.");
			if (step == 1) {
				share->export_button()->click();
				step = 2;
			} else if (step == 2) {
				if (auto* const exporting = dialog(QStringLiteral("agentConfigurationExport"))) {
					exporting->findChild<QPushButton*>(QStringLiteral("agentConfigurationAllPrompts"))->click();
					exporting->findChild<QPushButton*>(QStringLiteral("agentConfigurationExportButton"))->click();
					step = 3;
				}
			} else if (step == 3 && said.startsWith(QStringLiteral("Exported"))) {
				auto in = QFile{ file };
				if (!in.open(QIODevice::ReadOnly)) {
					finish(QStringLiteral("ATTENDED_SHARE_FAILED:unwritten"));
					return;
				}
				const auto bytes = in.readAll();
				in.close();
				if (bytes.contains("/usr/local/bin") || bytes.contains("/opt/tools") || !bytes.contains("\"origin\": \"built-in\"")) {
					finish(QStringLiteral("ATTENDED_SHARE_FAILED:export-content"));
					return;
				}
				auto document = QJsonDocument::fromJson(bytes);
				auto root     = document.object();
				auto prompts  = root[QStringLiteral("prompts")].toArray();
				for (qsizetype index = 0; index < prompts.size(); ++index) {
					auto prompt = prompts[index].toObject();
					if (prompt[QStringLiteral("purpose")].toString() == QStringLiteral("review.feedback")) {
						prompt[QStringLiteral("origin")] = QStringLiteral("edited");
						prompt[QStringLiteral("text")]   = improved;
						prompts[index]                   = prompt;
					}
				}
				root[QStringLiteral("prompts")] = prompts;
				auto out                        = QFile{ file };
				if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate) || out.write(QJsonDocument{ root }.toJson()) <= 0) {
					finish(QStringLiteral("ATTENDED_SHARE_FAILED:improve"));
					return;
				}
				out.close();
				share->import_button()->click();
				step = 4;
			} else if (step == 4) {
				if (auto* const importing = dialog(QStringLiteral("agentConfigurationImport"))) {
					// The agents came back as they went (Unchanged); the one
					// improved prompt is the update, chosen as the window opens.
					auto* const preview = static_cast<bpr::qt::agent_configuration_import_dialog*>(importing);
					if (!preview->agent_choices().empty() || preview->prompt_choices().size() != 1U) {
						finish(QStringLiteral("ATTENDED_SHARE_FAILED:preview:%1").arg(preview->summary()->text()));
						return;
					}
					importing->findChild<QPushButton*>(QStringLiteral("agentConfigurationApply"))->click();
					step = 5;
				}
			} else if (step == 5 && said.startsWith(QStringLiteral("Imported"))) {
				hooks->select_hook(bpr::core::writing_hook::feedback);
				auto* const badge = hooks->findChild<QLabel*>(QStringLiteral("writingHookBadge"));
				if (text->toPlainText() != improved || badge == nullptr || badge->text() != QStringLiteral("Changed from built-in")) {
					return;
				}
				finish(QStringLiteral("ATTENDED_SHARE_CHECKED:agents=%1:said=%2").arg(agents->agent_list()->count()).arg(said));
			} else if (step == 5 && !said.startsWith(QStringLiteral("Exported"))) {
				finish(QStringLiteral("ATTENDED_SHARE_FAILED:import:%1").arg(said));
			}
		});
		timer->start();
	}

	// [[BPR-1541]]. `--attended-unknown-review-look`: on
	// conventional-comments-v1, once the file is shown, the start-a-review
	// course's `kept` path runs in the open window: a review with one comment
	// is submitted as Comment, its answer and the review list are lost, and
	// the window stays on the held review, whose page says why its status is
	// unknown. Nothing reaches GitHub; one line says where it got.
	void schedule_attended_unknown_review_look(bpr::app::github_application& aApplication)
	{
		auto* const timer = new QTimer{ &aApplication.window() };
		timer->setInterval(50);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			const auto result = bpr::app::detail::github_application_fixture_access::exercise_start_review(aApplication, bpr::app::detail::start_review_course::kept);
			if (result == bpr::app::detail::start_review_probe_result::pending) {
				return;
			}
			timer->stop();
			timer->deleteLater();
			if (result == bpr::app::detail::start_review_probe_result::passed) {
				QTextStream{ stdout } << "ATTENDED_UNKNOWN_REVIEW_SHOWN\n";
			} else {
				QTextStream{ stdout } << "ATTENDED_UNKNOWN_REVIEW_FAILED:" << QString::fromStdString(bpr::app::detail::github_application_fixture_access::start_review_diagnostic(aApplication)) << '\n';
			}
			QTextStream{ stdout }.flush();
		});
		timer->start();
	}

	// [[BPR-1590]] v002. `--attended-finish-review-look`: on
	// conventional-comments-v1, once the file shows, five real-looking
	// comments are written into a review through the drawer's own Start a
	// review and Add review comment, a summary is written, and Finish review
	// is left open for the person. Nothing reaches GitHub.
	void schedule_attended_finish_review_look(bpr::app::github_application& aApplication)
	{
		auto* const timer = new QTimer{ &aApplication.window() };
		timer->setInterval(50);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			// [[BPR-2092]]. `--attended-drafts-look`: three comments in the
			// review and two drafts left out of it, with the threads the fixture has.
			const auto drafts = QCoreApplication::arguments().contains(QStringLiteral("--attended-drafts-look"));
			const auto result = bpr::app::detail::github_application_fixture_access::exercise_start_review(aApplication, drafts ? bpr::app::detail::start_review_course::drafts_showcase : bpr::app::detail::start_review_course::showcase);
			if (result == bpr::app::detail::start_review_probe_result::pending) {
				return;
			}
			timer->stop();
			timer->deleteLater();
			if (result == bpr::app::detail::start_review_probe_result::passed) {
				// For evidence: the offscreen window's own grab, the sheet and the
				// expanded page, when a render directory is named.
				if (const auto root = qEnvironmentVariable("BPR_ATTENDED_FINISH_RENDER"); !root.isEmpty()) {
					auto& window = aApplication.window();
					if (qEnvironmentVariable("BPR_ATTENDED_FINISH_THEME") == QStringLiteral("dark")) {
						static_cast<void>(bpr::app::detail::github_application_fixture_access::apply_appearance_gesture(aApplication, bpr::core::appearance_mode::dark, 4U));
					}
					QCoreApplication::processEvents();
					static_cast<void>(window.grab().save(root + QStringLiteral("/app-sheet.png"), "PNG"));
					window.expand_review_sheet();
					QCoreApplication::processEvents();
					static_cast<void>(window.grab().save(root + QStringLiteral("/app-page.png"), "PNG"));
					window.close_review_composition();
					QCoreApplication::processEvents();
				}
				QTextStream{ stdout } << "ATTENDED_FINISH_REVIEW_SHOWN\n";
				// [[BPR-2092]] [[BPR-2093]] [[BPR-2094]]. Verification only:
				// with BPR_ATTENDED_DRAFTS_CHECK, the three surfaces agree on
				// the drafts, and Add all takes both left out into the review.
				if (QCoreApplication::arguments().contains(QStringLiteral("--attended-drafts-look")) && !qEnvironmentVariable("BPR_ATTENDED_DRAFTS_CHECK").isEmpty()) {
					auto&       window  = aApplication.window();
					const auto& saved   = window.finder()->saved_drafts();
					const auto  out     = static_cast<int>(std::ranges::count_if(saved, [](const bpr::qt::finder_saved_draft& aDraft) { return !aDraft.InReview; }));
					const auto  model   = window.overview_page()->file_model();
					const auto  counted = model->drafts_at(model->index_for_path(QStringLiteral("src/engine/renderer.cpp")));
					auto* const editor  = window.review_submission_editor_view();
					QTextStream{ stdout } << "ATTENDED_DRAFTS_THREADS:" << saved.size() << ',' << out << '\n'
										  << "ATTENDED_DRAFTS_OVERVIEW:" << (counted ? counted->InReview : 0U) << ',' << (counted ? counted->NotInReview : 0U) << '\n'
										  << "ATTENDED_DRAFTS_OUTSIDE:" << editor->outside_rows().size() << '\n';
					editor->outside_add_all()->click();
					auto* const poll = new QTimer{ &window };
					poll->setInterval(50);
					QObject::connect(poll, &QTimer::timeout, poll, [poll, editor, ticks = 0]() mutable {
						if (editor->pending_rows().size() == 5 && editor->outside_rows().isEmpty()) {
							QTextStream{ stdout } << "ATTENDED_DRAFTS_ADDED:5\n";
						} else if (++ticks < 200) {
							return;
						} else {
							QTextStream{ stdout } << "ATTENDED_DRAFTS_ADD_FAILED:" << editor->pending_rows().size() << ',' << editor->outside_rows().size() << '\n';
						}
						QTextStream{ stdout }.flush();
						poll->stop();
						poll->deleteLater();
					});
					poll->start();
				}
			} else {
				QTextStream{ stdout } << "ATTENDED_FINISH_REVIEW_FAILED:" << QString::fromStdString(bpr::app::detail::github_application_fixture_access::start_review_diagnostic(aApplication)) << '\n';
			}
			QTextStream{ stdout }.flush();
		});
		timer->start();
	}

	/// RFC-BPR-0108. After the pull request is shown, Home's Prepare Pull
	/// Request… opens the named worktree, as a person choosing it would, and
	/// says when its proposed diff is shown.
	/// \brief The author look's worktree, copied where Git may write: a frozen
	/// root is read-only, and staging, committing and pushing write the
	/// worktree's index and its local "GitHub". The copy's configuration names
	/// its own copy of that repository. Nothing outside the copy changes.
	auto writable_author_look(const std::string& aWorktree) -> std::string
	{
		const auto worktree = QFileInfo{ QString::fromStdString(aWorktree) };
		const auto source   = worktree.absoluteDir().absolutePath();
		const auto target   = QDir{ QDir::tempPath() }.filePath(QStringLiteral("bpr-local-draft-look-%1").arg(QCoreApplication::applicationPid()));
		QDir{ target }.removeRecursively();
		auto entries = QDirIterator{ source, QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot | QDir::System, QDirIterator::Subdirectories };
		QDir{ }.mkpath(target);
		while (entries.hasNext()) {
			const auto path     = entries.next();
			const auto info     = entries.fileInfo();
			const auto relative = QDir{ source }.relativeFilePath(path);
			const auto copy     = QDir{ target }.filePath(relative);
			if (info.isDir() && !info.isSymLink()) {
				QDir{ }.mkpath(copy);
			} else if (info.isFile()) {
				QDir{ }.mkpath(QFileInfo{ copy }.absolutePath());
				QFile::copy(path, copy);
				QFile::setPermissions(copy, QFile::permissions(copy) | QFileDevice::WriteOwner);
			}
		}
		// The worktree's configuration names its local "GitHub" by path.
		for (const auto& config : { QDir{ target }.filePath(worktree.fileName() + QStringLiteral("/.git/config")) }) {
			auto file = QFile{ config };
			if (file.open(QIODevice::ReadOnly)) {
				auto text = QString::fromUtf8(file.readAll());
				file.close();
				text.replace(source, target);
				if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
					file.write(text.toUtf8());
				}
			}
		}
		return QDir{ target }.filePath(worktree.fileName()).toStdString();
	}

	void schedule_attended_local_draft_look(bpr::app::github_application& aApplication)
	{
		if (AttendedLocalDraftAuthor || AttendedLocalDraftCheck) {
			AttendedLocalDraftPath = writable_author_look(AttendedLocalDraftPath);
		}
		auto* const timer = new QTimer{ &aApplication.window() };
		timer->setInterval(50);
		const auto ticks = std::make_shared<int>(0);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, ticks, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			auto&      window = aApplication.window();
			const auto finish = [timer](const QString& aLine) {
				timer->stop();
				timer->deleteLater();
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
			};
			if (*ticks == 0) {
				aApplication.open_local_draft(AttendedLocalDraftPath);
			}
			if (++*ticks > 1'200) {
				finish(QStringLiteral("ATTENDED_LOCAL_DRAFT_FAILED:timeout"));
				return;
			}
			auto* const page = window.local_draft();
			if (window.showing_local_draft() && page != nullptr && page->projection().Draft && page->projection().File
				&& page->projection().File->Status == bpr::application::review_material_status::available) {
				if (AttendedLocalDraftTour) {
					timer->stop();
					timer->deleteLater();
					prepare_attended_local_draft_tour(aApplication, new QTimer{ &window });
					return;
				}
				// RFC-BPR-0120: once the Fixture agent is set up, the checks.
				if (AttendedLocalDraftCheck) {
					if (*ticks < 600 && !aApplication.fixture_agent_ready_for_look()) {
						return;
					}
					timer->stop();
					timer->deleteLater();
					prepare_attended_local_draft_check(aApplication, new QTimer{ &window });
					return;
				}
				if (!AttendedLocalDraftWorkflow.empty()) {
					// RFC-BPR-0112: imported once, then selected on the draft; nothing runs.
					static auto imported = false;
					if (!imported) {
						// [[BPR-2196]]. The look's agent action asks the Fixture
						// agent, which a tests-on session adds by itself: wait for it.
						if (*ticks < 600 && !aApplication.fixture_agent_ready_for_look()) {
							return;
						}
						imported = true;
						if (!aApplication.import_workflow_for_look(AttendedLocalDraftWorkflow)) {
							finish(QStringLiteral("ATTENDED_LOCAL_DRAFT_FAILED:workflow-import"));
						}
						return;
					}
					if (!aApplication.select_workflow_for_look()) {
						return;
					}
					finish(QStringLiteral("ATTENDED_LOCAL_DRAFT_WORKFLOW_SHOWN:%1:actions=%2")
							   .arg(QString::fromStdString(AttendedLocalDraftPath))
							   .arg(page->projection().Workflow.Actions.size()));
					// [[BPR-2204]]. With `--attended-profiles-look` the same
					// look goes on to the Profiles look's steps: a saved and
					// a followed repository, a second profile, Work, and
					// Settings open on Profiles, where Import and Export are.
					if (QCoreApplication::arguments().contains(QStringLiteral("--attended-profiles-look"))) {
						schedule_attended_profiles_look(aApplication);
					}
					return;
				}
				if (AttendedLocalDraftAuthor) {
					// Once: associate if asked, then Check Again as the author would.
					static auto stage = 0;
					if (stage == 0 && AttendedLocalDraftPullRequest != 0U) {
						stage = 1;
						aApplication.associate_local_draft_for_look(AttendedLocalDraftPullRequest);
						return;
					}
					if (stage < 2) {
						// Check Again once the first read has settled, as the author would.
						if (page->local_projection().Active && page->local_projection().Observed
							&& page->local_projection().Running == bpr::application::local_changes_operation::none) {
							stage = 2;
							page->local_changes()->push_button()->click();
						}
						return;
					}
					const auto& local = page->local_projection();
					if (*ticks % 40 == 0) {
						QTextStream{ stdout } << "ATTENDED_LOCAL_DRAFT_PROGRESS:active=" << local.Active << " observed=" << local.Observed << " hosted=" << local.Hosted.Observed
											  << " running=" << QString::fromUtf8(bpr::application::name(local.Running).data()) << " failure="
											  << (local.Failure ? QString::fromStdString(local.Failure->Message).left(200) : QString{ }) << '\n';
						QTextStream{ stdout }.flush();
					}
					if (local.Running != bpr::application::local_changes_operation::none || (!local.Hosted.Observed && !local.Failure)) {
						return;
					}
					// [[BPR-2672]]. The Edit view's look: the file opens in the
					// Edit view as it is on disk, for its line numbers, Find and
					// Find and Replace. Nothing is typed, found or written.
					if (!AttendedLocalDraftEdit.empty()) {
						if (stage == 2) {
							stage = 3;
							static_cast<void>(window.open_local_file(QString::fromStdString(AttendedLocalDraftEdit)));
							if (auto* const edit = window.review_view_picker() != nullptr ? window.review_view_picker()->segment(bpr::qt::review_view::edit) : nullptr; edit != nullptr) {
								edit->click();
							}
							return;
						}
						if (page->edit_path() != AttendedLocalDraftEdit || page->edit_document().empty() || !page->edit_page()->isVisibleTo(&window)) {
							return;
						}
						finish(QStringLiteral("ATTENDED_LOCAL_DRAFT_EDIT_SHOWN:%1:%2").arg(QString::fromStdString(AttendedLocalDraftPath), QString::fromStdString(AttendedLocalDraftEdit)));
						return;
					}
					// RFC-BPR-0113 AC07. The changed-on-disk look: the file
					// opens in the Edit view, then changes on disk behind it,
					// as another editor's save would. The owner's edit and
					// Save then meet Changed on disk and Reload.
					if (const auto changing = qEnvironmentVariable("BPR_ATTENDED_LOCAL_DRAFT_CHANGE_ON_DISK"); !changing.isEmpty()) {
						if (stage == 2) {
							stage = 3;
							static_cast<void>(window.open_local_file(changing));
							if (auto* const edit = window.review_view_picker() != nullptr ? window.review_view_picker()->segment(bpr::qt::review_view::edit) : nullptr; edit != nullptr) {
								edit->click();
							}
							return;
						}
						if (stage == 3) {
							if (page->edit_path() != changing.toStdString()) {
								return;
							}
							stage     = 4;
							auto file = QFile{ QDir{ QString::fromStdString(AttendedLocalDraftPath) }.filePath(changing) };
							if (!file.open(QIODevice::Append)) {
								finish(QStringLiteral("ATTENDED_LOCAL_DRAFT_FAILED:change-on-disk"));
								return;
							}
							file.write("\nChanged on disk by another editor.\n");
							file.close();
							finish(QStringLiteral("ATTENDED_LOCAL_DRAFT_CHANGED_ON_DISK:%1:%2").arg(QString::fromStdString(AttendedLocalDraftPath), changing));
							return;
						}
					}
					finish(QStringLiteral("ATTENDED_LOCAL_DRAFT_AUTHOR_SHOWN:%1:%2").arg(QString::fromStdString(AttendedLocalDraftPath), page->local_changes()->push_state()->text()));
					return;
				}
				finish(QStringLiteral("ATTENDED_LOCAL_DRAFT_SHOWN:%1").arg(QString::fromStdString(AttendedLocalDraftPath)));
			}
		});
		timer->start();
	}

	/// RFC-BPR-0120 ([[BPR-2189]]). Through the Tour panel's whole-change
	/// conversation, as an author would, with the Fixture agent: a plan with
	/// no words, Allow build and run tests, Run (it passes); a new candidate
	/// captured; a plan for the failing case, Run (it fails); and a third
	/// plan left for Run or Discard. The look then shows a plan card, a
	/// passing report on an older candidate with Run again, and a failing one.
	void prepare_attended_local_draft_check(bpr::app::github_application& aApplication, QTimer* const aTimer)
	{
		aTimer->setInterval(50);
		const auto stage = std::make_shared<int>(0);
		const auto ticks = std::make_shared<int>(0);
		aApplication.answer_build_question_for_look(true);
		QObject::connect(aTimer, &QTimer::timeout, aTimer, [&aApplication, aTimer, stage, ticks, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			const auto finish = [aTimer](const QString& aLine) {
				aTimer->stop();
				aTimer->deleteLater();
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
			};
			if (++*ticks > 2'400) {
				finish(QStringLiteral("ATTENDED_LOCAL_DRAFT_FAILED:check-%1").arg(*stage));
				return;
			}
			auto&       window = aApplication.window();
			auto* const page   = window.local_draft();
			if (page == nullptr || !page->projection().Draft || page->projection().Busy || page->projection().Asking) {
				return;
			}
			auto* const tour  = window.tour_editor();
			auto* const chat  = tour->side_chat();
			const auto& view  = page->projection();
			const auto  cards = [chat](const char* aName) { return chat->findChildren<QWidget*>(QString::fromLatin1(aName)); };
			const auto  press = [chat](const char* aCard, const char* aButton) {
				const auto found = chat->findChildren<QWidget*>(QString::fromLatin1(aCard));
				if (found.isEmpty()) {
					return false;
				}
				auto* const button = found.back()->findChild<QAbstractButton*>(QString::fromLatin1(aButton));
				if (button == nullptr || !button->isEnabled()) {
					return false;
				}
				button->click();
				return true;
			};
			const auto plan = [chat](const QString& aWords) {
				auto* const button = chat->findChild<QPushButton*>(QStringLiteral("tourChatPlanCheck"));
				if (button == nullptr || !button->isVisible() || !button->isEnabled()) {
					return false;
				}
				chat->composer()->setPlainText(aWords);
				button->click();
				return true;
			};
			switch (*stage) {
			case 0:
				window.choose_modality(bpr::qt::review_modality::review, bpr::core::workbench_modality_entry::choose);
				window.tray_tabs()->setCurrentIndex(1);
				tour->open_side_chat(bpr::core::tour_thread{ });
				*stage = 1;
				return;
			case 1:
				if (plan({ })) {
					*stage = 2;
				}
				return;
			case 2:
				if (cards("localCheckPlanCard").size() == 1 && press("localCheckPlanCard", "localCheckBuilds")) {
					*stage = 3;
				}
				return;
			case 3:
				if (press("localCheckPlanCard", "localCheckRun")) {
					*stage = 4;
				}
				return;
			case 4:
				// A new candidate: the author edits on while the report is read.
				if (cards("localCheckReportCard").size() == 1) {
					auto file = QFile{ QDir{ QString::fromStdString(AttendedLocalDraftPath) }.filePath(QStringLiteral("src/search.cpp")) };
					if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
						file.write("int search(const char* aText)\n{\n\treturn aText == nullptr || aText[0] == 0 ? 0 : 1;\n}\n");
					}
					file.close();
					aApplication.refresh_local_draft_for_look();
					*stage = 5;
				}
				return;
			case 5:
				// A working edit joins a candidate only once it is included, as
				// the author would tick it, and the draft is refreshed.
				if (bpr::core::latest_candidate(*view.Draft)->Ordinal < 2U) {
					for (int row = 0; row < page->working()->count(); ++row) {
						if (auto* const item = page->working()->item(row); item->text() == QStringLiteral("src/search.cpp") && item->checkState() != Qt::Checked) {
							item->setCheckState(Qt::Checked);
							return;
						}
					}
					if (view.RefreshOffered) {
						aApplication.refresh_local_draft_for_look();
					}
					return;
				}
				if (plan(QStringLiteral("run the failing search case"))) {
					*stage = 6;
				}
				return;
			case 6:
				if (cards("localCheckPlanCard").size() == 2 && press("localCheckPlanCard", "localCheckRun")) {
					*stage = 7;
				}
				return;
			case 7:
				if (cards("localCheckReportCard").size() == 2 && plan(QStringLiteral("check it still builds and the search tests pass"))) {
					*stage = 8;
				}
				return;
			case 8:
				if (cards("localCheckPlanCard").size() == 3) {
					// The person sees the real question from here on.
					aApplication.answer_build_question_for_look(std::nullopt);
					finish(QStringLiteral("ATTENDED_LOCAL_DRAFT_CHECK_SHOWN:%1:plans=%2:reports=%3")
							   .arg(QString::fromStdString(AttendedLocalDraftPath))
							   .arg(cards("localCheckPlanCard").size())
							   .arg(cards("localCheckReportCard").size()));
				}
				return;
			default: return;
			}
		});
		aTimer->start();
	}

	/// RFC-BPR-0110 as amended (owner: "stick with the PR view and just
	/// augment it"). Through the pull request window's own surfaces, as an
	/// author would: include the working README, refresh, write the
	/// description in Overview, add a stop on src/search.cpp and accept it with Save, add one on
	/// the README left to accept, and ask the scripted agent in the side chat.
	void prepare_attended_local_draft_tour(bpr::app::github_application& aApplication, QTimer* const aTimer)
	{
		aTimer->setInterval(50);
		const auto stage = std::make_shared<int>(0);
		const auto ticks = std::make_shared<int>(0);
		aApplication.script_local_draft_agent_for_look();
		QObject::connect(aTimer, &QTimer::timeout, aTimer, [&aApplication, aTimer, stage, ticks, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			const auto finish = [aTimer](const QString& aLine) {
				aTimer->stop();
				aTimer->deleteLater();
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
			};
			if (++*ticks > 2'400) {
				finish(QStringLiteral("ATTENDED_LOCAL_DRAFT_FAILED:tour-%1").arg(*stage));
				return;
			}
			auto* const page = aApplication.window().local_draft();
			if (page == nullptr || !page->projection().Draft || page->projection().Busy) {
				return;
			}
			const auto& view  = page->projection();
			const auto& prep  = view.Draft->Preparation;
			const auto  shown = [&](const char* aPath) {
				return view.File && view.File->Path == aPath && view.File->Status == bpr::application::review_material_status::available;
			};
			auto&       window = aApplication.window();
			auto* const tour   = window.tour_editor();
			const auto  open   = [&](const char* aPath) { static_cast<void>(window.open_local_file(QString::fromLatin1(aPath))); };
			// The lines selected in the window's own comparison, as a person drags them.
			const auto select = [&](const std::uint32_t aFirst, const std::uint32_t aLast) { page->reveal(view.File->Path, aFirst, aLast); };
			switch (*stage) {
			case 0:
				for (int row = 0; row < page->working()->count(); ++row) {
					if (page->working()->item(row)->text() == QStringLiteral("README.md")) {
						page->working()->item(row)->setCheckState(Qt::Checked);
					}
				}
				*stage = 1;
				return;
			case 1:
				if (view.RefreshOffered) {
					page->refresh_button()->click();
				}
				*stage = 2;
				return;
			case 2: {
				if (view.Draft->Candidates.size() < 2U) {
					return;
				}
				// The description, in Overview's own editor.
				window.choose_modality(bpr::qt::review_modality::overview);
				auto* const overview = window.overview_page();
				if (!overview->description_editing() && !overview->begin_description_edit()) {
					return;
				}
				overview->description_editor()->setPlainText(QStringLiteral(
					"## Problem\n\nAn empty query made `search()` read the byte after the string.\n\n## Solution\n\n`search()` checks for the empty query first; `engine()` calls it.\n\n## Testing\n\n- [x] search_tests on macOS\n- [ ] Linux not run\n"));
				overview->description_save_button()->click();
				*stage = 3;
				return;
			}
			case 3:
				if (prep.Description.Body.empty()) {
					return;
				}
				window.choose_modality(bpr::qt::review_modality::review);
				window.tray_tabs()->setCurrentIndex(1);
				*stage = 5;
				return;
			case 5:
				open("src/search.cpp");
				if (shown("src/search.cpp")) {
					select(1U, 4U);
					tour->show_stops();
					tour->trigger(bpr::qt::tour_editor_action::add_stop);
					*stage = 6;
				}
				return;
			case 6:
				if (prep.Tour.Stops.size() != 1U) {
					return;
				}
				tour->go_to_stop(bpr::core::tour_stop_id{ prep.Tour.Stops[0].Id });
				tour->begin_stop_edit();
				tour->stop_title()->setPlainText(QStringLiteral("The empty query returns first"));
				tour->stop_body()->setPlainText(QStringLiteral("An empty string returns 0 before anything reads `aText[0]`'s successor. This is the fix."));
				*stage = 7;
				return;
			case 7:
				if (prep.Tour.Stops[0].Text.empty()) {
					return;
				}
				tour->save_stop_edit();
				*stage = 8;
				return;
			case 8:
				open("README.md");
				if (shown("README.md")) {
					select(3U, 3U);
					tour->trigger(bpr::qt::tour_editor_action::add_stop);
					*stage = 9;
				}
				return;
			case 9:
				if (prep.Tour.Stops.size() != 2U) {
					return;
				}
				tour->go_to_stop(bpr::core::tour_stop_id{ prep.Tour.Stops[1].Id });
				tour->begin_stop_edit();
				tour->stop_title()->setPlainText(QStringLiteral("The README says so"));
				tour->stop_body()->setPlainText(QStringLiteral("The README's search section now says an empty query finds nothing."));
				*stage = 10;
				return;
			case 10:
				if (prep.Tour.Stops[1].Text.empty()) {
					return;
				}
				tour->finish_stop_edit();
				// The look's agent is scripted; no agent is set up in its fresh home.
				tour->set_agent_readiness(bpr::qt::agent_setup_readiness::ready);
				tour->open_side_chat(bpr::core::tour_thread{ });
				tour->side_chat()->composer()->setPlainText(QStringLiteral("Is the empty query the only case that reads past the string?"));
				tour->side_chat()->send_button()->click();
				*stage = 11;
				return;
			default:
				if (prep.Conversations.empty() || prep.Conversations.back().Turns.size() < 2U) {
					return;
				}
				window.tray_tabs()->setCurrentIndex(1);
				tour->go_to_stop(bpr::core::tour_stop_id{ prep.Tour.Stops[1].Id });
				finish(QStringLiteral("ATTENDED_LOCAL_DRAFT_TOUR_SHOWN:%1").arg(QString::fromStdString(AttendedLocalDraftPath)));
				return;
			}
		});
		aTimer->start();
	}

	// RFC-BPR-0127 ([[BPR-2158]]). `--attended-local-comments-look`: on the
	// first line of the open file that has a published thread, N and Save
	// write a Local comment through the drawer's composer; then two Local
	// replies are seeded in that thread and the second is made a draft reply
	// through Make draft. The thread is opened and the window left to the
	// person: Published, Local and Draft on one line. Nothing reaches GitHub.
	void schedule_attended_local_comments_look(bpr::app::github_application& aApplication)
	{
		enum class phase : std::uint8_t {
			drawer,
			thread,
			compose,
			saved,
			replies,
			shown,
		};
		struct look_state
		{
			phase                Phase = phase::drawer;
			std::string          Thread;
			bpr::core::diff_side Side              = bpr::core::diff_side::right;
			std::uint32_t        Line              = 0U;
			int                  Ticks             = 0;
			bool                 SeededFile        = false;
			bool                 SeededPullRequest = false;
		};
		auto* const timer = new QTimer{ &aApplication.window() };
		timer->setInterval(50);
		const auto state = std::make_shared<look_state>();
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, state, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			auto&       window = aApplication.window();
			auto* const cards  = window.conversation_panel()->cards();
			const auto  done   = [timer](const QString& aLine) {
				timer->stop();
				timer->deleteLater();
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
			};
			if (++state->Ticks > 2'400) {
				done(QStringLiteral("ATTENDED_LOCAL_COMMENTS_FAILED:timeout:%1:%2:local=%3:writing=%4").arg(static_cast<int>(state->Phase)).arg(window.statusBar()->currentMessage()).arg(window.composing_local()).arg(cards->writing_draft()));
				return;
			}
			const auto& shown = cards->cards();
			switch (state->Phase) {
			case phase::drawer:
				if (window.conversations_drawer()->state() != bpr::core::workbench_drawer_state::expanded) {
					window.conversations_drawer_toggle_action()->trigger();
					return;
				}
				if (window.tray_tabs()->currentIndex() != 0) {
					window.tray_tabs()->setCurrentIndex(0);
					return;
				}
				state->Phase = phase::thread;
				return;
			case phase::thread: {
				const auto found = std::ranges::find_if(shown, [](const bpr::qt::thread_card& aCard) {
					return aCard.Id.starts_with("review-thread:") && aCard.Line.has_value() && *aCard.Line > 0U && !aCard.Outdated && aCard.Side == bpr::core::diff_side::right && !aCard.Resolved;
				});
				if (found == shown.end()) {
					return;
				}
				state->Thread = found->Id;
				state->Side   = *found->Side;
				state->Line   = *found->Line;
				state->Phase  = phase::compose;
				return;
			}
			case phase::compose: {
				const auto& chosen = window.comparison_surface()->selection();
				if (!chosen || chosen->PreferredLine.Line != state->Line - 1U || chosen->PreferredLine.Side != state->Side) {
					static_cast<void>(window.comparison_surface()->select_conversation_line(state->Side, state->Line - 1U));
					return;
				}
				if (!cards->writing_draft()) {
					window.local_comment_action()->trigger();
					return;
				}
				auto* const editor = cards->draft_editor();
				if (editor == nullptr || !window.composing_local()) {
					return;
				}
				editor->setPlainText(QStringLiteral("Height is not clamped here. Re-check once the swap chain change lands."));
				QCoreApplication::processEvents();
				auto* const save = cards->open_card() != nullptr ? cards->open_card()->findChild<QAbstractButton*>(QStringLiteral("threadSaveLocal")) : nullptr;
				if (save == nullptr || !save->isVisible()) {
					return;
				}
				save->click();
				QTextStream{ stdout } << "ATTENDED_LOCAL_COMMENTS_SAVE_PRESSED:" << window.statusBar()->currentMessage() << '\n';
				state->Phase = phase::saved;
				return;
			}
			case phase::saved: {
				const auto local = std::ranges::any_of(shown, [&](const bpr::qt::thread_card& aCard) { return aCard.Local && aCard.Line == std::optional{ state->Line }; });
				if (!local) {
					return;
				}
				const auto* const result = window.comparison_surface()->current_result().get();
				if (result == nullptr) {
					return;
				}
				const auto line = bpr::core::source_line_ref{ .Comparison = result->Alignment.Digest, .Side = state->Side, .Line = state->Line - 1U };
				if (!bpr::app::detail::github_application_fixture_access::seed_local_replies_for_look(aApplication, state->Thread.substr(std::string_view{ "review-thread:" }.size()), line)) {
					done(QStringLiteral("ATTENDED_LOCAL_COMMENTS_FAILED:seed"));
					return;
				}
				state->Phase = phase::replies;
				return;
			}
			case phase::replies: {
				const auto thread = std::ranges::find(shown, state->Thread, &bpr::qt::thread_card::Id);
				if (thread == shown.end() || thread->LocalReplies < 1U || !thread->UnsentReply.has_value()) {
					return;
				}
				// BPR-2158, second look: a Local comment on the whole file and
				// one on the pull request, as a migrated note leaves them, so
				// the This file chip and the pull request link's count show.
				const auto& locals = cards->local_comments();
				const auto  placed = [&locals](const bpr::qt::local_comment_place aPlace) { return std::ranges::any_of(locals, [aPlace](const bpr::qt::local_comment_card& aCard) { return aCard.Place == aPlace; }); };
				if (!placed(bpr::qt::local_comment_place::whole_file)) {
					if (!state->SeededFile) {
						state->SeededFile = bpr::app::detail::github_application_fixture_access::seed_local_comment(aApplication, "Whole file: the frame pool's lifetime is not documented anywhere. Ask before approving.", true);
					}
					return;
				}
				if (!placed(bpr::qt::local_comment_place::pull_request)) {
					if (!state->SeededPullRequest) {
						state->SeededPullRequest = bpr::app::detail::github_application_fixture_access::seed_local_comment(aApplication, "Before approving: run the soak test with the retry budget at 1.", false);
					}
					return;
				}
				cards->open_thread(state->Thread);
				QCoreApplication::processEvents();
				const auto marks = cards->line_marks(state->Side);
				const auto mark  = std::ranges::find(marks, state->Line - 1U, &bpr::qt::thread_line_mark::Line);
				QTextStream{ stdout } << "ATTENDED_LOCAL_COMMENTS_MARK:" << (mark != marks.end() ? mark->Description : QStringLiteral("none")) << '\n';
				if (const auto root = qEnvironmentVariable("BPR_ATTENDED_LOCAL_RENDER"); !root.isEmpty()) {
					if (qEnvironmentVariable("BPR_ATTENDED_LOCAL_THEME") == QStringLiteral("dark")) {
						static_cast<void>(bpr::app::detail::github_application_fixture_access::apply_appearance_gesture(aApplication, bpr::core::appearance_mode::dark, 4U));
						QCoreApplication::processEvents();
					}
					static_cast<void>(window.grab().save(root + QStringLiteral("/app-local-comments.png"), "PNG"));
				}
				state->Phase = phase::shown;
				done(QStringLiteral("ATTENDED_LOCAL_COMMENTS_SHOWN:%1").arg(state->Line));
				return;
			}
			case phase::shown:
				return;
			}
		});
		timer->start();
	}

	// BPR-1603: only local fixture gestures. The person sees the same draft
	// they can write; no Send gesture is made by this attended course.
	void schedule_attended_conversation_look(bpr::app::github_application& aApplication)
	{
		auto* const timer = new QTimer{ &aApplication.window() };
		timer->setInterval(60);
		const auto step  = std::make_shared<int>(0);
		const auto ticks = std::make_shared<int>(0);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, step, ticks, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			auto&       window = aApplication.window();
			auto* const cards  = window.conversation_panel()->cards();
			if (++*ticks > 3000) {
				timer->stop();
				timer->deleteLater();
				QTextStream{ stdout } << "ATTENDED_CONVERSATION_FAILED:step=" << *step << '\n';
				return;
			}
			const auto              render = [](bpr::qt::workbench_window& aWindow, const QString& aName) {const auto root=qEnvironmentVariable("BPR_ATTENDED_CONVERSATION_RENDER");if(!root.isEmpty()){QCoreApplication::processEvents();static_cast<void>(aWindow.grab().save(root+QLatin1Char{'/'}+aName,"PNG"));} };
			static const std::array ids    = { std::string{ "review:pr-chip-review-one" }, std::string{ "issue-comment:pr-chip-author" }, std::string{ "issue-comment:pr-chip-perf" } };
			if (*step == 0) {
				window.choose_modality(bpr::qt::review_modality::review);
				window.tray_tabs()->setCurrentIndex(0);
				if (!window.conversations_drawer_toggle_action()->isChecked()) {
					window.conversations_drawer_toggle_action()->trigger();
				}
				if (!cards->pull_request_comments_chip()->isVisible()) {
					return;
				}
				static_cast<void>(bpr::app::detail::github_application_fixture_access::apply_appearance_gesture(aApplication, qEnvironmentVariable("BPR_ATTENDED_CONVERSATION_THEME") == QStringLiteral("dark") ? bpr::core::appearance_mode::dark : bpr::core::appearance_mode::light, 4U));
				cards->show_pull_request_comments(true);
				cards->open_thread(ids[0]);
				++*step;
				return;
			}
			if (*step <= 3) {
				const auto& unread = cards->unread_conversations_in_navigation_order();
				if (std::ranges::find(unread, ids[static_cast<std::size_t>(*step - 1)]) != unread.end()) {
					return;
				}
				if (*step < 3) {
					cards->open_thread(ids[static_cast<std::size_t>(*step)]);
					++*step;
					return;
				}
				cards->show_pull_request_comments(false);
				render(window, QStringLiteral("app-comments-edge.png"));
				cards->show_pull_request_comments(true);
				cards->open_thread("issue-comment:pr-chip-reply");
				++*step;
				return;
			}
			if (*step == 4) {
				auto* const card  = cards->open_card();
				auto* const reply = card ? card->findChild<QAbstractButton*>(QStringLiteral("threadReplyField")) : nullptr;
				if (!reply) {
					return;
				}
				reply->click();
				++*step;
				return;
			}
			if (*step == 5) {
				auto* const editor = cards->reply_editor();
				if (!editor || editor->isReadOnly()) {
					return;
				}
				editor->setPlainText(QStringLiteral("I'll add the skipped-frame counter and include it in the soak-run output."));
				++*step;
				return;
			}
			auto* const status = cards->open_card()->findChild<QLabel*>(QStringLiteral("threadReplyStatus"));
			if (!status || !status->text().startsWith(QStringLiteral("Saved locally"))) {
				return;
			}
			render(window, QStringLiteral("app-comments-list.png"));
			timer->stop();
			timer->deleteLater();
			QTextStream{ stdout } << "ATTENDED_CONVERSATION_SHOWN\n";
			QTextStream{ stdout }.flush();
		});
		timer->start();
	}

	// [[BPR-1881]]. After `--attended-tour-authoring` opens the tour, the
	// look waits for the agent setup to say whether it has finished, and
	// draws the Tour tab. A person's session finds their own agents and has
	// chosen none, so it ends on the call to action
	// (ATTENDED_TOUR_SETUP_CALL_SHOWN). With BPR_ATTENDED_TOUR_AGENT_PATH the
	// setup finds only the `claude` there and counts as set up
	// (ATTENDED_TOUR_AGENT_READY). With BPR_ATTENDED_TOUR_SETUP=open the call
	// to action is then pressed, and the window drawn once the Agent tab
	// shows its setup (ATTENDED_TOUR_SETUP_OPENED). BPR_ATTENDED_TOUR_THEME=dark
	// draws in the dark appearance.
	// [[BPR-1892]]. With `--attended-tour-agent-failure` the agent is a
	// `claude` that fails every writing request: once set up, the look writes
	// a problem statement, presses Enhance problem statement, and ends on the
	// failure beside it (ATTENDED_TOUR_AGENT_FAILURE_SHOWN). With
	// BPR_ATTENDED_TOUR_RENDER it draws that, then presses Show on the Agent
	// tab and draws where it goes.
	// [[BPR-1924]]. With `--attended-agent-picker` the setup finds only the
	// fixture `claude`; once it is ready the Comments drawer is dragged to
	// 380 pixels and the Agent tab opens, where the agent picker has a row of
	// its own under the question field's tools
	// (ATTENDED_AGENT_PICKER_SHOWN:wrapped=1). The Tour tab beside it ends on
	// the same picker, bare on its bar.
	// [[BPR-1914]]. The question the conversation look asks the tour.
	constexpr const char* attended_conversation_question = "What does this mean?";
	constexpr const char* attended_conversation_code     = "Why does clear() come before draw() here?";
	// [[BPR-1930]]. Feedback while the draft runs, and the round on the tour.
	constexpr const char* attended_revision_while_drafting = "Start at the header that declares the change, give resize its own stop, and drop the stops off the change.";
	constexpr const char* attended_revision_round          = "Too many stops. Merge 2 and 3, and focus on the renderer changes.";
	// [[BPR-1941]]. A question the drafting stub fails, and one it takes its
	// time over (minutes, until Stop).
	constexpr const char* attended_status_failing_question = "Does this hold under load?";
	constexpr const char* attended_status_slow_question    = "Walk me through every caller.";
	void                  schedule_attended_tour_setup_look(bpr::app::github_application& aApplication)
	{
		const auto failure  = QCoreApplication::arguments().contains(QStringLiteral("--attended-tour-agent-failure"));
		const auto drafting = QCoreApplication::arguments().contains(QStringLiteral("--attended-tour-drafting"));
		const auto picker   = QCoreApplication::arguments().contains(QStringLiteral("--attended-agent-picker"));
		// [[BPR-1914]], [[BPR-1915]]. After the draft: accept its formatted
		// stops, then a stop's side chat ([[BPR-2274]]: a tour is its stops).
		const auto conversation = drafting && QCoreApplication::arguments().contains(QStringLiteral("--attended-tour-conversation"));
		// [[BPR-1930]], [[BPR-1931]]. Feedback on the whole tour while it
		// drafts, then a "too many stops" round shown in place with its focus
		// chip; with BPR_ATTENDED_TOUR_RESET, Reset tour, its question, and
		// Undo reset.
		const auto revision = drafting && QCoreApplication::arguments().contains(QStringLiteral("--attended-tour-revision"));
		// [[BPR-1934]]. The drafted tour accepted, then each kind of empty
		// chat's suggested prompts; the whole tour's chat is left open.
		const auto prompts = drafting && QCoreApplication::arguments().contains(QStringLiteral("--attended-tour-prompts"));
		// [[BPR-1936]]. The drafted tour accepted, then its second stop given
		// a long title through its own editor and saved, and left open on the
		// route for the person: collapse, edit, Cancel and Save, the trash.
		const auto cards = drafting && QCoreApplication::arguments().contains(QStringLiteral("--attended-tour-cards"));
		// [[BPR-1941]]. The drafted tour accepted, then three turns in the
		// Solution's chat: one answered, one the agent fails, and one it
		// takes its time over, left running for the person to watch its
		// live line and Stop.
		const auto  chatStatus = drafting && QCoreApplication::arguments().contains(QStringLiteral("--attended-tour-chat-status"));
		auto* const timer      = new QTimer{ &aApplication.window() };
		timer->setInterval(80);
		const auto step    = std::make_shared<int>(0);
		const auto ticks   = std::make_shared<int>(0);
		const auto open    = qEnvironmentVariable("BPR_ATTENDED_TOUR_SETUP") == QStringLiteral("open");
		const auto settled = std::make_shared<int>(0);
		// [[BPR-1931]] follow-up. With BPR_ATTENDED_TOUR_RESET, the draft's
		// proposals are reset before any is accepted (the tour empty but for
		// them), and Undo reset brings back this many waiting stops.
		const auto resetting     = revision && !qEnvironmentVariable("BPR_ATTENDED_TOUR_RESET").isEmpty();
		const auto proposedCount = std::make_shared<int>(-1);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, step, ticks, open, failure, drafting, picker, conversation, revision, prompts, cards, chatStatus, settled, resetting, proposedCount, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			auto&       window = aApplication.window();
			auto* const editor = window.tour_editor();
			// [[BPR-2051]]. Setup is the window footer's state now.
			const auto footerAsksSetup = [&window] { return window.agent_footer_widget() != nullptr && window.agent_footer_widget()->settings_button()->isVisibleTo(window.agent_footer_widget()) && !window.agent_footer_widget()->picker()->attention().isEmpty(); };
			const auto root            = qEnvironmentVariable("BPR_ATTENDED_TOUR_RENDER");
			const auto theme           = qEnvironmentVariable("BPR_ATTENDED_TOUR_THEME") == QStringLiteral("dark") ? QStringLiteral("-dark") : QStringLiteral("-light");
			const auto draw            = [&window, &root, &theme](const QString& aName) {
				if (!root.isEmpty()) {
					QCoreApplication::processEvents();
					static_cast<void>(window.grab().save(root + QStringLiteral("/") + aName + theme + QStringLiteral(".png"), "PNG"));
				}
			};
			const auto done = [timer](const QString& aLine) {
				timer->stop();
				timer->deleteLater();
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
			};
			// [[BPR-1900]]. A real agent drafting a whole tour takes minutes,
			// not the stub's seconds: the drafting look waits up to ten.
			if (++*ticks > (drafting ? 7'500 : 1'000)) {
				const auto* const status = editor->findChild<QLabel*>(QStringLiteral("tourWritingStatus"));
				done(QStringLiteral("ATTENDED_TOUR_FAILED:setup-timeout:step=%1:readiness=%2:writing=%3").arg(*step).arg(static_cast<int>(editor->agent_readiness())).arg(status != nullptr ? status->text() : QString{ }));
				return;
			}
			if (*step == 0) {
				// Waiting on the setup to find the agents and say what is missing.
				if (editor->agent_readiness() == bpr::qt::agent_setup_readiness::checking) {
					return;
				}
				if (qEnvironmentVariable("BPR_ATTENDED_TOUR_THEME") == QStringLiteral("dark")) {
					static_cast<void>(bpr::app::detail::github_application_fixture_access::apply_appearance_gesture(aApplication, bpr::core::appearance_mode::dark, 4U));
					QCoreApplication::processEvents();
				}
				// [[BPR-1900]]. Draft the tour, pressed once the agent is set
				// up; the author goes on writing while it drafts.
				if (drafting) {
					if (editor->agent_readiness() != bpr::qt::agent_setup_readiness::ready) {
						done(QStringLiteral("ATTENDED_TOUR_FAILED:drafting-agent-not-ready:readiness=%1").arg(static_cast<int>(editor->agent_readiness())));
						return;
					}
					auto* const draft = editor->tour_agent()->draft_button();
					if (!draft->isEnabled()) {
						done(QStringLiteral("ATTENDED_TOUR_FAILED:no-draft-the-tour"));
						return;
					}
					draft->click();
					*step = 10;
					return;
				}
				if (failure) {
					if (editor->agent_readiness() != bpr::qt::agent_setup_readiness::ready) {
						done(QStringLiteral("ATTENDED_TOUR_FAILED:failure-agent-not-ready:readiness=%1").arg(static_cast<int>(editor->agent_readiness())));
						return;
					}
					// [[BPR-2274]]. The look wrote a Problem and pressed its
					// Enhance; a tour has no Problem now.
					done(QStringLiteral("ATTENDED_TOUR_FAILED:failure-look-retired"));
					return;
				}
				if (picker) {
					if (editor->agent_readiness() != bpr::qt::agent_setup_readiness::ready) {
						done(QStringLiteral("ATTENDED_TOUR_FAILED:picker-agent-not-ready:readiness=%1").arg(static_cast<int>(editor->agent_readiness())));
						return;
					}
					draw(QStringLiteral("app-tour-picker"));
					auto* const splitter = window.central_splitter();
					splitter->move_handle(3, splitter->width() - 380 - splitter->handleWidth());
					window.tray_tabs()->setCurrentIndex(2);
					QCoreApplication::processEvents();
					draw(QStringLiteral("app-agent-picker"));
					// [[BPR-2051]]. One picker, in the window's footer.
					done(QStringLiteral("ATTENDED_AGENT_PICKER_SHOWN:footer=%1:drawer=%2").arg(window.agent_footer_widget() != nullptr && window.agent_footer_widget()->picker()->isVisible() ? 1 : 0).arg(window.conversations_drawer()->width()));
					return;
				}
				if (editor->agent_readiness() == bpr::qt::agent_setup_readiness::ready) {
					draw(QStringLiteral("app-tour-set-up"));
					done(footerAsksSetup() ? QStringLiteral("ATTENDED_TOUR_FAILED:setup-call-after-setup") : QStringLiteral("ATTENDED_TOUR_AGENT_READY"));
					return;
				}
				if (!footerAsksSetup()) {
					done(QStringLiteral("ATTENDED_TOUR_FAILED:no-setup-call"));
					return;
				}
				draw(QStringLiteral("app-tour-not-set-up"));
				if (!open) {
					done(QStringLiteral("ATTENDED_TOUR_SETUP_CALL_SHOWN"));
					return;
				}
				// [[BPR-2051]]. The footer, not the Tour tab, asks for setup;
				// the setup it leads to is the Agent tab's.
				window.open_agent_setup();
				*step = 1;
				return;
			}
			if (*step == 10 || *step == 11) {
				auto* const panel  = editor->tour_agent();
				auto* const failed = panel->findChild<QWidget*>(QStringLiteral("tourAgentFailure"));
				if (failed != nullptr && failed->isVisible()) {
					// [[BPR-1913]]. A run that did not finish: its notice, then,
					// when drawing, Show the run opens its transcript window and
					// Copy run puts the whole run on the clipboard. Otherwise
					// the window is left on the notice for the person.
					QTextStream{ stdout } << "ATTENDED_TOUR_DRAFT_ENDED:" << failed->findChild<QLabel*>(QStringLiteral("tourAgentFailureLine"))->text() << '\n';
					draw(QStringLiteral("app-tour-drafting-failed"));
					if (!root.isEmpty()) {
						if (auto* const show = failed->findChild<QPushButton*>(QStringLiteral("tourAgentFailureOpen")); show != nullptr) {
							show->click();
						}
						auto* const transcript = panel->transcript();
						transcript->resize(820, 560);
						QCoreApplication::processEvents();
						panel->copy_run_button()->click();
						QCoreApplication::processEvents();
						static_cast<void>(transcript->grab().save(root + QStringLiteral("/tour-transcript-window-failed") + theme + QStringLiteral(".png"), "PNG"));
						// The copied run's selection, as the person would make it.
						panel->transcript_view()->selectAll();
						QCoreApplication::processEvents();
						static_cast<void>(transcript->grab().save(root + QStringLiteral("/tour-transcript-window-selected") + theme + QStringLiteral(".png"), "PNG"));
						const auto copied = QGuiApplication::clipboard() == nullptr ? QString{ } : QGuiApplication::clipboard()->text();
						QTextStream{ stdout } << "ATTENDED_TOUR_COPIED:" << QString{ copied }.replace(QLatin1Char('\n'), QStringLiteral(" | ")) << '\n';
						if (qEnvironmentVariable("BPR_ATTENDED_TOUR_KEEP_TRANSCRIPT").isEmpty()) {
							transcript->hide();
						}
					}
					done(QStringLiteral("ATTENDED_TOUR_FAILURE_TRANSCRIPT_READY"));
					return;
				}
				if (*step == 10) {
					// Running in the background: the author writes meanwhile.
					if (panel->draft_button()->text() != QStringLiteral("Stop drafting")) {
						return;
					}
					editor->show_stops();
					// [[BPR-1931]] follow-up. Reset is not offered while it drafts,
					// and the tour stays empty but for what the draft proposes.
					if (resetting) {
						QTextStream{ stdout } << "ATTENDED_TOUR_RESET_WHILE_DRAFTING:enabled=" << (panel->reset_button()->isEnabled() ? 1 : 0) << '\n';
						if (panel->reset_button()->isEnabled()) {
							done(QStringLiteral("ATTENDED_TOUR_FAILED:reset-while-drafting"));
							return;
						}
					}
					QCoreApplication::processEvents();
					// [[BPR-1930]] AC3. Feedback on the whole tour while it drafts:
					// the tour's chat takes it, and it waits for the proposal.
					if (revision) {
						panel->chat_button()->click();
						QCoreApplication::processEvents();
						auto* const chat = editor->side_chat();
						chat->composer()->setPlainText(QString::fromUtf8(attended_revision_while_drafting));
						if (!chat->send_button()->isEnabled()) {
							done(QStringLiteral("ATTENDED_TOUR_FAILED:no-feedback-while-drafting"));
							return;
						}
						chat->send_button()->click();
						QCoreApplication::processEvents();
						QTextStream{ stdout } << "ATTENDED_TOUR_FEEDBACK_WAITING:" << (chat->waiting_feedback() != nullptr ? 1 : 0) << '\n';
					}
					draw(QStringLiteral("app-tour-drafting-running"));
					QTextStream{ stdout } << "ATTENDED_TOUR_DRAFTING_RUNNING\n";
					QTextStream{ stdout }.flush();
					*step = 11;
					return;
				}
				if (!panel->proposal()->isVisible()) {
					return;
				}
				if (revision) {
					*step = 40;
					return;
				}
				if (prompts || cards || chatStatus) {
					panel->accept_all_button()->click();
					*step = cards ? 80 : chatStatus ? 90
													: 70;
					return;
				}
				draw(QStringLiteral("app-tour-drafting-proposal"));
				// Close up: the Tour tab, and every proposed part at full height.
				const auto closeUp = [&root, &theme](QWidget* aWidget, const QString& aName) {
					if (!root.isEmpty()) {
						QCoreApplication::processEvents();
						static_cast<void>(aWidget->grab().save(root + QStringLiteral("/") + aName + theme + QStringLiteral(".png"), "PNG"));
					}
				};
				closeUp(editor, QStringLiteral("tour-tab-drafting-proposal"));
				auto* const items      = panel->proposal_items();
				const auto  fixedWidth = items->width();
				items->resize(fixedWidth, items->sizeHint().height());
				closeUp(items, QStringLiteral("tour-proposal-items"));
				// Owner look v001: a proposed field with the keyboard in it.
				if (auto* const field = panel->proposal_editor(0); field != nullptr) {
					window.activateWindow();
					field->setFocus(Qt::MouseFocusReason);
					QCoreApplication::processEvents();
					closeUp(panel->proposal(), QStringLiteral("tour-proposal-focused"));
				}
				// [[BPR-1912]]. The quiet line under the proposal, when Claude
				// ran a command outside the read-only list.
				if (panel->outside_list()->isVisible()) {
					QTextStream{ stdout } << "ATTENDED_TOUR_OUTSIDE_LIST:" << panel->outside_list()->text() << '\n';
				}
				panel->open_transcript();
				panel->transcript()->resize(820, 560);
				QCoreApplication::processEvents();
				closeUp(panel->transcript(), QStringLiteral("tour-transcript-window"));
				QTextStream{ stdout } << "ATTENDED_TOUR_TRANSCRIPT:" << panel->transcript_text().replace(QLatin1Char('\n'), QStringLiteral(" | ")) << '\n';
				if (root.isEmpty() || qEnvironmentVariable("BPR_ATTENDED_TOUR_KEEP_TRANSCRIPT").isEmpty()) {
					panel->transcript()->hide();
				}
				// AC2: the run is the tour session's, never a chat turn.
				QTextStream{ stdout } << "ATTENDED_AGENT_TAB_TURNS:" << window.agent_tab()->turn_count() << '\n';
				if (conversation) {
					panel->transcript()->hide();
					QTextStream{ stdout } << "ATTENDED_TOUR_DRAFTING_SHOWN\n";
					QTextStream{ stdout }.flush();
					// [[BPR-1915]]. The formatted proposal, accepted.
					panel->accept_button(0)->click();
					if (auto* const solution = panel->accept_button(1); solution != nullptr) {
						solution->click();
					}
					*step = 20;
					return;
				}
				done(QStringLiteral("ATTENDED_TOUR_DRAFTING_SHOWN"));
				return;
			}
			if (*step >= 90 && *step <= 93) {
				// [[BPR-1941]]. The tour's chat: answered, failed, running.
				const auto& shown = editor->shown();
				if (!shown.Draft || shown.Saving) {
					return;
				}
				auto* const chat    = editor->side_chat();
				const auto  thread  = bpr::core::tour_thread{ };
				const auto& session = editor->tour_agent()->session();
				const auto  runs    = bpr::core::thread_runs(session, thread);
				const auto  ended   = static_cast<std::size_t>(std::ranges::count_if(runs, [](const bpr::core::tour_agent_run* aRun) { return aRun->State != bpr::core::tour_agent_run_state::running; }));
				const auto  idle    = !bpr::core::running_tour_run(session);
				const auto  ask     = [chat](const char* aQuestion) {
					chat->composer()->setPlainText(QString::fromUtf8(aQuestion));
					chat->send_button()->click();
					QCoreApplication::processEvents();
				};
				if (*step == 90) {
					chat->open(thread, std::nullopt, false);
					QCoreApplication::processEvents();
					ask(attended_conversation_question);
					*step = 91;
					return;
				}
				// The tour session finishes its last run's cleanup a moment
				// after the turn ends; a question sent sooner is refused.
				const auto rested = [settled, ended, idle](const std::size_t aEnded) {
					if (ended < aEnded || !idle) {
						*settled = 0;
						return false;
					}
					return ++*settled >= 25;
				};
				if (*step == 91 && rested(1U)) {
					*settled = 0;
					ask(attended_status_failing_question);
					*step = 92;
					return;
				}
				if (*step == 92 && rested(2U)) {
					*settled = 0;
					ask(attended_status_slow_question);
					*step = 93;
					return;
				}
				if (*step == 93) {
					auto* const line = chat->status_line(2U);
					if (line == nullptr || !line->live() || !line->text().contains(QStringLiteral("0:03"))) {
						return;
					}
					draw(QStringLiteral("app-tour-chat-status"));
					if (!root.isEmpty()) {
						QCoreApplication::processEvents();
						static_cast<void>(chat->grab().save(root + QStringLiteral("/tour-chat-status") + theme + QStringLiteral(".png"), "PNG"));
					}
					const auto said = [chat](const std::size_t aTurn) { return chat->status_line(aTurn) != nullptr ? chat->status_line(aTurn)->text() : QString{ }; };
					QTextStream{ stdout } << "ATTENDED_TOUR_CHAT_STATUS:answered=" << said(0U) << ":failed=" << said(1U) << ":running=" << line->text() << '\n';
					const auto good = chat->reply(0U) != nullptr && said(0U).contains(QStringLiteral(" answered in ")) && chat->reply(1U) == nullptr && said(1U).startsWith(QStringLiteral("Stopped after ")) && line->text().startsWith(QStringLiteral("● "))
						&& line->text().contains(QStringLiteral(" is thinking, "));
					done(good ? QStringLiteral("ATTENDED_TOUR_CHAT_STATUS_SHOWN") : QStringLiteral("ATTENDED_TOUR_FAILED:chat-status"));
				}
				return;
			}
			if (*step == 80 || *step == 81) {
				// [[BPR-1936]]. A long title written in the stop's own editor.
				const auto& shown = editor->shown();
				if (!shown.Draft || shown.Saving || shown.Draft->Stops.size() < 2U) {
					return;
				}
				const auto second = shown.Draft->Stops[1].Id;
				const auto title  = QStringLiteral("Why the renderer clears the back buffer before it presents, and what a view that draws in the same frame can still see afterwards");
				if (*step == 80) {
					editor->go_to_stop(second);
					QCoreApplication::processEvents();
					editor->begin_stop_edit();
					editor->stop_title()->setPlainText(title);
					*step = 81;
					return;
				}
				if (editor->selected_stop() == nullptr || editor->selected_stop()->Id != second || QString::fromStdString(editor->selected_stop()->Title) != title) {
					return;
				}
				draw(QStringLiteral("app-tour-card-editing"));
				const auto wrapped = editor->stop_title()->height() >= 2 * editor->stop_title()->fontMetrics().lineSpacing();
				editor->findChild<QPushButton*>(QStringLiteral("tourStopSave"))->click();
				QCoreApplication::processEvents();
				auto* const outline = editor->outline();
				auto* const card    = outline->currentItem() != nullptr ? outline->itemWidget(outline->currentItem()) : nullptr;
				auto* const ready   = editor->findChild<QPushButton*>(QStringLiteral("tourAccept"));
				const auto  read    = editor->stop_view().Mode == bpr::core::tour_stop_view_mode::read;
				draw(QStringLiteral("app-tour-card-read"));
				QTextStream{ stdout } << "ATTENDED_TOUR_CARDS:wrapped=" << (wrapped ? 1 : 0) << ":read=" << (read ? 1 : 0) << ":card=" << (card != nullptr ? 1 : 0) << ":disabled_ready=" << (ready != nullptr && ready->isVisible() && !ready->isEnabled() ? 1 : 0)
									  << ":trash=" << (editor->stop_remove_button() != nullptr && editor->stop_remove_button()->isVisible() ? 1 : 0) << '\n';
				const auto good = wrapped && read && card != nullptr && !(ready != nullptr && ready->isVisible() && !ready->isEnabled()) && editor->stop_remove_button() != nullptr;
				done(good ? QStringLiteral("ATTENDED_TOUR_CARDS_SHOWN") : QStringLiteral("ATTENDED_TOUR_FAILED:cards"));
				return;
			}
			if (*step == 70) {
				// [[BPR-1934]]. Every kind of empty chat offers its prompts.
				const auto& shown = editor->shown();
				if (!shown.Draft || shown.Saving || shown.Draft->Stops.empty()) {
					return;
				}
				auto* const chat    = editor->side_chat();
				const auto  offered = [chat](const bpr::core::tour_thread& aThread) {
					chat->open(aThread, std::nullopt, false);
					QCoreApplication::processEvents();
					auto* const list = chat->suggestions();
					return list == nullptr || !list->isVisibleTo(chat) ? QStringList{ } : list->prompts();
				};
				const auto stop = offered(bpr::core::tour_thread{ .Kind = bpr::core::tour_thread_kind::stop, .Stop = shown.Draft->Stops.front().Id });
				editor->tour_agent()->chat_button()->click();
				QCoreApplication::processEvents();
				auto* const list = chat->suggestions();
				const auto  tour = list == nullptr || !list->isVisibleTo(chat) ? QStringList{ } : list->prompts();
				draw(QStringLiteral("app-tour-chat-prompts"));
				if (!root.isEmpty()) {
					QCoreApplication::processEvents();
					static_cast<void>(chat->grab().save(root + QStringLiteral("/tour-chat-prompts") + theme + QStringLiteral(".png"), "PNG"));
				}
				QTextStream{ stdout } << "ATTENDED_TOUR_PROMPTS:stop=" << stop.join(QLatin1Char('|')) << ":tour=" << tour.join(QLatin1Char('|')) << '\n';
				// [[BPR-1934]] v002. The first stop's first sentence selected, and
				// its chat open offering Explain the selected block, for the
				// person to press.
				editor->go_to_stop(shown.Draft->Stops.front().Id);
				editor->begin_stop_edit();
				QCoreApplication::processEvents();
				auto* const field = editor->stop_body();
				const auto  words = field->toPlainText();
				const auto  end   = words.indexOf(QLatin1Char('.'));
				auto        block = field->textCursor();
				block.setPosition(0);
				block.setPosition(static_cast<int>(end > 0 ? end + 1 : std::min<qsizetype>(words.size(), 60)), QTextCursor::KeepAnchor);
				field->setTextCursor(block);
				chat->open(bpr::core::tour_thread{ .Kind = bpr::core::tour_thread_kind::stop, .Stop = shown.Draft->Stops.front().Id }, std::nullopt, false);
				QCoreApplication::processEvents();
				auto* const explain = chat->suggestions();
				const auto  labels  = explain == nullptr || !explain->isVisibleTo(chat) ? QStringList{ } : explain->prompts();
				QTextStream{ stdout } << "ATTENDED_TOUR_EXPLAIN_SELECTION:" << labels.join(QLatin1Char('|')) << '\n';
				if (!root.isEmpty()) {
					QCoreApplication::processEvents();
					static_cast<void>(window.grab().save(root + QStringLiteral("/app-tour-explain-selection") + theme + QStringLiteral(".png"), "PNG"));
					static_cast<void>(chat->grab().save(root + QStringLiteral("/tour-chat-explain-selection") + theme + QStringLiteral(".png"), "PNG"));
				}
				const auto shownAll = stop.size() == 4 && tour.size() == 4 && !labels.isEmpty() && labels.front() == QStringLiteral("Explain the selected block");
				done(shownAll ? QStringLiteral("ATTENDED_TOUR_PROMPTS_SHOWN") : QStringLiteral("ATTENDED_TOUR_FAILED:prompts"));
				return;
			}
			if (*step >= 40 && *step <= 52) {
				// [[BPR-1930]]. The whole tour's chat: the draft revised by the
				// feedback given while it ran, then a round on the accepted tour.
				auto* const panel = editor->tour_agent();
				auto* const chat  = editor->side_chat();
				const auto& shown = editor->shown();
				const auto  turns = [panel] {
					auto count = std::size_t{ 0U };
					for (const auto& run : panel->session().Runs) {
						count += run.Request == bpr::core::tour_agent_request::ask && run.State != bpr::core::tour_agent_run_state::running ? 1U : 0U;
					}
					return count;
				};
				const auto settledAt = [panel, settled, &turns](const std::size_t aTurns) {
					if (turns() < aTurns || bpr::core::running_tour_run(panel->session())) {
						*settled = 0;
						return false;
					}
					return ++*settled >= 4;
				};
				const auto accepts = [editor](const QString& aWords) {
					auto found = std::vector<QPushButton*>{ };
					for (auto* const button : editor->findChildren<QPushButton*>(QStringLiteral("tourProposalAccept"))) {
						if (button->text() == aWords) {
							found.push_back(button);
						}
					}
					return found;
				};
				// What waits in the tour: proposed stops on the route, and
				// Accept on any part.
				const auto waitingStops = [editor] {
					auto count = 0;
					for (auto* const frame : editor->findChild<QWidget*>(QStringLiteral("tourProposedStops"))->findChildren<QWidget*>(QStringLiteral("tourProposedStop"), Qt::FindDirectChildrenOnly)) {
						count += frame->isHidden() ? 0 : 1;
					}
					return count;
				};
				const auto shownAccepts = [editor] {
					auto count = 0;
					for (auto* const button : editor->findChildren<QPushButton*>(QStringLiteral("tourProposalAccept"))) {
						count += button->isVisibleTo(editor) ? 1 : 0;
					}
					return count;
				};
				const auto routeMarks = [editor, &shown] {
					auto count = 0;
					for (int row = 0; shown.Draft && row < static_cast<int>(shown.Draft->Stops.size()); ++row) {
						count += editor->route_mark(row).first != 0 ? 1 : 0;
					}
					return count;
				};
				if (*step == 45) {
					// [[BPR-1931]] follow-up, owner: "Reset tour doesn't seem to
					// reset unaccepted draft tour suggestions."
					panel->reset_button()->click();
					QCoreApplication::processEvents();
					if (!panel->reset_confirm()->isVisibleTo(panel)) {
						done(QStringLiteral("ATTENDED_TOUR_FAILED:no-reset-question-for-proposals"));
						return;
					}
					QTextStream{ stdout } << "ATTENDED_TOUR_RESET_PROPOSALS_ASKS:" << panel->reset_sentence()->text() << '\n';
					panel->reset_confirm_button()->click();
					*step = 46;
					return;
				}
				if (*step == 46) {
					if (!panel->reset_done()->isVisibleTo(panel)) {
						return;
					}
					QCoreApplication::processEvents();
					const auto waiting = waitingStops();
					const auto box     = panel->proposal()->isVisible() ? 1 : 0;
					const auto buttons = shownAccepts();
					const auto rest    = (editor->findChild<QWidget*>(QStringLiteral("tourProposedStops"))->isVisibleTo(editor) ? 1 : 0) + (panel->accept_all_button()->isVisibleTo(panel) ? 1 : 0);
					QTextStream{ stdout } << "ATTENDED_TOUR_RESET_PROPOSALS_DONE:waiting=" << waiting << ":proposal=" << box << ":accepts=" << buttons << ":route=" << rest << ":chats=" << bpr::core::chat_threads(panel->session()).size() << '\n';
					draw(QStringLiteral("app-tour-reset-proposals"));
					if (waiting + box + buttons + rest != 0 || !bpr::core::chat_threads(panel->session()).empty()) {
						done(QStringLiteral("ATTENDED_TOUR_FAILED:proposals-survive-reset"));
						return;
					}
					panel->undo_reset_button()->click();
					*step = 47;
					return;
				}
				if (*step == 47) {
					if (!panel->proposal()->isVisible()) {
						return;
					}
					QCoreApplication::processEvents();
					QTextStream{ stdout } << "ATTENDED_TOUR_RESET_PROPOSALS_UNDONE:waiting=" << waitingStops() << ":before=" << *proposedCount << ":chats=" << bpr::core::chat_threads(panel->session()).size() << '\n';
					if (waitingStops() != *proposedCount) {
						done(QStringLiteral("ATTENDED_TOUR_FAILED:proposals-not-restored"));
						return;
					}
					panel->accept_all_button()->click();
					*step = 41;
					return;
				}
				if (*step == 40) {
					if (!settledAt(1U)) {
						return;
					}
					*settled             = 0;
					auto* const proposed = editor->findChild<QWidget*>(QStringLiteral("tourProposedStops"));
					auto        waiting  = 0;
					auto        header   = 0;
					for (auto* const frame : proposed->findChildren<QWidget*>(QStringLiteral("tourProposedStop"), Qt::FindDirectChildrenOnly)) {
						waiting += frame->isHidden() ? 0 : 1;
					}
					for (auto* const label : proposed->findChildren<QLabel*>()) {
						header += label->isVisibleTo(editor) && label->text() == QStringLiteral("The header it draws with") ? 1 : 0;
					}
					QTextStream{ stdout } << "ATTENDED_TOUR_DRAFT_REVISED:waiting=" << waiting << ":header=" << header << ":" << QString::fromStdString(panel->session().Runs.back().Reply) << '\n';
					draw(QStringLiteral("app-tour-draft-revised"));
					if (!panel->accept_all_button()->isVisible()) {
						done(QStringLiteral("ATTENDED_TOUR_FAILED:no-accept-all"));
						return;
					}
					if (resetting && *proposedCount < 0) {
						*proposedCount = waiting;
						*step          = 45;
						return;
					}
					panel->accept_all_button()->click();
					*step = 41;
					return;
				}
				if (*step == 41) {
					if (!shown.Draft || shown.Saving || shown.Draft->Stops.size() < 4U || panel->proposal()->isVisible()) {
						return;
					}
					QTextStream{ stdout } << "ATTENDED_TOUR_ACCEPTED:stops=" << shown.Draft->Stops.size() << '\n';
					if (!chat->isVisible()) {
						panel->chat_button()->click();
					}
					chat->composer()->setPlainText(QString::fromUtf8(attended_revision_round));
					chat->send_button()->click();
					*step = 42;
					return;
				}
				if (*step == 42) {
					if (!settledAt(2U)) {
						return;
					}
					*settled = 0;
					QTextStream{ stdout } << "ATTENDED_TOUR_REVISION_REPLY:" << QString::fromStdString(panel->session().Runs.back().Reply) << '\n';
					auto parts = QStringList{ };
					for (const auto* words : { "Merge", "Remove", "Split", "Reorder" }) {
						const auto count = accepts(QString::fromUtf8(words)).size();
						if (count > 0U) {
							parts << QStringLiteral("%1=%2").arg(QString::fromUtf8(words)).arg(count);
						}
					}
					QTextStream{ stdout } << "ATTENDED_TOUR_REVISION:" << parts.join(QLatin1Char(',')) << '\n';
					// [[BPR-1930]] follow-up. The focus applied at once, said on
					// the turn with Undo.
					if (accepts(QStringLiteral("Merge")).empty() || chat->focus_line() == nullptr) {
						done(QStringLiteral("ATTENDED_TOUR_FAILED:no-revision"));
						return;
					}
					QTextStream{ stdout } << "ATTENDED_TOUR_FOCUS_LINE:" << chat->focus_line()->text() << '\n';
					// [[BPR-1995]], RFC-BPR-0100 AC04. The revision is a card in
					// the chat too, with Apply all, Review each and Discard.
					if (chat->revision_card() == nullptr || chat->revision_accept_all() == nullptr) {
						done(QStringLiteral("ATTENDED_TOUR_FAILED:no-revision-card"));
						return;
					}
					QTextStream{ stdout } << "ATTENDED_TOUR_REVISION_CARD:" << chat->revision_operations()->text().replace(QLatin1Char('\n'), QStringLiteral(" | ")) << '\n';
					*step = 43;
					return;
				}
				if (*step == 43) {
					if (!panel->focus_chip()->isVisibleTo(panel)) {
						return;
					}
					QTextStream{ stdout } << "ATTENDED_TOUR_FOCUS_CHIP:" << panel->focus_text()->text() << '\n';
					auto marks = QStringList{ };
					for (int row = 0; row < static_cast<int>(shown.Draft->Stops.size()); ++row) {
						const auto [kind, note] = editor->route_mark(row);
						marks << QStringLiteral("%1=%2").arg(row + 1).arg(kind == 0 ? QStringLiteral("-") : note);
					}
					QTextStream{ stdout } << "ATTENDED_TOUR_ROUTE_MARKS:" << marks.join(QLatin1Char(',')) << '\n';
					// Stop 2 open: the merge waits on its card, Merge at the right.
					editor->show_stops();
					editor->go_to_stop(shown.Draft->Stops[1].Id);
					QCoreApplication::processEvents();
					draw(QStringLiteral("app-tour-revision-in-place"));
					// Close up: the route with its marks and the merge on stop 2.
					if (!root.isEmpty()) {
						QCoreApplication::processEvents();
						static_cast<void>(editor->outline()->grab().save(root + QStringLiteral("/tour-route-revision") + theme + QStringLiteral(".png"), "PNG"));
					}
					// [[BPR-1931]] v002. With BPR_ATTENDED_TOUR_WRAP, the chat column
					// closed, the narrowest drawer whose Tour tab keeps Draft the
					// tour, Reset tour, Conversation and the chat toggle on one row.
					if (!qEnvironmentVariable("BPR_ATTENDED_TOUR_WRAP").isEmpty()) {
						if (auto* const close = chat->close_button(); close != nullptr && chat->isVisible()) {
							close->click();
						}
						auto* const splitter = window.central_splitter();
						const auto  oneRow   = [panel] {
							QCoreApplication::processEvents();
							return panel->chat_button()->mapTo(panel, QPoint{ }).y() < panel->draft_button()->mapTo(panel, QPoint{ }).y() + panel->draft_button()->height();
						};
						auto narrowest = 0;
						for (auto drawer = 260; drawer <= 560; drawer += 4) {
							splitter->move_handle(3, splitter->width() - drawer - splitter->handleWidth());
							if (oneRow()) {
								narrowest = window.conversations_drawer()->width();
								break;
							}
						}
						QTextStream{ stdout } << "ATTENDED_TOUR_HEAD_ONE_ROW_DRAWER:" << narrowest << '\n';
						// The narrow drawer as it opens, 420 pixels.
						splitter->move_handle(3, splitter->width() - 420 - splitter->handleWidth());
						QCoreApplication::processEvents();
						draw(QStringLiteral("app-tour-head-420"));
					}
					if (qEnvironmentVariable("BPR_ATTENDED_TOUR_RESET").isEmpty()) {
						done(QStringLiteral("ATTENDED_TOUR_REVISION_SHOWN"));
						return;
					}
					*step = 50;
					return;
				}
				if (*step == 50) {
					// [[BPR-1931]]. Reset tour asks first, naming what is lost.
					panel->reset_button()->click();
					QCoreApplication::processEvents();
					if (!panel->reset_confirm()->isVisibleTo(panel)) {
						done(QStringLiteral("ATTENDED_TOUR_FAILED:no-reset-question"));
						return;
					}
					QTextStream{ stdout } << "ATTENDED_TOUR_RESET_ASKS:" << panel->reset_sentence()->text() << '\n';
					draw(QStringLiteral("app-tour-reset-question"));
					panel->reset_confirm_button()->click();
					*step = 51;
					return;
				}
				if (*step == 51) {
					if (!shown.Draft || shown.Saving || !shown.Draft->Stops.empty() || !panel->reset_done()->isVisibleTo(panel)) {
						return;
					}
					QTextStream{ stdout } << "ATTENDED_TOUR_RESET_DONE:stops=0:chats=" << bpr::core::chat_threads(panel->session()).size() << ":focus=" << (panel->focus_chip()->isVisibleTo(panel) ? 1 : 0)
										  << ":proposal=" << (panel->proposal()->isVisible() ? 1 : 0) << ":accepts=" << shownAccepts() << ":marks=" << routeMarks() << '\n';
					if (shownAccepts() + routeMarks() != 0) {
						done(QStringLiteral("ATTENDED_TOUR_FAILED:revision-survives-reset"));
						return;
					}
					draw(QStringLiteral("app-tour-reset-done"));
					panel->undo_reset_button()->click();
					*step = 52;
					return;
				}
				if (shown.Draft && !shown.Saving && shown.Draft->Stops.size() >= 4U) {
					QTextStream{ stdout } << "ATTENDED_TOUR_RESET_UNDONE:stops=" << shown.Draft->Stops.size() << ":chats=" << bpr::core::chat_threads(panel->session()).size() << ":focus=" << panel->focus_text()->text() << ":merge=" << accepts(QStringLiteral("Merge")).size() << ":marks=" << routeMarks() << '\n';
					done(QStringLiteral("ATTENDED_TOUR_REVISION_SHOWN"));
				}
				return;
			}
			if (*step >= 20 && *step <= 28) {
				// [[BPR-1914]] v003. Side chats: a stop's, on its code, with its
				// lines in the diff.
				auto* const panel = editor->tour_agent();
				auto* const chat  = editor->side_chat();
				const auto& shown = editor->shown();
				const auto  ask   = [chat](const char* aQuestion) {
					chat->composer()->setPlainText(QString::fromUtf8(aQuestion));
					chat->send_button()->click();
				};
				// Answered, and a few ticks on, so the session is idle again
				// before the next question, as it is when a person types one.
				const auto answered = [panel, settled](const std::size_t aTurns) {
					auto count = std::size_t{ 0U };
					for (const auto& run : panel->session().Runs) {
						count += run.Request == bpr::core::tour_agent_request::ask && run.State != bpr::core::tour_agent_run_state::running ? 1U : 0U;
					}
					if (count < aTurns || bpr::core::running_tour_run(panel->session())) {
						*settled = 0;
						return false;
					}
					if (++*settled < 4) {
						return false;
					}
					*settled = 0;
					return true;
				};
				const auto closeUp = [&root, &theme, chat](const QString& aName) {
					if (!root.isEmpty()) {
						for (int settle = 0; settle < 4; ++settle) {
							QCoreApplication::processEvents();
						}
						static_cast<void>(chat->grab().save(root + QStringLiteral("/") + aName + theme + QStringLiteral(".png"), "PNG"));
					}
				};
				if (*step == 20) {
					// [[BPR-2274]]. A tour is its stops: the side chat's look
					// starts at the draft's first stop, accepted.
					if (!shown.Draft || shown.Saving) {
						return;
					}
					if (auto* const stop = panel->accept_button(1); stop != nullptr) {
						stop->click();
					}
					*step = 25;
					return;
				}
				if (*step == 25) {
					if (!shown.Draft || shown.Saving || shown.Draft->Stops.empty()) {
						return;
					}
					editor->show_stops();
					editor->go_to_stop(shown.Draft->Stops.front().Id);
					QCoreApplication::processEvents();
					auto* const glyph = editor->findChild<QToolButton*>(QStringLiteral("tourStopChat"));
					if (glyph == nullptr || !glyph->isVisible()) {
						done(QStringLiteral("ATTENDED_TOUR_FAILED:no-stop-chat-glyph"));
						return;
					}
					glyph->click();
					editor->ask_about_code(std::nullopt);
					QCoreApplication::processEvents();
					ask(attended_conversation_code);
					*step = 26;
					return;
				}
				if (*step == 26) {
					if (answered(4U)) {
						*step = 27;
					}
					return;
				}
				// One tick on: the chat has placed its answer.
				QCoreApplication::processEvents();
				draw(QStringLiteral("app-tour-side-chat-stop"));
				closeUp(QStringLiteral("tour-side-chat-stop"));
				const auto& last = panel->session().Runs.back();
				QTextStream{ stdout } << "ATTENDED_TOUR_CODE:" << QString::fromStdString(last.Passage ? last.Passage->Path + ":" + std::to_string(last.Passage->FirstLine) + "-" + std::to_string(last.Passage->LastLine) : std::string{ }) << " " << QString::fromStdString(last.Reply).replace(QLatin1Char('\n'), QStringLiteral(" | ")) << '\n';
				QTextStream{ stdout } << "ATTENDED_TOUR_CHATS:" << chat->chat_count() << '\n';
				// [[BPR-1925]]. The chat is the Tour tab's second column, beside
				// the tour, and the drawer holds both.
				const auto* const split = chat->parentWidget();
				QTextStream{ stdout } << "ATTENDED_TOUR_CHAT_PLACE:" << (split != nullptr ? split->objectName() : QString{ }) << ":drawer=" << (split != nullptr ? split->width() : 0) << ":chat=" << chat->width() << ":parts=" << chat->chat_parts() << '\n';
				QTextStream{ stdout } << "ATTENDED_AGENT_TAB_TURNS:" << window.agent_tab()->turn_count() << '\n';
				done(QStringLiteral("ATTENDED_TOUR_CONVERSATION_SHOWN"));
				return;
			}
			if (!static_cast<QWidget*>(window.agent_setup())->isVisible()) {
				return;
			}
			draw(QStringLiteral("app-tour-setup-opened"));
			done(QStringLiteral("ATTENDED_TOUR_SETUP_OPENED"));
		});
		timer->start();
	}

	// [[BPR-1593]]. `--attended-tour-look`: on conventional-comments-v1, once
	// the file shows, Prepare review tour opens the Tour tab and a private
	// tour is written through its own gestures: three stops
	// on lines of renderer.cpp (select the line, Add stop, write), the first
	// marked Ready. The route is left showing the second stop open, for the
	// person. Nothing reaches GitHub.
	// [[BPR-1878]]. `--attended-tour-authoring AGENT`: only the opening, so
	// the person meets a new tour as an author does: Problem empty and open,
	// with its agent help offering the fixture agent.
	void schedule_attended_tour_look(bpr::app::github_application& aApplication, const bool aBriefOnly, std::function<void()> aThen)
	{
		struct stop_text
		{
			std::uint32_t Line;
			QString       Title;
			QString       Body;
		};
		static const auto stops = std::array{
			stop_text{ 2U, QStringLiteral("Where drawing starts"), QStringLiteral("draw() is the frame's one entry point. Everything below runs once per frame, in this order.") },
			stop_text{ 5U, QStringLiteral("The second view now draws its scene"), QStringLiteral("draw_scene() runs between the clear and present(). Please check: does the clear on the second view finish before the draw starts?") },
			stop_text{ 11U, QStringLiteral("Resize keeps the size it was given"), QStringLiteral("resize() stores the width and height as given. A width of 0 during an interactive resize is passed through unchanged.") },
		};
		auto* const timer = new QTimer{ &aApplication.window() };
		timer->setInterval(60);
		const auto step  = std::make_shared<int>(0);
		const auto ticks = std::make_shared<int>(0);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, step, ticks, aBriefOnly, then = std::move(aThen), alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			auto&       window = aApplication.window();
			auto* const editor = window.tour_editor();
			const auto  fail   = [timer](const QString& aWhy) {
				timer->stop();
				timer->deleteLater();
				QTextStream{ stdout } << "ATTENDED_TOUR_FAILED:" << aWhy << '\n';
				QTextStream{ stdout }.flush();
			};
			if (++*ticks > 3'000) {
				fail(QStringLiteral("timeout:step=%1").arg(*step));
				return;
			}
			const auto& shown = editor->shown();
			const auto  idle  = shown.Draft && !shown.Loading && !shown.Saving;
			if (*step == 0) {
				if (!window.prepare_tour_action()->isEnabled() || shown.Loading) {
					return;
				}
				window.prepare_tour_action()->trigger();
				*step = 1;
				return;
			}
			if (*step == 1) {
				if (!idle) {
					return;
				}
				if (aBriefOnly) {
					timer->stop();
					timer->deleteLater();
	#if defined(BPR_AGENT_INTEGRATIONS)
					// The fixture agent drafts; the menu still offers the others.
					auto* const agents = window.agent_panel()->profile_selector();
					if (const auto row = agents->findData(QVariant::fromValue<qulonglong>(bpr::core::claude_stream_json_profile_id.value())); row >= 0) {
						agents->setCurrentIndex(row);
					}
					// Owner note on v002: an effort chosen, so the pill shows
					// one; the person changes it from the pill's Effort menu.
					if (const auto& source = window.agent_tab()->run_settings_source(); source && source->Dispatch) {
						static_cast<void>(source->Dispatch(bpr::core::claude_stream_json_profile_id.value(), std::nullopt, std::string{ "high" }));
					}
	#endif
					editor->show_stops();
					QCoreApplication::processEvents();
					if (const auto root = qEnvironmentVariable("BPR_ATTENDED_TOUR_RENDER"); !root.isEmpty()) {
						static_cast<void>(window.grab().save(root + QStringLiteral("/app-tour-authoring.png"), "PNG"));
					}
					QTextStream{ stdout } << "ATTENDED_TOUR_SHOWN\n";
					QTextStream{ stdout }.flush();
					schedule_attended_tour_setup_look(aApplication);
					return;
				}
				*step = 2;
				return;
			}
			const auto index = static_cast<std::size_t>(*step - 2) / 3U;
			const auto phase = (*step - 2) % 3;
			if (index < stops.size()) {
				const auto& stop = stops[index];
				if (!idle) {
					return;
				}
				if (phase == 0) {
					if (!window.comparison_surface()->select_conversation_line(bpr::core::diff_side::right, stop.Line)) {
						return;
					}
					window.add_tour_stop_action()->trigger();
					++*step;
					return;
				}
				if (phase == 1) {
					if (shown.Draft->Stops.size() != index + 1U || editor->selected_stop() == nullptr) {
						return;
					}
					editor->stop_title()->setPlainText(stop.Title);
					++*step;
					return;
				}
				editor->stop_body()->setPlainText(stop.Body);
				++*step;
				return;
			}
			if (*step == 2 + static_cast<int>(stops.size()) * 3) {
				if (!idle) {
					return;
				}
				// The first stop is accepted; the second is the one being written.
				editor->outline()->setCurrentRow(0, QItemSelectionModel::ClearAndSelect);
				if (auto* const ready = editor->findChild<QPushButton*>(QStringLiteral("tourAccept")); ready != nullptr) {
					ready->click();
				}
				++*step;
				return;
			}
			if (!idle) {
				return;
			}
			timer->stop();
			timer->deleteLater();
			editor->outline()->setCurrentRow(1, QItemSelectionModel::ClearAndSelect);
			QCoreApplication::processEvents();
			if (const auto root = qEnvironmentVariable("BPR_ATTENDED_TOUR_RENDER"); !root.isEmpty()) {
				if (qEnvironmentVariable("BPR_ATTENDED_TOUR_THEME") == QStringLiteral("dark")) {
					static_cast<void>(bpr::app::detail::github_application_fixture_access::apply_appearance_gesture(aApplication, bpr::core::appearance_mode::dark, 4U));
				}
				QCoreApplication::processEvents();
				static_cast<void>(window.grab().save(root + QStringLiteral("/app-tour-route.png"), "PNG"));
				window.open_tour_tab();
				QCoreApplication::processEvents();
				static_cast<void>(window.grab().save(root + QStringLiteral("/app-tour-tab.png"), "PNG"));
			}
			QTextStream{ stdout } << "ATTENDED_TOUR_SHOWN\n";
			QTextStream{ stdout }.flush();
			if (then) {
				then();
			}
		});
		timer->start();
	}

	// [[BPR-2676]]. `--attended-tour-moved-look`: on tour-moved-v1
	// with review.cpp open, a tour of three stops is written, accepted and
	// published to the fixture through the tab's own gestures; the fixture's
	// push then arrives with the read that follows a publication, or by
	// Refresh. GitHub's side of that push is set as GitHub leaves it: the
	// comment on lines that only moved follows them, the comments on the
	// edited and the removed line are outdated. The tour's tab is left in
	// front for the person. Nothing leaves the machine.
	// With BPR_ATTENDED_TOUR_UPDATE set, a check then makes the update the
	// person is asked to make, through the same buttons: Keep on stop 2, Drop
	// stop 3 (its question answered Remove, [[BPR-2679]]), Publish update. It
	// prints ATTENDED_TOUR_UPDATE_PUBLISHED when the tour reads Published again.
	// [[BPR-2679]]. With BPR_ATTENDED_TOUR_UPDATE=fix the check takes the
	// agent's way instead: Fix 2 stops with the Fixture agent, Accept all 2
	// once its proposal waits, Publish update; it prints
	// ATTENDED_TOUR_FIX_PUBLISHED when the tour of three stops reads Published.
	// [[BPR-2680]]. `--attended-tour-leftover-look` (`aLeftover`): the same
	// tour is written and accepted, with no push to follow, and Publish meets
	// a review the account left pending on the stand-in GitHub (two comments,
	// no summary). The tab is left on the banner that says what to do, for
	// the person to choose; it prints ATTENDED_TOUR_LEFTOVER_SHOWN. With
	// BPR_ATTENDED_TOUR_LEFTOVER set to `discard` or `submit`, a check then
	// makes that choice through the banner's own buttons (Discard's question
	// answered with its red button) and prints
	// ATTENDED_TOUR_LEFTOVER_DISCARDED_PUBLISHED or
	// ATTENDED_TOUR_LEFTOVER_SUBMITTED_PUBLISHED once the tour reads Published
	// and the stand-in GitHub holds what that choice leaves.
	void schedule_attended_tour_moved_look(bpr::app::github_application& aApplication, std::shared_ptr<bpr::app::detail::review_submission_fixture_state> aServer, const bool aLeftover)
	{
		struct stop_text
		{
			int     First;
			int     Last;
			QString Title;
			QString Body;
		};
		static const auto moved = std::array{
			stop_text{ 1, 2, QStringLiteral("Lines that only move"), QStringLiteral("The push adds a line above these two. Their code is the same, one line down.") },
			stop_text{ 4, 5, QStringLiteral("Lines that move and change"), QStringLiteral("The push edits the first of these lines.") },
			stop_text{ 7, 7, QStringLiteral("A line that is removed"), QStringLiteral("The push takes this line out.") },
		};
		// The leftover look has no push: its tour is about the code as it is.
		static const auto steady = std::array{
			stop_text{ 1, 2, QStringLiteral("Where the snapshot starts"), QStringLiteral("These two values are read first. Everything after them is compared against them.") },
			stop_text{ 4, 5, QStringLiteral("The pair that is compared"), QStringLiteral("Line 5 and line 6 must stay in this order for the snapshot to be the same on every run.") },
			stop_text{ 7, 7, QStringLiteral("The value the test pins"), QStringLiteral("The test reads this one line. Please check that 28 is still what it expects.") },
		};
		const auto& stops = aLeftover ? steady : moved;
		auto* const timer = new QTimer{ &aApplication.window() };
		timer->setInterval(60);
		const auto step    = std::make_shared<int>(0);
		const auto ticks   = std::make_shared<int>(0);
		const auto settled = std::make_shared<int>(0);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, &stops, timer, step, ticks, settled, aLeftover, server = std::move(aServer), alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			auto&       window = aApplication.window();
			auto* const editor = window.tour_editor();
			// The steps: Prepare, three ticks a stop, then publication; a
			// check's own update starts at `rehearsal`.
			constexpr auto first     = 1 + static_cast<int>(moved.size()) * 3;
			constexpr auto rehearsal = first + 10;
			if (++*ticks > 3'000) {
				timer->stop();
				timer->deleteLater();
				const auto* const status = editor->findChild<QLabel*>(QStringLiteral("tourPublicationStatus"));
				QTextStream{ stdout } << (aLeftover ? "ATTENDED_TOUR_LEFTOVER_FAILED" : *step < rehearsal ? "ATTENDED_TOUR_MOVED_FAILED"
																										  : "ATTENDED_TOUR_UPDATE_FAILED")
									  << ":timeout:step=" << *step << ':' << (status != nullptr ? status->text() : QString{ }) << '\n';
				QTextStream{ stdout }.flush();
				return;
			}
			const auto& shown  = editor->shown();
			const auto  idle   = shown.Draft && !shown.Loading && !shown.Saving;
			const auto  button = [editor](const char* aName) { return editor->findChild<QPushButton*>(QString::fromLatin1(aName)); };
			// One stop, three ticks: its lines and Add stop, its title, its text.
			const auto write = [&](const std::size_t aIndex, const int aPhase) {
				const auto& stop = stops[aIndex];
				if (aPhase == 0) {
					auto* const surface = window.comparison_surface();
					if (!surface->select_conversation_line(bpr::core::diff_side::right, static_cast<std::uint32_t>(stop.First))) {
						return false;
					}
					auto* const pane   = surface->right_pane();
					auto        cursor = pane->textCursor();
					cursor.setPosition(pane->document()->findBlockByNumber(stop.First).position());
					cursor.setPosition(pane->document()->findBlockByNumber(stop.Last).position() + 1, QTextCursor::KeepAnchor);
					pane->setTextCursor(cursor);
					window.add_tour_stop_action()->trigger();
					return true;
				}
				if (aPhase == 1) {
					if (shown.Draft->Stops.size() != aIndex + 1U || editor->selected_stop() == nullptr) {
						return false;
					}
					editor->stop_title()->setPlainText(stop.Title);
					return true;
				}
				editor->stop_body()->setPlainText(stop.Body);
				return true;
			};
			// Accept, one stop a tick: each is the author's, saved before the next.
			const auto accepted = [&] {
				for (const auto& stop : shown.Draft->Stops) {
					if (!bpr::core::tour_stop_accepted(*shown.Draft, stop)) {
						editor->accept_stop(stop.Id);
						return false;
					}
				}
				return true;
			};
			if (*step == 0) {
				// The file the reveal opens is on screen first.
				if (!window.prepare_tour_action()->isEnabled() || shown.Loading || !window.comparison_surface()->select_conversation_line(bpr::core::diff_side::right, static_cast<std::uint32_t>(stops.front().First))) {
					return;
				}
				// [[BPR-2680]]. The reveal that opened the file says so on its
				// own timer; the tour's tab waits for it, or the reveal would
				// find the tour in front and never report the file shown.
				if (aLeftover && ++*settled < 20) {
					return;
				}
				window.prepare_tour_action()->trigger();
				*step = 1;
				return;
			}
			if (!idle) {
				return;
			}
			if (*step < first) {
				*step += write(static_cast<std::size_t>(*step - 1) / 3U, (*step - 1) % 3) ? 1 : 0;
				return;
			}
			const auto& draft = *shown.Draft;
			if (*step == first) {
				if (accepted()) {
					editor->show_publication(true);
					button("tourPreparePublication")->click();
					++*step;
				}
				return;
			}
			if (*step == first + 1) {
				if (button("tourPublish")->isEnabled()) {
					if (aLeftover) {
						// The review the account left pending is on GitHub
						// before Publish is pressed, and is found by its first read.
						const auto lock        = std::scoped_lock{ server->Mutex };
						server->StagedConflict = true;
					}
					button("tourPublish")->click();
					++*step;
				}
				return;
			}
			if (aLeftover) {
				const auto chosen  = qEnvironmentVariable("BPR_ATTENDED_TOUR_LEFTOVER");
				const auto offered = [&](const char* aName) {
					auto* const control = button(aName);
					return control != nullptr && control->isVisibleTo(editor) && control->isEnabled() ? control : nullptr;
				};
				if (*step == first + 2) {
					if (offered("tourBannerSubmitPending") == nullptr || offered("tourBannerDiscardPending") == nullptr || offered("tourBannerOpenPending") == nullptr) {
						return;
					}
					{
						const auto lock = std::scoped_lock{ server->Mutex };
						if (server->StagedWrites != 0U || server->LeftoverSubmits != 0U || server->LeftoverDiscards != 0U) {
							return;
						}
					}
					// Held while the tab is shown: the events below run this timer too.
					*step = rehearsal - 1;
					window.open_tour_tab();
					QCoreApplication::processEvents();
					// The tab opens on the stop written last; the person is to
					// meet the banner, as an author who has just pressed Publish does.
					if (auto* const scroll = editor->findChild<QScrollArea*>(QStringLiteral("workbenchTourScroll")); scroll != nullptr) {
						if (auto* const banner = editor->findChild<QWidget*>(QStringLiteral("tourPublicationBanner")); banner != nullptr) {
							scroll->ensureWidgetVisible(banner, 0, 24);
							QCoreApplication::processEvents();
						}
					}
					if (const auto root = qEnvironmentVariable("BPR_ATTENDED_TOUR_RENDER"); !root.isEmpty()) {
						static_cast<void>(window.grab().save(root + QStringLiteral("/app-tour-leftover.png"), "PNG"));
					}
					QTextStream{ stdout } << "ATTENDED_TOUR_LEFTOVER_SHOWN\n";
					QTextStream{ stdout }.flush();
					if (chosen != QStringLiteral("discard") && chosen != QStringLiteral("submit")) {
						timer->stop();
						timer->deleteLater();
						return;
					}
					*ticks = 0;
					*step  = rehearsal;
					return;
				}
				if (*step == rehearsal - 1) {
					return;
				}
				const auto discarding = chosen == QStringLiteral("discard");
				if (*step == rehearsal) {
					if (auto* const control = offered(discarding ? "tourBannerDiscardPending" : "tourBannerSubmitPending"); control != nullptr) {
						control->click();
						++*step;
					}
					return;
				}
				if (*step == rehearsal + 1 && discarding) {
					// Discard asks first; the check answers with the red button.
					if (auto* const question = editor->discard_pending_question(); question != nullptr && question->isVisible()) {
						if (const auto root = qEnvironmentVariable("BPR_ATTENDED_TOUR_RENDER"); !root.isEmpty()) {
							static_cast<void>(question->grab().save(root + QStringLiteral("/app-tour-leftover-question.png"), "PNG"));
						}
						question->confirm_button()->click();
						++*step;
					}
					return;
				}
				if (editor->head().State != bpr::core::tour_head_state::published || !draft.Remote) {
					return;
				}
				{
					const auto lock = std::scoped_lock{ server->Mutex };
					if (server->StagedCreates != 1U || server->StagedSubmits != 1U || server->LeftoverDiscards != (discarding ? 1U : 0U) || server->LeftoverSubmits != (discarding ? 0U : 1U)) {
						return;
					}
				}
				timer->stop();
				timer->deleteLater();
				if (const auto root = qEnvironmentVariable("BPR_ATTENDED_TOUR_RENDER"); !root.isEmpty()) {
					QCoreApplication::processEvents();
					static_cast<void>(window.grab().save(root + (discarding ? QStringLiteral("/app-tour-leftover-discarded.png") : QStringLiteral("/app-tour-leftover-submitted.png")), "PNG"));
				}
				QTextStream{ stdout } << (discarding ? "ATTENDED_TOUR_LEFTOVER_DISCARDED_PUBLISHED\n" : "ATTENDED_TOUR_LEFTOVER_SUBMITTED_PUBLISHED\n");
				QTextStream{ stdout }.flush();
				return;
			}
			if (*step == first + 2) {
				if (!draft.Remote || !std::ranges::all_of(draft.Stops, [](const auto& aStop) { return aStop.Remote.has_value(); })) {
					return;
				}
				{
					const auto lock                                           = std::scoped_lock{ server->Mutex };
					server->PushedComments[draft.Stops[0].Remote->DatabaseId] = { .Outdated = false, .Shift = 1 };
					server->PushedComments[draft.Stops[1].Remote->DatabaseId] = { .Outdated = true };
					server->PushedComments[draft.Stops[2].Remote->DatabaseId] = { .Outdated = true };
				}
				editor->show_publication(false);
				*ticks = 0;
				++*step;
				return;
			}
			// The read after a publication brings the push; Refresh does when it has not.
			if (*step == first + 3 && !draft.ObservedHead) {
				if (*ticks > 100 && window.github_refresh_action()->isEnabled()) {
					window.github_refresh_action()->trigger();
					++*step;
				}
				return;
			}
			if (*step < rehearsal - 1) {
				const auto update = bpr::core::plan_tour_head_update(draft);
				if (!draft.ObservedHead || !update.Moved || update.Uncompared != 0U || update.Deciding != 2U) {
					return;
				}
				// Held while the tab is shown: the events below run this timer too.
				*step = rehearsal - 1;
				window.open_tour_tab();
				QCoreApplication::processEvents();
				if (const auto root = qEnvironmentVariable("BPR_ATTENDED_TOUR_RENDER"); !root.isEmpty()) {
					static_cast<void>(window.grab().save(root + QStringLiteral("/app-tour-moved.png"), "PNG"));
				}
				QTextStream{ stdout } << "ATTENDED_TOUR_MOVED_SHOWN\n";
				QTextStream{ stdout }.flush();
				if (qEnvironmentVariableIsEmpty("BPR_ATTENDED_TOUR_UPDATE")) {
					timer->stop();
					timer->deleteLater();
					return;
				}
				*ticks = 0;
				*step  = rehearsal;
				return;
			}
			const auto choice = [&](const char* aName, const std::size_t aIndex) { return editor->findChild<QPushButton*>(QString::fromLatin1(aName) + QString::number(draft.Stops[aIndex].Id.value())); };
			if (*step == rehearsal - 1) {
				return;
			}
			// [[BPR-2679]]. The agent's way keeps all three stops; by hand, stop 3 is dropped.
			const auto fixing = qEnvironmentVariable("BPR_ATTENDED_TOUR_UPDATE") == QStringLiteral("fix");
			const auto kept   = fixing ? std::size_t{ 3U } : std::size_t{ 2U };
			if (*step == rehearsal && fixing) {
				if (auto* const fix = button("tourMovedFix"); fix != nullptr && fix->isVisibleTo(editor) && fix->isEnabled()) {
					fix->click();
					++*step;
				}
				return;
			}
			if (*step == rehearsal + 1 && fixing) {
				// The Fixture agent's proposal for both stops, accepted as one edit.
				if (auto* const all = button("tourMovedFixAll"); all != nullptr && all->isVisibleTo(editor) && all->isEnabled() && editor->tour_fix().Proposal && editor->tour_fix().Proposal->Stops.size() == 2U) {
					all->click();
					++*step;
				}
				return;
			}
			if (*step == rehearsal) {
				if (auto* const keep = choice("tourMovedKeep", 1U); keep != nullptr) {
					keep->click();
					++*step;
				}
				return;
			}
			if (*step == rehearsal + 1) {
				// Drop stop asks first; the check answers Remove.
				if (auto* const question = editor->remove_question(); question != nullptr) {
					if (auto* const yes = question->findChild<QAction*>(QStringLiteral("tourStopRemoveYes")); yes != nullptr) {
						yes->trigger();
						question->close();
						++*step;
					}
				} else if (auto* const drop = bpr::core::tour_stop_accepted(draft, draft.Stops[1]) ? choice("tourMovedDrop", 2U) : nullptr; drop != nullptr && *ticks % 10 == 0) {
					drop->click();
				}
				return;
			}
			if (*step == rehearsal + 2) {
				// Publish update…, the title row's own button, once nothing blocks it.
				if (auto* const update = button("tourHeadUpdate"); draft.Stops.size() == kept && update != nullptr && update->isEnabled()) {
					update->click();
					*ticks = 0;
					++*step;
				}
				return;
			}
			if (*step == rehearsal + 3) {
				// The section previews by itself or on Preview; then Publish update.
				if (button("tourPublish")->isEnabled()) {
					button("tourPublish")->click();
					++*step;
				} else if (*ticks == 40 && button("tourPreparePublication")->isVisibleTo(editor) && button("tourPreparePublication")->isEnabled()) {
					button("tourPreparePublication")->click();
				}
				return;
			}
			if (editor->head().State != bpr::core::tour_head_state::published || draft.Stops.size() != kept) {
				return;
			}
			timer->stop();
			timer->deleteLater();
			QTextStream{ stdout } << (fixing ? "ATTENDED_TOUR_FIX_PUBLISHED\n" : "ATTENDED_TOUR_UPDATE_PUBLISHED\n");
			QTextStream{ stdout }.flush();
		});
		timer->start();
	}

	// [[BPR-2458]]. `--attended-drawer-context-look`: on conventional-comments-v1,
	// after `--attended-tour-look` has written its private tour, the Fixture
	// agent reviews the pull request and its report opens. The window is left
	// in Review with three document tabs (the file, the tour, the report) and
	// the report in front, so the person meets the drawer with the report's
	// chats alone and changes tabs from there. Nothing reaches GitHub.
	void schedule_attended_drawer_context_look(bpr::app::github_application& aApplication)
	{
		auto* const timer = new QTimer{ &aApplication.window() };
		timer->setInterval(100);
		const auto step  = std::make_shared<int>(0);
		const auto ticks = std::make_shared<int>(0);
		const auto turns = std::make_shared<std::size_t>(0U);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, step, ticks, turns, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			auto&      window = aApplication.window();
			const auto done   = [timer](const QString& aLine) {
				timer->stop();
				timer->deleteLater();
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
			};
			if (++*ticks > 1'800) {
				done(QStringLiteral("ATTENDED_DRAWER_CONTEXT_FAILED:timeout:step=%1").arg(*step));
				return;
			}
	#if defined(BPR_AGENT_INTEGRATIONS)
			auto* const tab = window.agent_tab();
			if (*step == 0) {
				// Open Agent beside the tour's tab brings the file's tab in
				// front, with the Agent beside it.
				window.open_agent_action()->trigger();
				*step = 1;
				return;
			}
			if (*step == 1) {
				if (window.tour_tab_shown() || tab->state() == bpr::qt::agent_tab_state::working || !tab->ask_button()->isEnabled()) {
					return;
				}
				*turns = tab->turn_count();
				tab->send_prompt(QStringLiteral("Review this pull request"));
				*step = 2;
				return;
			}
			if (*step == 2) {
				if (tab->turn_count() <= *turns || tab->state() == bpr::qt::agent_tab_state::working) {
					return;
				}
				const auto* const card = tab->turn_report_card(tab->turn_count() - 1U);
				auto* const       open = card != nullptr ? card->findChild<QPushButton*>(QStringLiteral("agentTurnReportOpen")) : nullptr;
				if (open == nullptr || card->isHidden()) {
					return;
				}
				open->click();
				*step = 3;
				return;
			}
			if (!window.report_shown()) {
				return;
			}
			window.choose_modality(bpr::qt::review_modality::review);
			QCoreApplication::processEvents();
			const auto tabs = window.drawer_tabs();
			if (tabs.Context != bpr::core::drawer_context::report || !tabs.holds(bpr::core::drawer_tab::chats) || tabs.Count != 1U) {
				done(QStringLiteral("ATTENDED_DRAWER_CONTEXT_FAILED:tabs:context=%1:count=%2").arg(QString::fromLatin1(QByteArrayView{ bpr::core::stable_name(tabs.Context) })).arg(tabs.Count));
				return;
			}
			if (const auto root = qEnvironmentVariable("BPR_ATTENDED_DRAWER_CONTEXT_RENDER"); !root.isEmpty()) {
				static_cast<void>(window.grab().save(root + QStringLiteral("/app-drawer-context-report.png"), "PNG"));
			}
			done(QStringLiteral("ATTENDED_DRAWER_CONTEXT_SHOWN:documents=%1").arg(window.document_tabs()->tabs().size()));
	#else
			static_cast<void>(window);
			static_cast<void>(turns);
			done(QStringLiteral("ATTENDED_DRAWER_CONTEXT_FAILED:no-agent-integrations"));
	#endif
		});
		timer->start();
	}

	// [[BPR-2458]]. `--attended-tour-follower-look`: on returning-review-v1,
	// whose viewer did not open the pull request, the fixture serves a tour
	// the pull request's author published (three stops). Once the file shows
	// and the tour is found, the drawer's Tour tab loads it and arrives at
	// its first stop, so the person meets the follower as a reviewer does:
	// no Edit tour, no Accept. Nothing reaches GitHub.
	void schedule_attended_tour_follower_look(bpr::app::github_application& aApplication)
	{
		auto* const timer = new QTimer{ &aApplication.window() };
		timer->setInterval(100);
		const auto step  = std::make_shared<int>(0);
		const auto ticks = std::make_shared<int>(0);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, step, ticks, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			auto&       window = aApplication.window();
			auto* const editor = window.tour_editor();
			const auto  done   = [timer](const QString& aLine) {
				timer->stop();
				timer->deleteLater();
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
			};
			if (++*ticks > 1'200) {
				done(QStringLiteral("ATTENDED_TOUR_FOLLOWER_FAILED:timeout:step=%1").arg(*step));
				return;
			}
			const auto& shown = editor->shown();
			if (*step == 0) {
				if (shown.Loading || shown.Offered == nullptr) {
					return;
				}
				if (window.tour_writing_offered()) {
					done(QStringLiteral("ATTENDED_TOUR_FOLLOWER_FAILED:the-viewer-is-the-author"));
					return;
				}
				window.follow_tour();
				*step = 1;
				return;
			}
			if (*step == 1) {
				auto* const load = editor->findChild<QPushButton*>(QStringLiteral("tourImport"));
				if (load == nullptr || !load->isVisible() || !load->isEnabled()) {
					return;
				}
				load->click();
				*step = 2;
				return;
			}
			if (*step == 2) {
				if (shown.Loading || !shown.Draft || !shown.Draft->Remote || shown.Draft->Stops.empty()) {
					return;
				}
				editor->go_to_stop(shown.Draft->Stops.front().Id);
				*step = 3;
				return;
			}
			if (editor->selected_stop() == nullptr || window.tour_drawer_content() != bpr::core::tour_drawer_content::follower || !editor->isVisible()) {
				return;
			}
			QCoreApplication::processEvents();
			if (const auto root = qEnvironmentVariable("BPR_ATTENDED_TOUR_FOLLOWER_RENDER"); !root.isEmpty()) {
				static_cast<void>(window.grab().save(root + QStringLiteral("/app-tour-follower.png"), "PNG"));
			}
			done(QStringLiteral("ATTENDED_TOUR_FOLLOWER_SHOWN:stops=%1:read-only=%2:edit-tour=%3")
					 .arg(shown.Draft->Stops.size())
					 .arg(shown.Draft->ReadOnly ? 1 : 0)
					 .arg(editor->edit_tour_button() != nullptr && editor->edit_tour_button()->isVisible() ? 1 : 0));
		});
		timer->start();
	}

	#if defined(BPR_AGENT_INTEGRATIONS)
	// BPR-2115. A fixture ACP turn populates the normal History menu before
	// the reviewer opens the frozen build. No installed agent is used.
	void schedule_attended_session_titles(bpr::app::github_application& aApplication)
	{
		using access = bpr::app::detail::github_application_fixture_access;
		enum class stage { install,
						   check,
						   ask,
						   show };
		auto* const timer   = new QTimer{ &aApplication.window() };
		const auto  started = automated_clock::now();
		aApplication.window().open_agent_question();
		timer->setInterval(100);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, started, step = stage::install, alive = aApplication.liveness()]() mutable {
			if (alive.expired()) {
				return;
			}
			const auto finish = [timer](const QString& aLine) {
				QTextStream out{ stdout };
				out << aLine << '\n';
				out.flush();
				timer->stop();
				timer->deleteLater();
			};
			auto&       window = aApplication.window();
			auto* const tab    = window.agent_tab();
			auto* const agents = window.agent_programs();
			auto* const setup  = window.agent_setup();
			const auto  name   = QStringLiteral("Fixture agent (History)");
			if (automated_clock::now() - started > std::chrono::seconds{ 180 }) {
				finish(QStringLiteral("ATTENDED_SESSION_TITLE_FAILED:stage=%1:%2").arg(static_cast<int>(step)).arg(tab->send_refusal_text()));
				return;
			}
			if (step == stage::install) {
				if (!setup->projection().Detected || setup->projection().Detecting || setup->projection().Checking || setup->projection().Preferences.Agents.empty()) {
					return;
				}
				if (std::ranges::none_of(setup->projection().Preferences.Agents, [&](const bpr::core::agent_entry& aEntry) { return QString::fromStdString(aEntry.Name) == name; })) {
					auto entry      = bpr::core::preset_agent_entry(bpr::core::setup_agent::antigravity_cli, bpr::core::codex_protocol_choice::app_server, AttendedSessionTitlesAgent);
					entry.Name      = name.toStdString();
					const auto kept = agents->entry_editor();
					agents->set_editor([entry](const bpr::core::agent_entry&, QWidget*) { return std::optional{ entry }; });
					agents->add_agent(bpr::core::setup_agent::antigravity_cli);
					agents->set_editor(kept);
				}
				step = stage::check;
				return;
			}
			auto* const picker = window.agent_panel()->profile_selector();
			const auto  index  = picker->findText(name);
			if (step == stage::check) {
				if (index < 0 || !agents->check_button()->isEnabled()) {
					return;
				}
				agents->check_button()->click();
				window.open_agent_question();
				picker->setCurrentIndex(index);
				step = stage::ask;
				return;
			}
			if (step == stage::ask) {
				if (setup->projection().Checking || !tab->ready_to_send()) {
					return;
				}
				if (tab->turn_count() == 0U) {
					tab->question_editor()->setPlainText(QStringLiteral("What changed in the way the renderer retries?"));
					if (!tab->ask_button()->isEnabled()) {
						return;
					}
					tab->ask_button()->click();
				}
				step = stage::show;
				return;
			}
			if (tab->turn_count() == 0U || tab->turn_outcome(0) != bpr::core::agent_turn_outcome::answered || !access::agent_invocation_evidence(aApplication).Quiescent) {
				return;
			}
			auto* const button = tab->history_button();
			auto* const menu   = button->menu();
			const auto  render = qEnvironmentVariable("BPR_ATTENDED_SESSION_TITLES_RENDER");
			if (!menu->isVisible()) {
				if (!render.isEmpty()) {
					QT_WARNING_PUSH
					QT_WARNING_DISABLE_DEPRECATED
					QApplication::setActiveWindow(&window);
					QT_WARNING_POP
					menu->setAttribute(Qt::WA_DontShowOnScreen);
				}
				menu->popup(button->mapToGlobal(QPoint{ 0, button->height() }));
				return;
			}
			const auto labels = menu->findChildren<QLabel*>(QStringLiteral("agentSessionTitle"));
			if (std::ranges::none_of(labels, [menu](const QLabel* aLabel) {
					return aLabel->isVisibleTo(menu) && aLabel->text() == QStringLiteral("Review the renderer & retry paths");
				})) {
				return;
			}
			if (!render.isEmpty()) {
				static_cast<void>(menu->grab().save(render, "PNG"));
			}
			finish(QStringLiteral("ATTENDED_SESSION_TITLE_SHOWN:Review the renderer & retry paths"));
		});
		timer->start();
	}

	// [[BPR-2177]]. `BPR_ATTENDED_FIXTURE_AGENT_CHECK=1`: once the file shows,
	// the build proves a look gets the fixture agent's answer to everything it
	// offers. Look ask-v004 (owner, 2026-11-14: "still doesnt work") failed on
	// What changed since my review, a tool-free run, while the check had asked
	// only What could this change break?; so it asks everything, as a person
	// would and before the Agent tab was ever opened: the line-6 chip set,
	// What changed first (the look's path), then every quick ask the review
	// bar, the file and a thread offer (more than five runs confirmed), a
	// typed question with the line chip, a second one in the same
	// conversation, and two asks queued at once. Every turn must be answered.
	// `BPR_ATTENDED_FOOTER_SHOT=FILE` saves the window after What changed. A
	// freeze's `--check` and `fixture_agent_every_ask` read the line.
	// [[BPR-2239]]. The asks are made at the look's own file. What changed
	// since my review is the look's own path only at the next push
	// (`aAtNextPush`), where it must be offered; a look on a file with no push
	// has no review to return to, so it is skipped and named in `skipped=`.
	void schedule_attended_fixture_agent_check(bpr::app::github_application& aApplication, std::string aPath, const bool aAtNextPush)
	{
		using access = bpr::app::detail::github_application_fixture_access;
		struct ask_step
		{
			QString Name;
			/// Presses it; false while it is not offered yet.
			std::function<bool()> Press;
			/// Turns it must add at least.
			std::size_t Turns = 1U;
		};
		struct check_state
		{
			std::vector<ask_step>       Steps;
			std::size_t                 Next           = 0U;
			bool                        Planned        = false;
			bool                        Waiting        = false;
			std::size_t                 TurnsBefore    = 0U;
			std::uint64_t               LaunchesBefore = 0U;
			int                         Calm           = 0;
			automated_clock::time_point StepStarted;
			automated_clock::time_point Tried;
			QStringList                 Asked;
			QStringList                 Skipped;
			QStringList                 Menus;
			bool                        Report = false;
			QString                     Footer;
		};
		auto* const timer   = new QTimer{ &aApplication.window() };
		const auto  started = automated_clock::now();
		auto        state   = std::make_shared<check_state>();
		timer->setInterval(100);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, started, state, path = std::move(aPath), aAtNextPush, alive = aApplication.liveness()]() mutable {
			if (alive.expired()) {
				return;
			}
			auto&       window = aApplication.window();
			auto* const tab    = window.agent_tab();
			auto* const picker = window.agent_panel()->profile_selector();
			const auto  finish = [timer](const QString& aLine) {
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
				timer->stop();
				timer->deleteLater();
			};
			const auto flat = [](QString aText) { return aText.left(240).replace(QLatin1Char('\n'), QLatin1Char(' ')); };
			const auto step = state->Next < state->Steps.size() ? state->Steps[state->Next].Name : QStringLiteral("plan");
			if (automated_clock::now() - started > std::chrono::seconds{ 300 } || (state->Waiting && automated_clock::now() - state->StepStarted > std::chrono::seconds{ 90 })) {
				const auto* const setup = window.agent_setup();
				const auto        last  = tab->turn_count() > 0U ? tab->turn_count() - 1U : 0U;
				finish(QStringLiteral("ATTENDED_FIXTURE_AGENT_FAILED:timeout:step=%1:setup=%2:picker=%3:turns=%4:queue=%5:answer=%6")
						   .arg(step, setup != nullptr ? QString::fromUtf8(bpr::core::stable_name(setup->projection().Step).data()) : QStringLiteral("none"), picker->currentText())
						   .arg(tab->turn_count())
						   .arg(flat(tab->queue_note()->text()), tab->turn_count() > 0U ? flat(tab->turn_answer(last)) : QString{ }));
				return;
			}
			// The line chip's line: line 6 of the next push's renderer.cpp,
			// and the first line of any other look's file.
			const auto line = aAtNextPush ? 6U : 1U;
			if (!state->Planned) {
				if (!picker->currentText().startsWith(QStringLiteral("Fixture agent")) || !window.go_to_file_line(QString::fromStdString(path), line, false)) {
					return;
				}
				// Look ask-v005 (owner: "I don't know why it says setup agent
				// on launch if the agent is already set up"): at launch the
				// footer shows the agent and offers no setup.
				auto* const launchFooter = window.agent_footer_widget();
				if (launchFooter == nullptr || launchFooter->picker()->isHidden() || launchFooter->settings_button()->isVisibleTo(launchFooter)) {
					if (automated_clock::now() - started > std::chrono::seconds{ 20 }) {
						finish(QStringLiteral("ATTENDED_FIXTURE_AGENT_FAILED:setup-offered-at-launch:footer=%1").arg(launchFooter != nullptr ? launchFooter->settings_button()->text() : QString{ }));
					}
					return;
				}
				const auto pressRow = [&window](bpr::qt::ask_menu_button* aButton, const QString& aRow) {
					return [&window, aButton, aRow]() {
						static_cast<void>(window);
						aButton->refresh_menu();
						auto* const row = aButton->menu() != nullptr ? aButton->menu()->findChild<QAction*>(aRow) : nullptr;
						if (row == nullptr || !row->isEnabled()) {
							return false;
						}
						row->trigger();
						return true;
					};
				};
				const auto rowsOf = [](const QMenu& aMenu) {
					auto rows = std::vector<std::pair<QString, std::size_t>>{ };
					for (auto* const action : aMenu.actions()) {
						if (action->objectName().startsWith(QStringLiteral("quickAsk_")) && action->isEnabled()) {
							// One turn a press: Was this addressed? at a file or the
							// pull request is one ask about all its threads.
							rows.emplace_back(action->objectName(), 1U);
						}
					}
					return rows;
				};
				auto* const review = window.review_ask_button();
				auto* const file   = window.file_ask_button();
				review->refresh_menu();
				file->refresh_menu();
				// The look's own path first.
				const auto changed = QStringLiteral("quickAsk_agent-tab.what-changed_pull-request");
				state->Steps.push_back({ .Name = QStringLiteral("review bar: What changed since my review"), .Press = pressRow(review, changed) });
				for (const auto& [row, each] : rowsOf(*review->menu())) {
					if (row != changed) {
						state->Steps.push_back({ .Name = QStringLiteral("review bar: ") + row, .Press = pressRow(review, row), .Turns = each });
					}
				}
				for (const auto& [row, each] : rowsOf(*file->menu())) {
					state->Steps.push_back({ .Name = QStringLiteral("file: ") + row, .Press = pressRow(file, row), .Turns = each });
				}
				auto thread   = window.ask_request(bpr::core::quick_ask_anchor::thread);
				thread.Thread = QStringLiteral("review-thread:PRRT_cc_2");
				QMenu threadMenu;
				window.fill_quick_ask(threadMenu, thread);
				for (const auto& [row, each] : rowsOf(threadMenu)) {
					state->Steps.push_back({ .Name = QStringLiteral("thread: ") + row, .Press = [&window, thread, row]() {
												QMenu menu;
												window.fill_quick_ask(menu, thread);
												auto* const action = menu.findChild<QAction*>(row);
												if (action == nullptr || !action->isEnabled()) {
													return false;
												}
												action->trigger();
												return true;
											} });
				}
				const auto typed = [&aApplication, &window, path, line](const QString& aText) {
					return [&aApplication, &window, path, line, aText]() {
						window.open_agent_question();
						auto* const chat = access::side_chat_panel(aApplication);
						if (chat == nullptr || !window.go_to_file_line(QString::fromStdString(path), line, false)) {
							return false;
						}
						chat->composer()->setPlainText(aText);
						QCoreApplication::processEvents();
						if (!chat->send_action()->isEnabled()) {
							return false;
						}
						chat->send_action()->trigger();
						return true;
					};
				};
				state->Steps.push_back({ .Name = QStringLiteral("typed with the line chip"), .Press = typed(QStringLiteral("What does this line do?")) });
				state->Steps.push_back({ .Name = QStringLiteral("typed again in the same conversation"), .Press = typed(QStringLiteral("And why was it changed?")) });
				state->Steps.push_back({ .Name = QStringLiteral("two queued at once"), .Press = [pressRow, review, file]() {
											return pressRow(review, QStringLiteral("quickAsk_agent-tab.what-could-break_pull-request"))() && pressRow(file, QStringLiteral("quickAsk_agent-tab.explain-file_file"))();
										},
										 .Turns = 2U });
				state->Planned = true;
				if (window.width() < 1440) {
					window.resize(1440, 900);
				}
				if (const auto shots = qEnvironmentVariable("BPR_ATTENDED_SHOT_DIR"); !shots.isEmpty()) {
					// The window lays itself out at its new size first.
					for (auto pass = 0; pass < 5; ++pass) {
						QCoreApplication::processEvents();
					}
					static_cast<void>(window.grab().save(shots + QStringLiteral("/launch.png")));
				}
				return;
			}
			const auto evidence = access::agent_invocation_evidence(aApplication);
			if (!state->Waiting) {
				if (state->Next == state->Steps.size()) {
					// The look's picture of Settings > Appearance's report
					// colours, the six roles filtered.
					if (const auto shots = qEnvironmentVariable("BPR_ATTENDED_SHOT_DIR"); !shots.isEmpty()) {
						window.open_settings(bpr::qt::settings_page::appearance);
						QCoreApplication::processEvents();
						if (auto* const appearance = window.appearance_settings(); appearance != nullptr && appearance->colours() != nullptr && window.settings() != nullptr) {
							appearance->colours()->apply_filter(QStringLiteral("Report"));
							window.settings()->resize(1180, 980);
							for (auto pass = 0; pass < 5; ++pass) {
								QCoreApplication::processEvents();
							}
							for (auto* parent = appearance->colours()->parentWidget(); parent != nullptr; parent = parent->parentWidget()) {
								if (auto* const scroll = qobject_cast<QScrollArea*>(parent); scroll != nullptr) {
									scroll->ensureWidgetVisible(appearance->colours(), 0, 0);
									scroll->verticalScrollBar()->setValue(std::min(scroll->verticalScrollBar()->maximum(), scroll->verticalScrollBar()->value() + 420));
									break;
								}
							}
							for (auto pass = 0; pass < 5; ++pass) {
								QCoreApplication::processEvents();
							}
							static_cast<void>(window.settings()->grab().save(shots + QStringLiteral("/appearance-report-colours.png")));
							appearance->colours()->apply_filter({ });
							window.settings()->hide();
						}
					}
					auto* const footer = window.agent_footer_widget();
					state->Footer      = footer != nullptr && footer->picker() != nullptr ? footer->picker()->property("agentRunSettingsText").toString() : QString{ };
					finish(QStringLiteral("ATTENDED_FIXTURE_AGENT_ANSWERED:%1:footer=%2:asks=%3:skipped=%4:report=%5:menus=%6")
							   .arg(picker->currentText(), state->Footer)
							   .arg(state->Asked.size())
							   .arg(state->Skipped.join(QLatin1Char(',')))
							   .arg(state->Report ? 1 : 0)
							   .arg(state->Menus.size()));
					return;
				}
				auto& next = state->Steps[state->Next];
				if (tab->state() == bpr::qt::agent_tab_state::working || !evidence.Quiescent) {
					return;
				}
				state->TurnsBefore    = tab->turn_count();
				state->LaunchesBefore = evidence.AgentProcessLauncherInvocations;
				if (state->Tried == automated_clock::time_point{ }) {
					state->Tried = automated_clock::now();
				}
				if (!next.Press()) {
					// Not offered yet (What changed waits for the commits since
					// the review): tried again for a while. The look's own
					// path is never skipped.
					if (automated_clock::now() - state->Tried < std::chrono::seconds{ 20 }) {
						return;
					}
					if (state->Next == 0U && aAtNextPush) {
						finish(QStringLiteral("ATTENDED_FIXTURE_AGENT_FAILED:not-offered:step=%1").arg(next.Name));
						return;
					}
					state->Skipped << next.Name;
					state->Tried = { };
					++state->Next;
					return;
				}
				state->Tried       = { };
				state->Waiting     = true;
				state->Calm        = 0;
				state->StepStarted = automated_clock::now();
				return;
			}
			auto&      current = state->Steps[state->Next];
			const auto settled = tab->state() != bpr::qt::agent_tab_state::working && evidence.Quiescent && tab->queue_note()->text().isEmpty()
				&& tab->turn_count() >= state->TurnsBefore + current.Turns;
			state->Calm = settled ? state->Calm + 1 : 0;
			if (state->Calm < 10) {
				return;
			}
			// Look ask-v007: an answer that is a report shows its attachment
			// row (What changed, Explain this file, What could this change
			// break?, and Was this addressed? about several threads).
			// The first step, What changed, is named for the person.
			const auto reported = state->Next == 0U || current.Name.contains(QStringLiteral("what-changed")) || current.Name.contains(QStringLiteral("explain-file"))
				|| current.Name.contains(QStringLiteral("what-could-break")) || current.Name.contains(QStringLiteral("was-addressed_pull-request"))
				|| current.Name.contains(QStringLiteral("was-addressed_file")) || current.Name.contains(QStringLiteral("review-pull-request"))
				|| current.Name.contains(QStringLiteral("review-open-file"));
			if (reported && tab->turn_count() > state->TurnsBefore) {
				const auto* const card = tab->turn_report_card(tab->turn_count() - 1U);
				if (card == nullptr || card->isHidden()) {
					finish(QStringLiteral("ATTENDED_FIXTURE_AGENT_FAILED:no-report:step=%1:answer=%2").arg(current.Name, flat(tab->turn_answer(tab->turn_count() - 1U))));
					return;
				}
				// [[BPR-2239]]. A report was answered as one, What changed or
				// (on a look with no push) the first other report.
				state->Report = true;
			}
			for (auto turn = state->TurnsBefore; turn < tab->turn_count(); ++turn) {
				if (!tab->turn_footer(turn).contains(QStringLiteral("answered"))) {
					finish(QStringLiteral("ATTENDED_FIXTURE_AGENT_FAILED:unanswered:step=%1:turn=%2:footer=%3:answer=%4").arg(current.Name).arg(turn).arg(flat(tab->turn_footer(turn)), flat(tab->turn_answer(turn))));
					return;
				}
			}
			// `BPR_ATTENDED_SHOT_DIR=DIR`: pictures of the window at the
			// look's moments, for the look's candidates.
			const auto shots = qEnvironmentVariable("BPR_ATTENDED_SHOT_DIR");
			const auto shoot = [&window, &shots](const QString& aName) {
				if (!shots.isEmpty()) {
					static_cast<void>(window.grab().save(shots + QLatin1Char('/') + aName));
				}
			};
			if (state->Next == 0U) {
				auto* const card = tab->turn_report_card(tab->turn_count() - 1U);
				state->Report    = card != nullptr && !card->isHidden();
				if (const auto shot = qEnvironmentVariable("BPR_ATTENDED_FOOTER_SHOT"); !shot.isEmpty()) {
					static_cast<void>(window.grab().save(shot));
				}
				shoot(QStringLiteral("what-changed.png"));
				// Look ask-v005: a report's tab has no file Ask; the file's
				// tab has it again.
				if (auto* const open = card != nullptr ? card->findChild<QPushButton*>(QStringLiteral("agentTurnReportOpen")) : nullptr; open != nullptr) {
					open->click();
					QCoreApplication::processEvents();
					if (!window.report_shown() || window.file_ask_button()->isVisible()) {
						finish(QStringLiteral("ATTENDED_FIXTURE_AGENT_FAILED:report-tab:shown=%1:file-ask=%2").arg(window.report_shown() ? 1 : 0).arg(window.file_ask_button()->isVisible() ? 1 : 0));
						return;
					}
					shoot(QStringLiteral("report-tab.png"));
					// The report's menu, open, for the look's pictures.
					if (auto* const report = window.report_view(); report != nullptr && !shots.isEmpty()) {
						report->open_menu();
						QCoreApplication::processEvents();
						auto picture = window.grab();
						auto painter = QPainter{ &picture };
						painter.drawPixmap(window.mapFromGlobal(report->popover()->mapToGlobal(QPoint{ 0, 0 })), report->popover()->grab());
						painter.end();
						static_cast<void>(picture.save(shots + QStringLiteral("/report-menu.png")));
						report->popover()->close();
						QCoreApplication::processEvents();
					}
					static_cast<void>(window.go_to_file_line(QString::fromStdString(path), line, false));
					QCoreApplication::processEvents();
					if (window.report_shown() || !window.file_ask_button()->isVisible()) {
						finish(QStringLiteral("ATTENDED_FIXTURE_AGENT_FAILED:file-tab:file-ask=%1").arg(window.file_ask_button()->isVisible() ? 1 : 0));
						return;
					}
					shoot(QStringLiteral("file-tab.png"));
				}
			}
			if (current.Name.contains(QStringLiteral("was-addressed_pull-request"))) {
				shoot(QStringLiteral("addressed-pull-request.png"));
			}
			// Look ask-v008 ("the hamburger menu navigation doesn't work"):
			// every report's menu, each section chosen with Return, brings
			// that section's heading to the top of the pane.
			if (reported && current.Turns == 1U) {
				const auto* const card   = tab->turn_report_card(tab->turn_count() - 1U);
				auto* const       open   = card != nullptr ? card->findChild<QPushButton*>(QStringLiteral("agentTurnReportOpen")) : nullptr;
				auto* const       report = window.report_view();
				if (open == nullptr || report == nullptr) {
					finish(QStringLiteral("ATTENDED_FIXTURE_AGENT_FAILED:report-menu:step=%1:no-report-row").arg(current.Name));
					return;
				}
				open->click();
				QCoreApplication::processEvents();
				// docs/design/report-templates-v1 and v2: every report keeps to
				// its template, so every one is dressed.
				if (!report->dressed_shown() || report->dressed().Sections.empty()) {
					finish(QStringLiteral("ATTENDED_FIXTURE_AGENT_FAILED:not-dressed:step=%1").arg(current.Name));
					return;
				}
				// [[BPR-2219]], look review-report-v002 (the title read "I'll
				// start with the brief ... Now I'll write up the review.# Review
				// of #21"): no word the agent said while it worked is in the
				// report's title, its summary or the card's row.
				{
					const auto  noted = [](const QString& aText) { return aText.contains(QStringLiteral("I'll start with")) || aText.contains(QStringLiteral("write up the review")) || aText.contains(QStringLiteral("# ")); };
					auto* const named = open->findChild<QLabel*>(QStringLiteral("agentTurnReportTitle"));
					if (noted(report->title()) || noted(QString::fromStdString(report->dressed().Summary)) || (named != nullptr && noted(named->text()))) {
						finish(QStringLiteral("ATTENDED_FIXTURE_AGENT_FAILED:notes-in-report:step=%1:title=%2").arg(current.Name, report->title().left(160)));
						return;
					}
				}
				// Look report-templates-v003: every code block of the report is
				// the Agent tab's own code box (its Copy and Wrap, its syntax
				// colours), shown over its place, numbered unless a suggestion.
				{
					auto blocks = std::size_t{ 0U };
					for (const auto& section : report->dressed().Sections) {
						for (const auto& item : section.Items) {
							blocks += static_cast<std::size_t>(std::ranges::count_if(item.Body, [](const bpr::core::dressed_block& aBlock) {
								return aBlock.Kind == bpr::core::dressed_block_kind::code || aBlock.Kind == bpr::core::dressed_block_kind::suggestion;
							}));
						}
					}
					const auto& views = report->code_views();
					// A box takes its width when its reader is laid out, a pass
					// after the page; it is given the passes a person's eye is.
					const auto boxed = [&views] {
						return std::ranges::all_of(views, [](bpr::qt::markdown_body_view* aView) {
							const auto boxes = aView->findChildren<QWidget*>(QStringLiteral("markdownCodeBlock"));
							return aView->isVisible() && aView->code_block_tools() && aView->height() > 20
								&& std::ranges::all_of(boxes, [aView](const QWidget* aBox) { return aBox->width() >= aView->width() - 2; });
						});
					};
					for (auto pass = 0; pass < 50 && !boxed(); ++pass) {
						QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
					}
					if (views.size() != blocks || !boxed()) {
						finish(QStringLiteral("ATTENDED_FIXTURE_AGENT_FAILED:report-code:step=%1:blocks=%2:boxes=%3").arg(current.Name).arg(blocks).arg(views.size()));
						return;
					}
				}
				// The look's pictures: each report as it opens, its code's syntax
				// colours given the moment they take to arrive.
				if (!shots.isEmpty()) {
					const auto until = automated_clock::now() + std::chrono::milliseconds{ 600 };
					while (automated_clock::now() < until) {
						QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
					}
				}
				{
					auto slug = current.Name.section(QLatin1Char{ '.' }, -1);
					slug.replace(QRegularExpression{ QStringLiteral("[^A-Za-z0-9_-]+") }, QStringLiteral("-"));
					shoot(QStringLiteral("report-%1.png").arg(state->Next == 0U ? QStringLiteral("what-changed") : slug));
				}
				auto sections = 0;
				while (sections < report->outline()->count() && !report->outline()->item(sections)->data(Qt::AccessibleTextRole).toString().isEmpty()) {
					++sections;
				}
				// Summary, then a row a section.
				for (auto section = sections - 1; section >= 0; --section) {
					report->open_menu();
					QCoreApplication::processEvents();
					report->outline()->setCurrentRow(section);
					QKeyEvent press{ QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier };
					QApplication::sendEvent(report->outline(), &press);
					QCoreApplication::processEvents();
					// [[BPR-2338]]. The section's item stands a line below the
					// pane's top, whole.
					const auto top = report->section_top(section);
					if (report->popover()->isVisible() || report->current_section() != section || (section > 0 && (top < report->jump_margin() || top > report->jump_margin() + 12))) {
						finish(QStringLiteral("ATTENDED_FIXTURE_AGENT_FAILED:report-menu:step=%1:section=%2:of=%3:top=%4:current=%5:open=%6")
								   .arg(current.Name)
								   .arg(section)
								   .arg(sections - 1)
								   .arg(top)
								   .arg(report->current_section())
								   .arg(report->popover()->isVisible() ? 1 : 0));
						return;
					}
				}
				if (sections < 2) {
					finish(QStringLiteral("ATTENDED_FIXTURE_AGENT_FAILED:report-menu:step=%1:no-sections").arg(current.Name));
					return;
				}
				state->Menus << current.Name;
				static_cast<void>(window.go_to_file_line(QString::fromStdString(path), line, false));
				QCoreApplication::processEvents();
			}
			state->Asked << current.Name;
			state->Waiting = false;
			++state->Next;
		});
		timer->start();
	}

	#endif

	#if defined(BPR_AGENT_INTEGRATIONS)
	// [[BPR-1594]]. `--attended-agent-look PATH`: on conventional-comments-v1,
	// once the file shows, ⌥⇧A opens the Agent tab and its review runs once
	// with the fixture agent named here, so the person sees its finding cards.
	// Nothing reaches GitHub.
	void schedule_attended_agent_look(bpr::app::github_application& aApplication)
	{
		auto* const timer = new QTimer{ &aApplication.window() };
		timer->setInterval(80);
		const auto step  = std::make_shared<int>(0);
		const auto ticks = std::make_shared<int>(0);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, step, ticks, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			auto&      window = aApplication.window();
			const auto done   = [timer](const QString& aLine) {
				timer->stop();
				timer->deleteLater();
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
			};
			if (++*ticks > 2'000) {
				done(QStringLiteral("ATTENDED_AGENT_FAILED:timeout:step=%1").arg(*step));
				return;
			}
			auto* const tab = window.agent_tab();
			// [[BPR-2061]]. An unfinished setup (the fixture `codex` found and
			// chosen) is finished as a person would: Check it works.
			if (*step == 0) {
				auto* const setup = window.agent_setup();
				window.open_agent_action()->trigger();
				if (setup != nullptr && setup->needed()) {
					auto* const check = setup->findChild<QPushButton*>(QStringLiteral("agentSetupCheck"));
					if (setup->projection().Step == bpr::core::setup_step::check && check != nullptr && check->isVisible() && check->isEnabled()) {
						check->click();
					}
					return;
				}
				if (window.agent_panel()->profile_selector()->count() == 0) {
					return;
				}
				// The fixture agent speaks Codex's JSON lines.
				if (const auto codex = window.agent_panel()->profile_selector()->findData(QVariant::fromValue<qulonglong>(bpr::core::codex_jsonl_profile_id.value())); codex >= 0) {
					window.agent_panel()->profile_selector()->setCurrentIndex(codex);
				}
				window.open_agent_action()->trigger();
				*step = 1;
				return;
			}
			if (*step == 1) {
				if (!window.agent_panel()->start_action()->isEnabled()) {
					return;
				}
				window.agent_panel()->start_action()->trigger();
				*step = 2;
				return;
			}
			if (*step == 2 && window.finding_queue()->finding_count() == 0U && tab->state() != bpr::qt::agent_tab_state::stopped) {
				return;
			}
			if (*step == 2) {
				tab->refresh();
				QCoreApplication::processEvents();
			}
			if (const auto root = qEnvironmentVariable("BPR_ATTENDED_AGENT_RENDER"); *step == 2 && !root.isEmpty()) {
				if (qEnvironmentVariable("BPR_ATTENDED_AGENT_THEME") == QStringLiteral("dark")) {
					static_cast<void>(bpr::app::detail::github_application_fixture_access::apply_appearance_gesture(aApplication, bpr::core::appearance_mode::dark, 4U));
				}
				QCoreApplication::processEvents();
				static_cast<void>(window.grab().save(root + QStringLiteral("/app-agent.png"), "PNG"));
			}
			// [[BPR-2061]]. `--attended-agent-draft-all-check`: once shown, a
			// course presses the reply's Draft all, reports what it says and
			// each card's state, then its Undo, as the person would. A look
			// for the person leaves both to them.
			if (*step == 2) {
				const auto shown = QStringLiteral("ATTENDED_AGENT_SHOWN:findings=%1").arg(window.finding_queue()->finding_count());
				// RFC-BPR-0127, owner look v005 ("There's a lot of overlap on
				// the UX here"). `--attended-agent-draft-first`: a course
				// presses Draft on the first card, as the person did, and
				// reports (and with the render root draws) the draft's
				// composer in Comments.
				if (QCoreApplication::arguments().contains(QStringLiteral("--attended-agent-draft-first"))) {
					QTextStream{ stdout } << shown << '\n';
					QTextStream{ stdout }.flush();
					*step  = 10;
					*ticks = 0;
					return;
				}
				if (!QCoreApplication::arguments().contains(QStringLiteral("--attended-agent-draft-all-check"))) {
					done(shown);
					return;
				}
				QTextStream{ stdout } << shown << '\n';
				QTextStream{ stdout }.flush();
				*step  = 3;
				*ticks = 0;
				return;
			}
			if (*step == 10 || *step == 11) {
				auto* const cards = window.conversation_panel()->cards();
				if (*step == 10) {
					const auto  found = tab->turn_cards(0U);
					auto* const draft = found.empty() ? nullptr : found.front()->findChild<QAbstractButton*>(QStringLiteral("agentFindingDraftComment"));
					if (draft == nullptr || !draft->isEnabled()) {
						return;
					}
					draft->click();
					*step = 11;
					return;
				}
				if (!cards->writing_draft() || cards->draft_editor() == nullptr || cards->draft_editor()->toPlainText().isEmpty()) {
					return;
				}
				QCoreApplication::processEvents();
				if (const auto root = qEnvironmentVariable("BPR_ATTENDED_AGENT_RENDER"); !root.isEmpty()) {
					static_cast<void>(window.grab().save(root + QStringLiteral("/app-agent-draft.png"), "PNG"));
					if (cards->open_card() != nullptr) {
						static_cast<void>(cards->open_card()->grab().save(root + QStringLiteral("/app-agent-draft-card.png"), "PNG"));
					}
				}
				done(QStringLiteral("ATTENDED_AGENT_DRAFT_OPEN:%1").arg(cards->draft_editor()->toPlainText().size()));
				return;
			}
			const auto last  = tab->turn_count() == 0U ? 0U : tab->turn_count() - 1U;
			auto*      press = tab->turn_draft_all_button(last);
			auto*      said  = tab->turn_draft_all_state(last);
			auto*      undo  = tab->turn_draft_all_undo(last);
			const auto cards = [tab] {
				auto states = QStringList{ };
				for (std::size_t index = 0U; index < tab->finding_cards().size(); ++index) {
					states << QString::number(static_cast<int>(tab->finding_card_state(index)));
				}
				return states.join(QLatin1Char{ ',' });
			};
			if (press == nullptr || said == nullptr || undo == nullptr) {
				done(QStringLiteral("ATTENDED_DRAFT_ALL_FAILED:no-row"));
				return;
			}
			if (*step == 3) {
				QTextStream{ stdout } << "ATTENDED_DRAFT_ALL_OFFERED:" << press->text() << ":visible=" << press->isVisible() << '\n';
				press->click();
				*step = 4;
				return;
			}
			if (*step == 4) {
				if (undo->isHidden() && (said->isHidden() || said->text().startsWith(QStringLiteral("Drafting")))) {
					return;
				}
				QTextStream{ stdout } << "ATTENDED_DRAFT_ALL_DONE:" << said->text() << ":cards=" << cards() << ":button=" << press->text() << ":agent_shown=" << tab->isVisible() << '\n';
				QTextStream{ stdout }.flush();
				if (undo->isHidden()) {
					done(QStringLiteral("ATTENDED_DRAFT_ALL_FAILED:no-undo"));
					return;
				}
				undo->click();
				*step = 5;
				return;
			}
			if (said->text().startsWith(QStringLiteral("Drafted")) || said->text().startsWith(QStringLiteral("Nothing drafted"))) {
				return;
			}
			done(QStringLiteral("ATTENDED_DRAFT_ALL_UNDONE:%1:cards=%2:button=%3").arg(said->text(), cards(), press->text()));
		});
		timer->start();
	}
	#endif

	#if defined(BPR_AGENT_INTEGRATIONS)
	// [[BPR-2005]], RFC-BPR-0103 AC09. `--attended-agent-helpers PATH`: once the
	// file shows, the Agent tab asks Review this pull request of the scripted
	// Claude named here, which replays installed Claude's own frames for a turn
	// with three background helpers, slowly, and goes quiet for over two
	// minutes before its last part, so the person sees the running block, the
	// quiet notice and the folded line. Nothing reaches GitHub.
	void schedule_attended_agent_helpers_look(bpr::app::github_application& aApplication)
	{
		auto* const timer = new QTimer{ &aApplication.window() };
		timer->setInterval(100);
		const auto step  = std::make_shared<int>(0);
		const auto ticks = std::make_shared<int>(0);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, step, ticks, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			auto&      window = aApplication.window();
			const auto done   = [timer](const QString& aLine) {
				timer->stop();
				timer->deleteLater();
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
			};
			if (++*ticks > 1'200) {
				done(QStringLiteral("ATTENDED_AGENT_HELPERS_FAILED:timeout:step=%1").arg(*step));
				return;
			}
			auto* const panel = window.agent_panel();
			auto* const tab   = window.agent_tab();
			if (*step == 0) {
				const auto claude = panel->profile_selector()->findData(QVariant::fromValue<qulonglong>(bpr::core::claude_stream_json_profile_id.value()));
				if (claude < 0) {
					return;
				}
				panel->profile_selector()->setCurrentIndex(claude);
				window.open_agent_action()->trigger();
				*step = 1;
				return;
			}
			if (*step == 1) {
				if (tab->state() == bpr::qt::agent_tab_state::working) {
					return;
				}
				tab->send_prompt(QStringLiteral("Review this pull request"));
				*step = 2;
				return;
			}
			auto* const block = tab->turn_count() > 0U ? tab->turn_activity(tab->turn_count() - 1U) : nullptr;
			if (block == nullptr || block->helper_rows() == 0) {
				return;
			}
			done(QStringLiteral("ATTENDED_AGENT_HELPERS_SHOWN:rows=%1").arg(block->helper_rows()));
		});
		timer->start();
	}
	#endif

	#if defined(BPR_AGENT_INTEGRATIONS)
	// [[BPR-1879]]. `--attended-repository-look`: once the file shows, the
	// Agent tab opens on its setup's Repository step, where no clone is
	// linked, so the person sees the choice: Link your clone, Keep a clone for
	// me and the weakest. A fixture course keeps a clone as a rehearsal.
	// With BPR_ATTENDED_REPOSITORY_RENDER set (the look's own offscreen
	// check), the window is drawn there, Keep a clone is chosen and pressed,
	// and the window is drawn again while it downloads.
	void schedule_attended_repository_look(bpr::app::github_application& aApplication)
	{
		auto* const timer = new QTimer{ &aApplication.window() };
		timer->setInterval(100);
		const auto step  = std::make_shared<int>(0);
		const auto ticks = std::make_shared<int>(0);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, step, ticks, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			auto&      window = aApplication.window();
			const auto root   = qEnvironmentVariable("BPR_ATTENDED_REPOSITORY_RENDER");
			const auto done   = [timer](const QString& aLine) {
				timer->stop();
				timer->deleteLater();
				QTextStream{ stdout } << aLine << '\n';
				QTextStream{ stdout }.flush();
			};
			if (++*ticks > 1'200) {
				if (!root.isEmpty()) {
					static_cast<void>(window.grab().save(root + QStringLiteral("/app-repository-timeout.png"), "PNG"));
				}
				done(QStringLiteral("ATTENDED_REPOSITORY_FAILED:timeout:step=%1").arg(*step));
				return;
			}
			auto* const setup = static_cast<QWidget*>(window.agent_setup());
			if (*step == 0) {
				window.open_agent_action()->trigger();
				*step = 1;
				return;
			}
			if (*step == 1) {
				if (setup->findChild<QWidget*>(QStringLiteral("agentSetupLinkCard")) == nullptr) {
					// A fresh fixture profile has no agent chosen yet: the first
					// one found is chosen, so the look reaches the Repository step.
					if (auto* const next = setup->findChild<QPushButton*>(QStringLiteral("agentSetupContinue")); next != nullptr && next->isEnabled()) {
						next->click();
					} else if (auto* const first = setup->findChild<QWidget*>(QStringLiteral("agentSetupAgentRow")); first != nullptr && *ticks % 10 == 0) {
						const auto centre  = QPointF{ first->rect().center() };
						auto       press   = QMouseEvent{ QEvent::MouseButtonPress, centre, first->mapToGlobal(centre), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier };
						auto       release = QMouseEvent{ QEvent::MouseButtonRelease, centre, first->mapToGlobal(centre), Qt::LeftButton, Qt::NoButton, Qt::NoModifier };
						QCoreApplication::sendEvent(first, &press);
						QCoreApplication::sendEvent(first, &release);
					}
					return;
				}
				QCoreApplication::processEvents();
				if (root.isEmpty()) {
					done(QStringLiteral("ATTENDED_REPOSITORY_SHOWN"));
					return;
				}
				static_cast<void>(window.grab().save(root + QStringLiteral("/app-repository.png"), "PNG"));
				auto* const keep = setup->findChild<QWidget*>(QStringLiteral("agentSetupKeepCard"));
				if (keep == nullptr) {
					done(QStringLiteral("ATTENDED_REPOSITORY_FAILED:no-keep-card"));
					return;
				}
				const auto centre  = QPointF{ keep->rect().center() };
				auto       press   = QMouseEvent{ QEvent::MouseButtonPress, centre, keep->mapToGlobal(centre), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier };
				auto       release = QMouseEvent{ QEvent::MouseButtonRelease, centre, keep->mapToGlobal(centre), Qt::LeftButton, Qt::NoButton, Qt::NoModifier };
				QCoreApplication::sendEvent(keep, &press);
				QCoreApplication::sendEvent(keep, &release);
				*step = 2;
				return;
			}
			if (*step == 2) {
				auto* const button = setup->findChild<QPushButton*>(QStringLiteral("agentSetupKeepClone"));
				if (button == nullptr) {
					return;
				}
				button->click();
				*ticks = 0;
				*step  = 3;
				return;
			}
			// Bytes arrive about twice a second; draw once a few have.
			if (setup->findChild<QWidget*>(QStringLiteral("agentSetupKeepBar")) == nullptr || *ticks < 25) {
				return;
			}
			static_cast<void>(window.grab().save(root + QStringLiteral("/app-repository-downloading.png"), "PNG"));
			const auto alone = setup->findChild<QWidget*>(QStringLiteral("agentSetupLinkCard")) == nullptr && setup->findChild<QWidget*>(QStringLiteral("agentSetupPrivateCopyCard")) == nullptr
				&& setup->findChild<QWidget*>(QStringLiteral("agentSetupPullRequestOnlyCard")) == nullptr;
			done(QStringLiteral("ATTENDED_REPOSITORY_DOWNLOADING:alone=%1").arg(alone ? 1 : 0));
		});
		timer->start();
	}
	#endif

	// [[BPR-1084]] and [[BPR-1085]]. `--attended-preflight-look`: on
	// conventional-comments-v1, once the file is shown, a new blocking comment
	// carrying a suggested change is written on a head line through the
	// window's own Comment action, so its suggestion mark shows beside
	// Publish (`native`). `text-only` writes one the fixture refuses an inline
	// comment for and presses Publish once: the fixture's synthetic 422 comes
	// back, the text is kept and the mark says text only. `review` then opens
	// Compose review, whose preflight counts the two blocking threads the
	// launch staged as the fixture account's own and the unsent draft. Nothing
	// reaches GitHub; one line says where it got.
	void schedule_attended_preflight_look(bpr::app::github_application& aApplication, std::string aLook)
	{
		const auto  refused = aLook == "text-only";
		const auto  body    = refused ? std::string{ "issue (blocking): Clamp the width to one pixel. BPR-1084 off-hunk\n\n```suggestion\n\tconst auto width = std::max(1, requested);\n\treturn width;\n```\n" }
									  : std::string{ "issue (blocking): Clamp the width to one pixel.\n\n```suggestion\n\tconst auto width = std::max(1, requested);\n\treturn width;\n```\n" };
		auto* const timer   = new QTimer{ &aApplication.window() };
		timer->setInterval(50);
		const auto started   = std::make_shared<automated_clock::time_point>(automated_clock::now());
		const auto published = std::make_shared<bool>(false);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, started, published, refused, body, look = std::move(aLook), alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			const auto finish = [timer](const QString& aLine) {
				QTextStream{ stdout } << aLine << '\n';
				timer->stop();
				timer->deleteLater();
			};
			if (automated_clock::now() - *started > std::chrono::seconds{ 60 }) {
				finish(QStringLiteral("ATTENDED_LOOK_FAILED:timeout"));
				return;
			}
			auto&       window = aApplication.window();
			const auto* mark   = window.review_editor()->suggestion_mark_widget();
			const auto  shown  = [&window, mark] { return mark != nullptr && mark->isVisibleTo(window.review_editor()) ? mark->property("suggestionApplicability").toString() : QStringLiteral("hidden"); };
			if (!*published) {
				switch (bpr::app::detail::github_application_fixture_access::seed_attended_comment_draft(aApplication, bpr::core::diff_side::right, body)) {
				case bpr::app::detail::fixture_file_reveal_result::pending:
					return;
				case bpr::app::detail::fixture_file_reveal_result::failed:
					finish(QStringLiteral("ATTENDED_LOOK_FAILED:draft"));
					return;
				case bpr::app::detail::fixture_file_reveal_result::shown:
					break;
				}
				if (refused) {
					if (!window.review_editor()->publish_action()->isEnabled()) {
						return;
					}
					window.review_editor()->publish_action()->trigger();
					*published = true;
					return;
				}
			} else if (shown() != QStringLiteral("textual_only")) {
				return;
			}
			if (look == "review") {
				window.open_review_composition();
				QCoreApplication::processEvents();
				finish(QStringLiteral("ATTENDED_LOOK_SHOWN:review:mark=%1:chip=%2").arg(shown(), window.review_submission_editor_view()->preflight_button()->toolTip().replace(QLatin1Char{ '\n' }, QStringLiteral(" / "))));
				return;
			}
			finish(QStringLiteral("ATTENDED_LOOK_SHOWN:%1:mark=%2").arg(QString::fromStdString(look), shown()));
		});
		timer->start();
	}

	// [[BPR-1091]]. `--attended-workshop-agent`: once the file is shown, a
	// labelled question is written on a head line through the window's own
	// Comment action, Review feedback's guidance is customized on the shipped
	// Settings row (the label helper is on), and Clarify is pressed once. The
	// fixture agent named on the command line answers with a blocking issue,
	// so the workshop's before, after and candidate line are on screen when
	// the person looks. Nothing reaches GitHub; one line says where it got.
	void schedule_attended_workshop_look(bpr::app::github_application& aApplication)
	{
	#if defined(BPR_AGENT_INTEGRATIONS)
		enum class step : std::uint8_t {
			draft,
			guidance,
			saved,
			press,
			convert,
			proposal,
		};
		struct look_state
		{
			step                        Step = step::draft;
			automated_clock::time_point Started;
			bool                        Themed = false;
		};
		static constexpr auto original = std::string_view{ "question: Is the exhausted retry budget reported to the caller?" };
		static constexpr auto guidance = std::string_view{ "Label every comment. State a blocking problem plainly rather than asking about it." };
		auto                  state    = std::make_shared<look_state>(look_state{ .Started = automated_clock::now() });
		auto* const           timer    = new QTimer{ &aApplication.window() };
		timer->setInterval(50);
		QObject::connect(timer, &QTimer::timeout, timer, [&aApplication, timer, state, alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			const auto finish = [timer](const QString& aLine) {
				QTextStream{ stdout } << aLine << '\n';
				timer->stop();
				timer->deleteLater();
			};
			if (automated_clock::now() - state->Started > std::chrono::seconds{ 90 }) {
				const auto* const shown   = aApplication.window().review_editor();
				const auto        finding = bpr::app::detail::github_application_fixture_access::agent_finding_evidence(aApplication);
				const auto        invoked = bpr::app::detail::github_application_fixture_access::agent_invocation_evidence(aApplication);
				finish(QStringLiteral("ATTENDED_WORKSHOP_FAILED:timeout:step=%1:%2:pending=%3:bound=%4:starts=%5:panel=%6")
						   .arg(static_cast<int>(state->Step))
						   .arg(shown != nullptr ? shown->workshop_operation_text() : QString{ })
						   .arg(QString::fromStdString(finding.WorkshopPendingOperation))
						   .arg(finding.WorkshopPendingSessionBound ? 1 : 0)
						   .arg(invoked.Statistics.ProcessStarts)
						   .arg(QString::fromStdString(finding.AgentPanelStatusText)));
				return;
			}
			auto&       window = aApplication.window();
			auto* const editor = window.review_editor();
			auto* const hooks  = window.flow_editor();
			auto* const text   = hooks != nullptr ? hooks->findChild<QPlainTextEdit*>(QStringLiteral("writingHookInstructions")) : nullptr;
			auto* const save   = hooks != nullptr ? hooks->findChild<QPushButton*>(QStringLiteral("writingHookSave")) : nullptr;
			auto* const source = hooks != nullptr ? hooks->findChild<QLabel*>(QStringLiteral("writingHookBadge")) : nullptr;
			auto* const scope  = hooks != nullptr ? hooks->findChild<QLabel*>(QStringLiteral("writingHookScope")) : nullptr;
			if (editor == nullptr || hooks == nullptr || text == nullptr || save == nullptr || source == nullptr || scope == nullptr) {
				finish(QStringLiteral("ATTENDED_WORKSHOP_FAILED:surfaces"));
				return;
			}
			switch (state->Step) {
			case step::draft:
				// An offscreen look at the result in a named appearance, for
				// the person preparing the session; a person's look leaves
				// the appearance alone.
				if (const auto theme = qEnvironmentVariable("BPR_ATTENDED_WORKSHOP_THEME"); !theme.isEmpty() && !state->Themed) {
					state->Themed = bpr::app::detail::github_application_fixture_access::apply_appearance_gesture(
						aApplication, theme == QStringLiteral("dark") ? bpr::core::appearance_mode::dark : bpr::core::appearance_mode::light, 4U);
					return;
				}
				switch (bpr::app::detail::github_application_fixture_access::seed_attended_comment_draft(aApplication, bpr::core::diff_side::right, std::string{ original })) {
				case bpr::app::detail::fixture_file_reveal_result::pending:
					return;
				case bpr::app::detail::fixture_file_reveal_result::failed:
					finish(QStringLiteral("ATTENDED_WORKSHOP_FAILED:draft"));
					return;
				case bpr::app::detail::fixture_file_reveal_result::shown:
					break;
				}
				hooks->select_row(static_cast<int>(bpr::core::flow_prompt::workshop_labels));
				state->Step = step::guidance;
				return;
			case step::guidance:
				if (!scope->text().contains(QStringLiteral("uses this prompt now"))) {
					return;
				}
				text->setPlainText(QString::fromUtf8(guidance.data(), static_cast<qsizetype>(guidance.size())));
				save->click();
				state->Step = step::saved;
				return;
			case step::saved:
				if (source->text().startsWith(QStringLiteral("Changed from built-in"))) {
					state->Step = step::press;
				}
				return;
			case step::press:
				if (editor->clarify_action() == nullptr || !editor->clarify_action()->isEnabled()) {
					return;
				}
				editor->clarify_action()->trigger();
				state->Step = step::convert;
				return;
			case step::convert:
				// The turn's answer arrives as a finding; converting it, on the
				// queue as a reviewer would, puts the proposal beside the draft.
				if (auto* const queue = bpr::app::detail::github_application_fixture_access::finding_queue(aApplication); queue != nullptr && queue->finding_count() != 0U) {
					queue->select(0U);
					if (auto* const convert = queue->action(bpr::qt::finding_queue_action::convert_to_draft_comment); convert != nullptr && convert->isEnabled()) {
						convert->trigger();
						state->Step = step::proposal;
					}
				}
				return;
			case step::proposal:
				if (!editor->shown_proposal().has_value()) {
					if (editor->workshop_operation_text().startsWith(QStringLiteral("No revision"))) {
						finish(QStringLiteral("ATTENDED_WORKSHOP_FAILED:press:%1").arg(editor->workshop_operation_text()));
					}
					return;
				}
				if (const auto render = qEnvironmentVariable("BPR_ATTENDED_WORKSHOP_RENDER"); !render.isEmpty()) {
					QCoreApplication::processEvents();
					static_cast<void>(window.grab().save(render));
					static_cast<void>(editor->grab().save(render + QStringLiteral(".editor.png")));
				}
				finish(QStringLiteral("ATTENDED_WORKSHOP_SHOWN:%1").arg(editor->workshop_candidate()->text()));
				return;
			}
		});
		timer->start();
	#else
		static_cast<void>(aApplication);
		QTextStream{ stdout } << "ATTENDED_WORKSHOP_FAILED:agent-integrations-disabled\n";
	#endif
	}

	// [[BPR-1083]]. One tick of the label-authoring course; ends the run when
	// the course does.
	void advance_label_authoring_probe(
		bpr::app::github_application& aApplication,
		automated_run&                aRun)
	{
		if (aRun.CancelFirstBaseNumbering && !aRun.BaseNumberingCancellationArmed) {
			bpr::app::detail::github_application_fixture_access::cancel_base_numbering_answers(aApplication, 1U);
			aRun.BaseNumberingCancellationArmed = true;
		}
		if (std::exchange(aRun.StaleBaseNumbering, false)) {
			bpr::app::detail::github_application_fixture_access::stale_base_numbering_question(aApplication);
		}
		const auto result = bpr::app::detail::github_application_fixture_access::exercise_label_authoring(
			aApplication, aRun.LabelAuthoringEvidenceDirectory, aRun.LineDraftCourse);
		aRun.LabelAuthoringDiagnostic = bpr::app::detail::github_application_fixture_access::label_authoring_diagnostic(aApplication);
		if (result == bpr::app::detail::label_authoring_probe_result::pending) {
			return;
		}
		aRun.LabelAuthoringEvidence = bpr::app::detail::github_application_fixture_access::label_authoring_evidence(aApplication);
		aRun.LabelAuthoringPassed   = result == bpr::app::detail::label_authoring_probe_result::passed;
		if (!aRun.LabelAuthoringPassed) {
			fail_automated_run(aApplication, aRun);
			return;
		}
		aRun.PresentationPassed = true;
		transition_to_shutdown(aApplication, aRun);
	}

	// [[BPR-1326]]. One tick of the published-comment file-switch course.
	void advance_published_file_switch_probe(
		bpr::app::github_application& aApplication,
		automated_run&                aRun)
	{
		const auto result = bpr::app::detail::github_application_fixture_access::exercise_published_file_switch(
			aApplication, aRun.PublishedFileSwitchTiming);
		aRun.PublishedFileSwitchDiagnostic = bpr::app::detail::github_application_fixture_access::published_file_switch_diagnostic(aApplication);
		if (result == bpr::app::detail::published_file_switch_probe_result::pending) {
			return;
		}
		aRun.PublishedFileSwitchEvidence = bpr::app::detail::github_application_fixture_access::published_file_switch_evidence(aApplication);
		aRun.PublishedFileSwitchPassed   = result == bpr::app::detail::published_file_switch_probe_result::passed;
		if (!aRun.PublishedFileSwitchPassed) {
			fail_automated_run(aApplication, aRun);
			return;
		}
		aRun.PresentationPassed = true;
		transition_to_shutdown(aApplication, aRun);
	}

	// [[BPR-1374]]. One tick of the unsent-reply course.
	void advance_reply_draft_course(
		bpr::app::github_application& aApplication,
		automated_run&                aRun)
	{
		const auto result = bpr::app::detail::github_application_fixture_access::exercise_reply_draft(
			aApplication, *aRun.ReplyDraftCourse);
		aRun.ReplyDraftDiagnostic = bpr::app::detail::github_application_fixture_access::reply_draft_diagnostic(aApplication);
		if (result == bpr::app::detail::reply_draft_probe_result::pending) {
			return;
		}
		aRun.ReplyDraftEvidence = bpr::app::detail::github_application_fixture_access::reply_draft_evidence(aApplication);
		aRun.ReplyDraftPassed   = result == bpr::app::detail::reply_draft_probe_result::passed;
		if (!aRun.ReplyDraftPassed) {
			fail_automated_run(aApplication, aRun);
			return;
		}
		aRun.PresentationPassed = true;
		transition_to_shutdown(aApplication, aRun);
	}

	// RFC-BPR-0124 ([[BPR-2112]]). One tick of the Push and post replies
	// course through the application's own GitHub steps.
	void advance_feedback_response_course(
		bpr::app::github_application& aApplication,
		automated_run&                aRun)
	{
		const auto result               = bpr::app::detail::github_application_fixture_access::exercise_feedback_response(aApplication);
		aRun.FeedbackResponseDiagnostic = bpr::app::detail::github_application_fixture_access::feedback_response_diagnostic(aApplication);
		if (result == bpr::app::detail::feedback_response_probe_result::pending) {
			return;
		}
		aRun.FeedbackResponseEvidence = bpr::app::detail::github_application_fixture_access::feedback_response_evidence(aApplication);
		aRun.FeedbackResponsePassed   = result == bpr::app::detail::feedback_response_probe_result::passed;
		if (!aRun.FeedbackResponsePassed) {
			fail_automated_run(aApplication, aRun);
			return;
		}
		aRun.PresentationPassed = true;
		transition_to_shutdown(aApplication, aRun);
	}

	// [[BPR-1345]]. One tick of the start-a-review course.
	void advance_start_review_course(
		bpr::app::github_application& aApplication,
		automated_run&                aRun)
	{
		const auto result = bpr::app::detail::github_application_fixture_access::exercise_start_review(
			aApplication, *aRun.StartReviewCourse);
		aRun.StartReviewDiagnostic = bpr::app::detail::github_application_fixture_access::start_review_diagnostic(aApplication);
		if (result == bpr::app::detail::start_review_probe_result::pending) {
			return;
		}
		aRun.StartReviewEvidence = bpr::app::detail::github_application_fixture_access::start_review_evidence(aApplication);
		aRun.StartReviewPassed   = result == bpr::app::detail::start_review_probe_result::passed;
		if (!aRun.StartReviewPassed) {
			fail_automated_run(aApplication, aRun);
			return;
		}
		aRun.PresentationPassed = true;
		transition_to_shutdown(aApplication, aRun);
	}

	// [[BPR-1478]]. One tick of the course in which a reread lands just
	// after the reviewer picks another file.
	// [[BPR-1862]]. One tick of the draft-delete course.
	void advance_draft_delete_course(
		bpr::app::github_application& aApplication,
		automated_run&                aRun)
	{
		using access               = bpr::app::detail::github_application_fixture_access;
		const auto result          = access::exercise_draft_delete(aApplication, *aRun.DraftDeleteCourse);
		aRun.DraftDeleteDiagnostic = access::draft_delete_diagnostic(aApplication);
		if (result == bpr::app::detail::draft_delete_probe_result::pending) {
			return;
		}
		aRun.DraftDeleteEvidence = access::draft_delete_evidence(aApplication);
		aRun.DraftDeletePassed   = result == bpr::app::detail::draft_delete_probe_result::passed;
		if (!aRun.DraftDeletePassed) {
			fail_automated_run(aApplication, aRun);
			return;
		}
		aRun.PresentationPassed = true;
		transition_to_shutdown(aApplication, aRun);
	}

	void advance_refresh_pick_course(
		bpr::app::github_application& aApplication,
		automated_run&                aRun)
	{
		using access               = bpr::app::detail::github_application_fixture_access;
		const auto result          = access::exercise_refresh_pick(aApplication, *aRun.RefreshPickCourse);
		aRun.RefreshPickDiagnostic = access::refresh_pick_diagnostic(aApplication);
		if (result == bpr::app::detail::refresh_pick_probe_result::pending) {
			return;
		}
		aRun.RefreshPickEvidence = access::refresh_pick_evidence(aApplication);
		aRun.RefreshPickPassed   = result == bpr::app::detail::refresh_pick_probe_result::passed;
		if (!aRun.RefreshPickPassed) {
			fail_automated_run(aApplication, aRun);
			return;
		}
		aRun.PresentationPassed = true;
		transition_to_shutdown(aApplication, aRun);
	}

	// [[BPR-1331]]. One tick of the private progress course across a push.
	void advance_review_progress_push_probe(
		bpr::app::github_application& aApplication,
		automated_run&                aRun)
	{
		using access                      = bpr::app::detail::github_application_fixture_access;
		const auto state                  = access::exercise_review_progress_push(aApplication, *aRun.ReviewProgressPushProbe);
		aRun.ReviewProgressPushMarks      = access::review_progress_push_marks(aApplication);
		aRun.ReviewProgressPushDiagnostic = access::review_progress_push_diagnostic(aApplication);
		if (state == bpr::app::detail::review_progress_push_result::pending) {
			return;
		}
		aRun.ReviewProgressPushPassed = state == bpr::app::detail::review_progress_push_result::passed;
		if (!aRun.ReviewProgressPushPassed) {
			fail_automated_run(aApplication, aRun);
			return;
		}
		aRun.PresentationPassed = true;
		transition_to_shutdown(aApplication, aRun);
	}

	void advance_uiforetw_selected_diff_probe(
		bpr::app::github_application& aApplication,
		automated_run&                aRun)
	{
		const auto outcome = bpr::app::detail::github_application_fixture_access::
			exercise_uiforetw_selected_diff(aApplication);
		aRun.UIforEtwSelectedDiffEvidence = bpr::app::detail::
			github_application_fixture_access::uiforetw_selected_diff_evidence(
				aApplication);
		if (outcome
			== bpr::app::detail::uiforetw_selected_diff_probe_result::pending) {
			return;
		}
		aRun.UIforEtwSelectedDiffPassed = outcome
			== bpr::app::detail::uiforetw_selected_diff_probe_result::passed;
		if (!aRun.UIforEtwSelectedDiffPassed
			|| !aRun.UIforEtwSelectedDiffDirectory.has_value()
			|| !aRun.DiffEvidenceAppearance.has_value()) {
			fail_automated_run(aApplication, aRun);
			return;
		}
		aRun.UIforEtwSelectedDiffCaptured
			= bpr::app::detail::github_application_fixture_access::
				capture_uiforetw_selected_diff_evidence(
					aApplication,
					*aRun.UIforEtwSelectedDiffDirectory,
					*aRun.DiffEvidenceAppearance);
		aRun.PresentationPassed = aRun.UIforEtwSelectedDiffCaptured;
		if (aRun.PresentationPassed) {
			transition_to_shutdown(aApplication, aRun);
		} else {
			fail_automated_run(aApplication, aRun);
		}
	}
#endif

	void capture_automated_timeout_evidence(
		bpr::app::github_application& aApplication,
		automated_run&                aRun)
	{
		auto& window                 = aApplication.window();
		aRun.PresentationPassed      = false;
		aRun.FailedStage             = static_cast<int>(aRun.Stage);
		aRun.LastEpochStatus         = window.epoch_selectors()->status_text();
		aRun.LastEpochComparison     = window.epoch_selectors()->comparison_text();
		aRun.LastEpochLeft           = window.epoch_selectors()->left_oid_editor()->text();
		aRun.LastEpochRight          = window.epoch_selectors()->right_oid_editor()->text();
		aRun.LastEpochLeftRow        = window.epoch_selectors()->left_selector()->currentIndex();
		aRun.LastEpochRightRow       = window.epoch_selectors()->right_selector()->currentIndex();
		aRun.LastEpochCount          = window.epoch_selectors()->history_model()->epoch_count();
		aRun.LastEpochHistoryEnabled = window.epoch_selectors()->load_history_action()->isEnabled();
		aRun.LastEpochCoreStatus     = static_cast<int>(aApplication.status().EpochStatus);
#if defined(BPR_BUILD_TESTING)
		aRun.LastConversationRows       = window.conversation_model()->rowCount();
		aRun.LastConversationIdentities = fixture_conversation_identities(
			*window.conversation_model());
		aRun.LastConversationAnchor = window.conversation_panel()->anchor_line();
		aRun.LastConversationFileAnchored
			= window.conversation_panel()->anchor_file().has_value();
		aRun.LastConversationFileMatchesFixture
			= window.conversation_panel()->anchor_file()
			== std::optional{ bpr::core::file_identity_of("review.cpp") };
		if (aRun.Appearance.Enabled && !aRun.Appearance.StageEntered) {
			aRun.Appearance.SelectedDiffEvidence = bpr::app::detail::
				github_application_fixture_access::
					native_appearance_selected_diff_evidence(aApplication);
			if (aRun.Appearance.SelectedDiffResult
				== bpr::app::detail::
					native_appearance_selected_diff_probe_result::pending) {
				aRun.Appearance.PreconditionRefusal
					= native_appearance_precondition_refusal::
						selected_diff_budget_exhausted;
			} else if (aRun.Appearance.PreconditionRefusal
					   == native_appearance_precondition_refusal::none) {
				aRun.Appearance.PreconditionRefusal
					= native_appearance_precondition_refusal::
						automated_budget_exhausted;
			}
		}
		if (!aRun.Appearance.Enabled)
#endif
		{
			aRun.RenderSaved = save_render_evidence(
				window, aRun.RenderPath, aRun.RenderCollapsesFilesDrawer);
		}
		transition_to_shutdown(aApplication, aRun);
	}

	void schedule_automated_run(
		bpr::app::github_application&  aApplication,
		std::shared_ptr<automated_run> aRun)
	{
#if defined(BPR_BUILD_TESTING)
		if (aRun->Appearance.Enabled) {
			aRun->RenderSaved = false;
			QObject::connect(
				QGuiApplication::styleHints(),
				&QStyleHints::colorSchemeChanged,
				&aApplication.window(),
				[aRun](const Qt::ColorScheme aScheme) {
					aRun->Appearance.SignalObserved      = true;
					aRun->Appearance.ObservedColorScheme = aScheme;
					aRun->Appearance.SettleAttempts      = 0U;
					aRun->Appearance.GlobalPollTicks     = 0U;
				});
		}
#endif

		aRun->Started = automated_clock::now();

		auto tick = std::make_shared<std::function<void()>>();
		*tick     = [&aApplication, aRun, tick,
					 alive = aApplication.liveness()] {
			// A tick still armed when `exec()` returns is delivered by the pump
			// inside `~implementation`, at which point reaching into the
			// application reads off a null pointer. BPR-0217.
			if (alive.expired()) {
				return;
			}
			auto& window = aApplication.window();
			++aRun->Attempts;
			// One budget for the whole run rather than one per stage. What has
			// to be provably smaller than the harness `TIMEOUT` is the
			// process's own lifetime, and per-stage budgets sum: a run of
			// fourteen stages each allowed a minute is a run the harness kills
			// long before any single stage gives up.
			if (aRun->Stage != automated_run::stage::shutdown
				&& automated_clock::now() - aRun->Started
					> aRun->Budget) {
				aRun->BudgetExpired = true;
				capture_automated_timeout_evidence(aApplication, *aRun);
			}

			switch (aRun->Stage) {
			case automated_run::stage::start:
				// [[BPR-0797]]. Read once, here, because the composition
				// exists by now and this is the one stage every path passes
				// through. Which of the two GitHub CLI behaviours this run owes
				// follows from the factory it is actually holding.
				aRun->Cli.ReadOffered
					= aApplication.status().ComposedCliReadAvailable;
				if (aRun->CapabilityProbe) {
					// [[BPR-0797]]. The probe's whole question is answered by
					// the composition that now exists: which browser it bound
					// and whether the factory it holds can serve a CLI read.
					// It ends here, before any course connects, because every
					// stage past this one needs the platform vault or begins
					// a flow, and the probe is meant to run wherever the
					// composition can be built -- including a station whose
					// keychain is locked, where the CLI course cannot finish.
					// The report prints the identity either way; the verdict
					// here is that the composition stood up and shut down.
					aRun->PresentationPassed = true;
					transition_to_shutdown(aApplication, *aRun);
					break;
				}
#if defined(BPR_BUILD_TESTING)
				if (aRun->Fixture) {
					// RFC-BPR-0017. The signed-out courses take the fixture
					// without the account: connecting one would enroll a
					// credential and select an authenticated transport, which
					// is exactly what these courses claim did not happen. So
					// they activate the mode here and go straight to the
					// stage that reads its answer.
					if (aRun->PublicPreview.Course
						|| aRun->PublicPreview.Enterprise) {
						aRun->PublicPreview.Activated = true;
						// [[BPR-0771]]. Reading without an account is the Home bar's: pasting a
						// public link activates the signed-out mode and opens it in one gesture
						// (below). The enterprise refusal course opens nothing, so it still asks
						// for the mode directly.
						if (aRun->PublicPreview.Enterprise) {
							aApplication.activate_public_preview(true);
						}
						advance_fixture_stage(
							*aRun, automated_run::stage::connect);
						break;
					}
					if (aRun->AppearanceGestureProbe) {
						// Here rather than in a later stage because this is the
						// one point every fixture path passes through, seed and
						// reuse included. The gesture needs the window and the
						// appearance host, both of which exist from
						// construction; it needs no pull request and no
						// comparison.
						//
						// Driven through the composed controls, and judged on
						// the window rather than on the host: the claim is that
						// a gesture reaches presentation, and a host that
						// adopted a mode nothing applied would satisfy a
						// host-only check.
						const auto before  = aApplication.status().AppliedBaseColor;
						const auto applied = bpr::app::detail::
							github_application_fixture_access::
								apply_appearance_gesture(
									aApplication,
									bpr::core::appearance_mode::dark,
									8U);
						QApplication::processEvents();
						aRun->AppearanceGesturePassed = applied
							&& aApplication.status().AppliedBaseColor != before
							&& aApplication.status().AppliedFromProfile;
						aRun->AppearanceRefusalPassed = bpr::app::detail::
							github_application_fixture_access::
								refuse_appearance_gesture(aApplication);
						QApplication::processEvents();
					}
					// [[BPR-0536]], widened by [[BPR-0539]]. No course that
					// runs the recorded grant connects first, for the same
					// reason the signed-out courses above do not:
					// `github_connect_action` enrolls the fixture's own
					// credential, and that enrollment is a whole session -- it
					// takes the vault slot, consumes the recorded bootstrap
					// exchange, and leaves the device grant to arrive as a
					// second establishment that the strict recording cannot
					// serve and that the product must first delete its way out
					// of. The registered course counted that connect
					// credential as its one vault store and called it the
					// grant; the renewal course beside it had already stopped
					// connecting, so the two are one rule here rather than one
					// each way. The grant is the only session these courses
					// want, so they go straight to the stage that starts the
					// flow, and every store, read and probe the run then
					// observes belongs to the grant.
					if (aRun->Device.Registered) {
						advance_fixture_stage(
							*aRun, automated_run::stage::connect);
						break;
					}
					window.github_connect_action()->trigger();
					advance_fixture_stage(
						*aRun, automated_run::stage::connect);
				} else
#endif
				{
					// [[BPR-0772]], [[BPR-0982]]. One card per configured
					// server, and none of them a precomposed GitHub CLI row.
					const auto expectedCards = aRun->Cli.EnterpriseHostname.has_value() ? 2U : 1U;
					if (aRun->Cli.Enabled && window.server_cards().size() != expectedCards) {
						fail_automated_run(aApplication, *aRun);
						break;
					}
					aRun->Cli.Expected = 1U;
					aRun->Stage        = automated_run::stage::connect;
				}
				break;

			case automated_run::stage::connect:
				// Once the device path has been selected, this stage is
				// waiting for its typed terminal and nothing else. Checked
				// before the CLI presentation below, because that check counts
				// the profiles it passes and would count them again on every
				// tick spent waiting here.
				if (aRun->PublicPreview.Enabled
					&& aRun->PublicPreview.Activated) {
					// Read while the session is open. Shutdown closes it
					// before the markers are printed, so a run that never
					// recorded this could not tell an enabled selection from
					// an unavailable one. [[BPR-0316]].
					//
					// Activation can publish the mode before its typed policy
					// refusal arrives. An enterprise activation must never latch
					// that transient mode as an accepted signed-out observation;
					// its terminal refusal and zero effects decide the verdict.
					if (!aRun->PublicPreview.Enterprise
						&& aApplication.status().PublicPreviewPublications > 0U
						&& aApplication.status().PublicPreviewSignedOut
						&& !aApplication.status().PublicPreviewPolicyRefused
						&& !aApplication.status().PublicPreviewUnavailable) {
						aRun->PublicPreview.SignedOutObserved = true;
					}
#if defined(BPR_BUILD_TESTING)
					if (aRun->PublicPreview.LiveCandidate) {
						const auto live = aApplication.status();
						aRun->PublicPreview.ProductionFactories
							= live.PublicPreviewLiveCandidateProductionFactories;
						aRun->PublicPreview.WireRequests
							= live.PublicPreviewWireRequests;
						aRun->PublicPreview.WireCapabilityProbes
							= live.PublicPreviewWireCapabilityProbes;
						aRun->PublicPreview.WireCredentialedRefusals
							= live.PublicPreviewWireCredentialedRefusals;
						if (live.PublicPreviewBudgetObserved) {
							aRun->PublicPreview.BudgetObserved = true;
							aRun->PublicPreview.BudgetLimit
								= live.PublicPreviewBudgetLimit;
							aRun->PublicPreview.BudgetRemaining
								= live.PublicPreviewBudgetRemaining;
							aRun->PublicPreview.BudgetReset
								= live.PublicPreviewBudgetResetUnixSeconds;
						}
						if (live.PublicPreviewSnapshotPublicPreview) {
							aRun->PublicPreview.SnapshotSignedOut = true;
							aRun->PublicPreview.HeadOid
								= live.PublicPreviewSnapshotHeadOid;
						}
						// Read before anything is opened, so a composition
						// that reached for a credentialed transport, built an
						// authorization header, touched the vault, or was not
						// built from the production factories issues no
						// request at all. The run then ends on its own
						// publication wait and reports the refusal.
						const auto composed
							= live.PublicPreviewLiveCandidateProductionFactories
							&& live.PublicPreviewWireCredentialedRefusals == 0U
							&& live.PublicPreviewHeaderEffects == 0U
							&& live.PublicPreviewVaultEffects == 0U;
						if (composed && !aRun->PublicPreview.DryRun) {
							// The mode first, the pull request second, exactly
							// as the fixture course below: opening before the
							// session is signed out would read it on whatever
							// authority the host had.
							if (!aRun->PublicPreview.Opened) {
								if (!live.PublicPreviewSignedOut) {
									break;
								}
								aRun->PublicPreview.Opened = true;
								// [[BPR-0771]]. A pull request is named in the Home bar; the locator is retired.
								window.home_open_bar()->setText(QStringLiteral("%1/%2#%3").arg(QString::fromStdString(aRun->Expectations.Owner), QString::fromStdString(aRun->Expectations.Repository), QString::number(aRun->Expectations.Number)));
								window.home_open_action()->trigger();
								break;
							}
							if (live.PublicPreviewRequests == 0U
								|| !live.PublicPreviewSnapshotPublicPreview) {
								break;
							}
						}
					}
					if (aRun->PublicPreview.Course) {
						// The mode first, the pull request second. Opening
						// before the session is signed out would read it on
						// whatever authority the host had, which is the one
						// thing this course must not do.
						if (!aRun->PublicPreview.Opened) {
							// [[BPR-0771]]. Without the enterprise hook, the bar gesture below is
							// what activates the signed-out mode for a public link, so there is no
							// mode to wait for and nothing is read on an account's authority.
							if (aRun->PublicPreview.Enterprise
								&& !aApplication.status().PublicPreviewSignedOut) {
								break;
							}
							// [[BPR-0771]]. Reading without an account is the Home bar's; the button is retired.
							const auto previewLink = aRun->PublicPreview.Enterprise
								? QStringLiteral("%1/%2#%3")
								: QStringLiteral("https://github.com/%1/%2/pull/%3");
							window.home_open_bar()->setText(previewLink.arg(QString::fromStdString(aRun->Expectations.Owner), QString::fromStdString(aRun->Expectations.Repository), QString::number(aRun->Expectations.Number)));
							if (!window.home_open_action()->isEnabled()) {
								break;
							}
							aRun->PublicPreview.Opened = true;
							window.home_open_action()->trigger();
							break;
						}
						if (aApplication.status().PublicPreviewRequests == 0U
							|| !aApplication.status()
									.PublicPreviewReviewCommentsObserved) {
							break;
						}
						// [[BPR-0715]]. Wait for the epoch to settle either
						// way; a failed epoch is reported by the verdict
						// below rather than by the run budget expiring.
						if (const auto epoch = aApplication.status().EpochStatus;
							epoch != bpr::core::epoch_status::ready
							&& epoch != bpr::core::epoch_status::unavailable
							&& epoch != bpr::core::epoch_status::failed
							&& epoch != bpr::core::epoch_status::cancelled) {
							break;
						} else {
							aRun->PublicPreview.SettledEpoch                = epoch;
							const auto* const line                          = window.epoch_selectors()->line();
							aRun->PublicPreview.SettledOccurrenceCount      = line->update_count();
							aRun->PublicPreview.SettledHistoryText          = line->history_text();
							aRun->PublicPreview.SettledHistoryIncomplete    = line->history_text().startsWith(QStringLiteral("Incomplete history"));
							aRun->PublicPreview.SettledMergeBaseUnavailable = window.epoch_selectors()->status_text().contains(
								QStringLiteral("GitHub did not say where this pull request branched"));
							aRun->PublicPreview.SettledLineLabels.clear();
							for (std::size_t index = 0U; index < line->update_count(); ++index) {
								aRun->PublicPreview.SettledLineLabels.append(line->label_text(index));
							}
						}
						if (aRun->PublicPreview.MissingHistoricalBase) {
							const auto* line                               = window.epoch_selectors()->line();
							const auto  tooltip                            = line->node_tooltip(0);
							aRun->PublicPreview.MissingHistoricalBaseShown = tooltip.contains(QStringLiteral("Head 67c9afbd"))
								&& tooltip.contains(QStringLiteral("Historical base unknown"))
								&& tooltip.contains(QStringLiteral("Derived comparison base unavailable"))
								&& tooltip.contains(QStringLiteral("Comparison unavailable"));
						}
						if (aRun->PublicPreview.RewrittenBase) {
							auto* const                line = window.epoch_selectors()->line();
							std::optional<std::size_t> rewrittenNode;
							for (std::size_t index = 0U; index < line->update_count(); ++index) {
								const auto tooltip = line->node_tooltip(index);
								if (tooltip.contains(QStringLiteral("Head 6458d96b"))
									&& tooltip.contains(QStringLiteral("Historical base unknown"))
									&& tooltip.contains(QStringLiteral("Derived comparison base unavailable"))
									&& tooltip.contains(QStringLiteral("Comparison unavailable"))) {
									rewrittenNode = index;
								}
							}
							aRun->PublicPreview.RewrittenBaseGate = QStringLiteral("event 91702 unavailable tooltip and live selection");
							if (!rewrittenNode || !line->selection_offered()
								|| !line->left_stop() || !line->right_stop()
								|| (line->left_stop()->Kind != bpr::core::update_line_place_kind::pull_request_base && line->left_stop()->Update == *rewrittenNode)
								|| line->right_stop()->Update == *rewrittenNode) {
								break;
							}
							aRun->PublicPreview.RewrittenBaseShown = true;
							if (!aRun->PublicPreview.RewrittenBaseGestureSent) {
								aRun->PublicPreview.RewrittenBaseGestureSent = true;
								aRun->PublicPreview.RewrittenBaseLeft        = line->left_stop();
								aRun->PublicPreview.RewrittenBaseRight       = line->right_stop();
								send_diff_evidence_click(*line, line->node_centre(*rewrittenNode));
								break;
							}
							aRun->PublicPreview.RewrittenBaseSelectionDenied = line->left_stop() == aRun->PublicPreview.RewrittenBaseLeft
								&& line->right_stop() == aRun->PublicPreview.RewrittenBaseRight;
							aRun->PublicPreview.RewrittenBaseGate = QStringLiteral("event 91702 click leaves live handles unchanged");
						}
						// A retained, selectable historical head: its own base is unknown and
						// its comparison is derived against the live base.
						const auto retainedHistorical = [](const QString& aTooltip) {
							return aTooltip.contains(QStringLiteral("Historical base unknown"))
								&& aTooltip.contains(QStringLiteral("Derived comparison base "))
								&& !aTooltip.contains(QStringLiteral("Comparison unavailable"));
						};
						if (aRun->PublicPreview.HistoricalCourse) {
							auto* const                line = window.epoch_selectors()->line();
							std::optional<std::size_t> historicalNode;
							for (std::size_t index = 0U; index < line->update_count(); ++index) {
								const auto tooltip = line->node_tooltip(index);
								// The first displayed occurrence can itself be a retained,
								// selectable historical head.
								if (retainedHistorical(tooltip)) {
									historicalNode = index;
									break;
								}
							}
							if (!historicalNode || !line->selection_offered()) {
								break;
							}
							if (!aRun->PublicPreview.HistoricalGestureSent) {
								aRun->PublicPreview.HistoricalGestureSent = true;
								aRun->PublicPreview.HistoricalNode        = *historicalNode;
								send_diff_evidence_click(*line, line->node_centre(*historicalNode));
								break;
							}
							const auto left = line->left_stop();
							if (!left || left->Update != aRun->PublicPreview.HistoricalNode
								|| left->Kind != bpr::core::update_line_place_kind::update_head
								|| aApplication.status().EpochStatus != bpr::core::epoch_status::ready) {
								break;
							}
							aRun->PublicPreview.HistoricalHandleMoved = true;
						}
						// [[BPR-0829]]. The live epoch's commit starts background retention of
						// the timeline's force-push after-heads: one import at a time, each on
						// its own smart-Git lease, the next submitted as the last completes.
						// The writes below end the run and shutdown cancels the import in
						// flight, so offering them on the tick the epoch settled let the lease
						// count read 1, 2 or 3 by how far the chain had got. Waiting until
						// every occurrence is retained makes the count a fact.
						if (aRun->PublicPreview.awaits_historical_retention()) {
							const auto* const line     = window.epoch_selectors()->line();
							auto              events   = std::size_t{ 0U };
							auto              retained = std::size_t{ 0U };
							for (std::size_t index = 0U; index < line->update_count(); ++index) {
								const auto tooltip = line->node_tooltip(index);
								// Retained means the occurrence has a local epoch, which is
								// exactly when the line omits "Comparison unavailable"; its
								// historical base may be known or unknown either way.
								if (tooltip.contains(QStringLiteral("Event time "))) {
									++events;
									retained += tooltip.contains(QStringLiteral("Comparison unavailable")) ? 0U : 1U;
								}
							}
							aRun->PublicPreview.HistoricalRetained = events > 0U && retained == events;
							if (!aRun->PublicPreview.HistoricalRetained) {
								break;
							}
						}
						// [[BPR-1340]]. Each handle is dragged, through the window, to
						// another update, then the right handle steps by key; the run
						// waits each time until the comparison the core publishes back
						// puts that handle there and is ready again. The course starts
						// from the whole-PR pair: [[BPR-1557]] the left handle on the
						// pull request's base at the line's start, the right one on the
						// newest update.
						if (aRun->PublicPreview.DragCourse && !aRun->PublicPreview.DragKeyMoved) {
							using bpr::core::update_line_place_kind;
							using bpr::qt::epoch_line_stop;
							auto* const line  = window.epoch_selectors()->line();
							const auto  ready = aApplication.status().EpochStatus == bpr::core::epoch_status::ready;
							const auto  left  = line->left_stop();
							const auto  right = line->right_stop();
							const auto  named = [](const std::optional<epoch_line_stop>& aStop) {
								if (!aStop) {
									return QStringLiteral("none");
								}
								if (aStop->Kind == update_line_place_kind::pull_request_base) {
									return QStringLiteral("prbase");
								}
								return QStringLiteral("%1%2").arg(aStop->Kind == update_line_place_kind::update_base ? QStringLiteral("base") : QStringLiteral("head")).arg(aStop->Update);
							};
							aRun->PublicPreview.DragGate = QStringLiteral("stage %1 visible %2 offered %3 ready %4 left %5 right %6 target %7")
															   .arg(aRun->PublicPreview.DragStage)
															   .arg(line->isVisible() ? 1 : 0)
															   .arg(line->selection_offered() ? 1 : 0)
															   .arg(ready ? 1 : 0)
															   .arg(named(left), named(right), named(aRun->PublicPreview.DragTarget));
							// The Updates line opens as the reviewer opens it, from the
							// review bar's disclosure, once.
							if (!line->isVisible() && !aRun->PublicPreview.DragLineOpened) {
								if (auto* const disclosure = window.findChild<QToolButton*>(QStringLiteral("reviewBarUpdates")); disclosure != nullptr) {
									aRun->PublicPreview.DragLineOpened = true;
									disclosure->click();
								}
								break;
							}
							if (!ready || !line->isVisible() || !line->selection_offered() || !left || !right || line->update_count() < 3U) {
								break;
							}
							const auto drag = [&](const epoch_line_stop& aFrom, const epoch_line_stop& aTo) {
								aRun->PublicPreview.DragTarget = aTo;
								aRun->PublicPreview.DragSteps.append(QStringLiteral("%1->%2").arg(named(aFrom), named(aTo)));
								send_window_drag(*line, line->stop_position(aFrom), line->stop_position(aTo));
								++aRun->PublicPreview.DragStage;
							};
							switch (aRun->PublicPreview.DragStage) {
							case 0:
								if (left->Kind != update_line_place_kind::pull_request_base || right->Kind != update_line_place_kind::update_head
									|| right->Update + 1U != line->update_count()) {
									aRun->PublicPreview.DragGate.append(QStringLiteral(" (expected the whole-PR pair on the base and the newest update)"));
									break;
								}
								// The left handle, off the pull request's base, to the oldest
								// update's head.
								drag(*left, { .Kind = update_line_place_kind::update_head, .Update = 0U });
								break;
							case 1:
								if (left != aRun->PublicPreview.DragTarget) {
									break;
								}
								aRun->PublicPreview.DragLeftMoved = true;
								// The right handle, from the newest head to the update before it.
								drag(*right, { .Kind = update_line_place_kind::update_head, .Update = right->Update - 1U });
								break;
							case 2: {
								if (right != aRun->PublicPreview.DragTarget) {
									break;
								}
								aRun->PublicPreview.DragRightMoved = true;
								// The keyboard alternative: Shift+Right steps the right handle
								// back to the newest head, to the line that has focus.
								aRun->PublicPreview.DragTarget = epoch_line_stop{ .Kind = update_line_place_kind::update_head, .Update = right->Update + 1U };
								aRun->PublicPreview.DragSteps.append(QStringLiteral("Shift+Right %1->%2").arg(named(right), named(aRun->PublicPreview.DragTarget)));
								auto key = QKeyEvent{ QEvent::KeyPress, Qt::Key_Right, Qt::ShiftModifier };
								// The press that started the drag gave the line focus; the
								// window hands the key to its focus widget.
								if (auto* const handle = line->window()->windowHandle(); handle != nullptr && line->window()->focusWidget() == line) {
									QCoreApplication::sendEvent(handle, &key);
								}
								++aRun->PublicPreview.DragStage;
								break;
							}
							default:
								if (right == aRun->PublicPreview.DragTarget) {
									aRun->PublicPreview.DragKeyMoved = true;
								}
								break;
							}
							if (!aRun->PublicPreview.DragKeyMoved) {
								break;
							}
						}
						// Offered once the read is in, so the refusals are
						// answered by a live signed-out session rather than by
						// an absent one. Nothing here can send: the marker
						// beside it still reports one anonymous read and no
						// header, which is what makes "refused before a
						// request" a reading of the evidence rather than a
						// claim about it.
						if (!aRun->PublicPreview.WritesOffered) {
							aRun->PublicPreview.WritesOffered = true;
							aApplication.attempt_public_preview_writes();
						}
					}
#endif
					// The refusal is posted to the decision lane, and the
					// presentation it produces is the answer this probe
					// reports; shutdown closes that lane, so the run waits for
					// the publication rather than racing it. An enterprise activation
					// first publishes its mode, before the typed policy answer.
					const auto preview = aApplication.status();
					if (preview.PublicPreviewPublications == 0U
						|| (aRun->PublicPreview.Enterprise && preview.PublicPreviewComposed
							&& !preview.PublicPreviewPolicyRefused && !preview.PublicPreviewUnavailable)) {
						break;
					}
					aRun->PresentationPassed
						= aRun->Cli.Observed == aRun->Cli.Expected;
					aRun->RenderSaved = save_render_evidence(
						window,
						aRun->RenderPath,
						aRun->RenderCollapsesFilesDrawer);
					transition_to_shutdown(aApplication, *aRun);
					break;
				}
				if (aRun->Device.Enabled && aRun->Device.Selected) {
					if (!bpr::core::terminal(
							aApplication.status()
								.DeviceAuthorizationStage)) {
						// One "Open browser" request, at the only stage that
						// has an address to open. Made once rather than every
						// tick: the claim is that the request reaches the
						// composed capability, not that it can be repeated.
						// A tests-enabled graph composes the recording opener,
						// so nothing starts.
						if (aRun->Device.BrowserProbe
							&& aApplication.status().DeviceAuthorizationStage
								== bpr::core::device_authorization_stage::
									awaiting_authorization
							&& !aRun->Device.OpenDispatched) {
							aRun->Device.OpenDispatched = true;
							aApplication.open_device_verification_address();
						}
						// A registered platform's real flow parks in
						// `awaiting_authorization` until a human answers,
						// which the probe neither needs nor has budget for:
						// one cancel carries it to a terminal the shutdown
						// wait accepts. The fixture's registered course is
						// exempt — its recorded grant authorizes on its own
						// and that terminal is the course's whole claim.
						if (aApplication.status().DeviceAuthorizationStage
								== bpr::core::device_authorization_stage::
									awaiting_authorization
							&& !aRun->Device.Registered
							&& !aRun->Device.CancelDispatched) {
							aRun->Device.CancelDispatched = true;
							aApplication.cancel_device_authorization();
						}
						break;
					}
					// The registered course enrolls through the real vault,
					// which is an off-lane worker. Its store lands after the
					// stage is terminal, so the run waits for the count rather
					// than reading it too early and calling zero a failure.
					if (aRun->Device.Registered
						&& aApplication.status().DeviceAuthorizationVaultStores
							== 0U) {
						break;
					}
					// [[BPR-0536]]. The renewal is armed on a real timer off
					// this run's lane, so the course waits for it by the count
					// exactly as the store above is waited for, and waits past
					// `refreshing` so the state it reports is a settled one
					// rather than whichever instant the poll happened to land
					// on.
					//
					// [[BPR-0544]]. Waiting for the rotation is not waiting for
					// what the rotation is claimed to have done. The rotation
					// counter and `scheduled` are published on this lane the
					// moment the exchange settles, while the new access token
					// reaches the vault through an off-lane worker, and on the
					// JaegAW Windows station that store lands about 138 ms
					// later -- fourteen 10 ms polls after the run had already
					// decided it was finished. So the run read
					// `DEVICE_FLOW_VAULT_STORES:1` and failed the row, except
					// on the first run after a relink, when the cold image was
					// slow enough for the store to win the race. The count is
					// waited for here for the same reason the registered
					// course waits for its first store, which makes the row
					// deterministic without raising the budget: the bound was
					// never the cause, and a 60,000 ms budget produced the same
					// failure in the same 6.6 s.
					//
					// `reenrollment_required` is the typed refusal that ends
					// the wait when the store cannot land at all -- a vault
					// that answered a failure takes the host down that path --
					// so a broken store is still reported rather than waited
					// out to the budget.
					//
					// [[BPR-0547]]. Two rotations, not one. One rotation succeeds
					// whether or not it keeps the material it just stored, because
					// nothing has had to spend that material yet; the renewal after
					// it is the one that reads the slot the first rotation wrote.
					// So the run waits for the second rotation and for the second
					// rotation's own access-token store to land, by the same count
					// and for the same off-lane reason as the first.
					//
					// `reenrollment_required` ends the wait wherever it is reached,
					// not only at the store: a chain that broke after the first
					// rotation reports the count it got to and fails the row on it,
					// rather than being waited out to the budget and failing as a
					// timeout that names nothing.
					if (aRun->Device.RefreshCourse) {
						const auto refreshStatus = aApplication.status();
						const auto refreshBroken
							= refreshStatus.DeviceAuthorizationRefreshState
							== bpr::application::
								device_authorization_refresh_state::
									reenrollment_required;
						const auto refreshSettled
							= refreshStatus.DeviceAuthorizationRefreshRotations >= 2U
							&& refreshStatus.DeviceAuthorizationRefreshState
								!= bpr::application::
									device_authorization_refresh_state::refreshing
							&& refreshStatus.DeviceAuthorizationVaultStores >= 3U;
						if (!refreshBroken && !refreshSettled) {
							break;
						}
					}
					aRun->PresentationPassed
						= aRun->Cli.Observed == aRun->Cli.Expected;
					aRun->RenderSaved
						= save_render_evidence(
							window, aRun->RenderPath, aRun->RenderCollapsesFilesDrawer);
					transition_to_shutdown(aApplication, *aRun);
					break;
				}
				// The registered course is about the grant reaching the vault,
				// not about the pull-request course beside it, so it selects
				// the device path here and ends the run at its terminal rather
				// than continuing into the fixture's own stages.
				if (aRun->Device.Enabled && aRun->Device.Registered) {
					aRun->Device.Selected = true;
					// The one difference between this course and the panel
					// course beside it: which control starts the flow. Every
					// stage, terminal, vault store and enrollment below is the
					// same, so a difference in the evidence is a difference in
					// the mount rather than in the flow.
					if (aRun->Device.PanelCourse) {
						aRun->Device.PanelBegan
							= begin_through_device_panel(window);
					} else {
						aApplication.select_device_authorization();
					}
					break;
				}

#if defined(BPR_BUILD_TESTING)
				// [[BPR-0540]]. The orphan course's session is the connect
				// above -- the reviewer's pasted credential -- and its claim
				// is about what the host did *not* do with the material
				// already sitting beside it. The acceptance starts the host's
				// one-time refresh probe, and the fixture's retrieve count is
				// that probe's own record of having asked, so the run waits
				// for the question before reporting the answer. It then keeps
				// ticking, because the answer still has two lane hops and a
				// republication to travel before composition could resume: a
				// course that stopped at the retrieve would report zero
				// resumes for a build that resumes.
				if (aRun->Device.Enabled && aRun->Device.OrphanCourse) {
					if (window.github_status_text()
						!= "GitHub account connected.") {
						break;
					}
					const auto orphanEvidence = bpr::app::detail::
						github_application_fixture_access::evidence(
							aApplication);
					if (orphanEvidence.RefreshRetrieves == 0U) {
						break;
					}
					if (aRun->Device.OrphanSettleTicks
						< automated_run::orphan_course_settle_ticks) {
						++aRun->Device.OrphanSettleTicks;
						break;
					}
					aRun->PresentationPassed
						= aRun->Cli.Observed == aRun->Cli.Expected;
					aRun->RenderSaved = save_render_evidence(
						window,
						aRun->RenderPath,
						aRun->RenderCollapsesFilesDrawer);
					transition_to_shutdown(aApplication, *aRun);
					break;
				}
				if (aRun->Fixture) {
					if (window.github_status_text() != "GitHub account connected."
						|| !window.github_open_action()->isEnabled()) {
						break;
					}
					// [[BPR-0771]]. A pull request is named in the Home bar; the locator is retired.
					window.home_open_bar()->setText(QStringLiteral("%1/%2#%3").arg(QString::fromStdString(aRun->Expectations.Owner), QString::fromStdString(aRun->Expectations.Repository), QString::number(aRun->Expectations.Number)));
					window.home_open_action()->trigger();
					advance_fixture_stage(*aRun, automated_run::stage::open);
				} else if (aRun->Cli.Observed < aRun->Cli.Expected)
#else
				if (aRun->Cli.Observed < aRun->Cli.Expected)
#endif
				{
					// [[BPR-0982]]. Observed once, then the run moves on to the
					// course it came for; a failed observation is left
					// uncounted and the verdict says so.
					if (cli_entry_presentation_passed(window, *aRun)) {
						++aRun->Cli.Observed;
						aRun->Cli.Cards = window.server_cards().size();
					}
					if (aRun->Cli.Observed < aRun->Cli.Expected) {
						fail_automated_run(aApplication, *aRun);
					} else if (aRun->PublicPreview.Enabled) {
						// Activate once. The typed answer is posted to the
						// decision lane and has to be allowed to land before
						// the run may transition to shutdown; the wait is at
						// the top of this stage.
						aRun->PublicPreview.Activated = true;
						aApplication.activate_public_preview(
							aRun->PublicPreview.Enterprise);
					} else if (aRun->Device.Enabled && aRun->Device.GhesCourse) {
						// [[BPR-0535]]. The same "select once, then wait for
						// the typed answer" as below, begun the way a reviewer
						// looking at an enterprise host begins it: through the
						// picker and the mounted panel rather than through
						// `select_device_authorization`, which always names
						// the front profile and so could never reach this
						// case.
						aRun->Device.GhesBegan
							= begin_through_ghes_device_panel(window);
						aRun->Device.Selected = aRun->Device.GhesBegan;
						if (!aRun->Device.GhesBegan) {
							// Nothing was pressed, so no answer is coming.
							// Report the false marker now rather than
							// spending the budget waiting for a terminal that
							// cannot arrive.
							aRun->PresentationPassed
								= aRun->Cli.Observed == aRun->Cli.Expected;
							aRun->RenderSaved = save_render_evidence(
								window,
								aRun->RenderPath,
								aRun->RenderCollapsesFilesDrawer);
							transition_to_shutdown(aApplication, *aRun);
						}
					} else if (aRun->Device.Enabled) {
						// Select once. The refusal is posted to the decision
						// lane and has to be allowed to land before the run may
						// transition to shutdown, which closes that lane; the
						// wait is at the top of this stage.
						aRun->Device.Selected = true;
						aApplication.select_device_authorization();
					} else {
						aRun->PresentationPassed = aRun->Cli.Observed == aRun->Cli.Expected;
						aRun->RenderSaved        = save_render_evidence(
							window, aRun->RenderPath, aRun->RenderCollapsesFilesDrawer);
						transition_to_shutdown(aApplication, *aRun);
					}
				}
				break;

			case automated_run::stage::open:
#if defined(BPR_BUILD_TESTING)
				// The deliberate stall. `open` is where every long fixture
				// wait lives, so a stall here is the shape of the hang this
				// budget exists to catch.
				if (aRun->StallProbe) {
					break;
				}
				if (aRun->WorkbenchCompositionProbe
					&& aRun->WorkbenchCompositionStarted) {
					advance_workbench_composition_probe(aApplication, *aRun);
					break;
				}
				if (aRun->UIforEtwSelectedDiffProbe
					&& aRun->UIforEtwSelectedDiffStarted) {
					advance_uiforetw_selected_diff_probe(aApplication, *aRun);
					break;
				}
				// [[BPR-1083]]. The course opens its own file in Review, so it
				// starts as soon as the pull request is being read rather than
				// after a presentation check that needs a file selected first.
				if (aRun->LabelAuthoringProbe) {
					advance_label_authoring_probe(aApplication, *aRun);
					break;
				}
				if (aRun->PublishedFileSwitchProbe) {
					advance_published_file_switch_probe(aApplication, *aRun);
					break;
				}
				if (aRun->StartReviewCourse.has_value()) {
					advance_start_review_course(aApplication, *aRun);
					break;
				}
				if (aRun->ReplyDraftCourse.has_value()) {
					advance_reply_draft_course(aApplication, *aRun);
					break;
				}
				if (aRun->FeedbackResponseCourse) {
					advance_feedback_response_course(aApplication, *aRun);
					break;
				}
				if (aRun->RefreshPickCourse.has_value()) {
					advance_refresh_pick_course(aApplication, *aRun);
					break;
				}
				if (aRun->DraftDeleteCourse.has_value()) {
					advance_draft_delete_course(aApplication, *aRun);
					break;
				}
				if (aRun->ReviewProgressPushProbe.has_value()) {
					advance_review_progress_push_probe(aApplication, *aRun);
					break;
				}
				if (aRun->ThreadedReplyProbe && aRun->ThreadedReplyStarted
					&& !aRun->ThreadedReplyPassed) {
					const auto result = bpr::app::detail::github_application_fixture_access::
						exercise_threaded_reply(aApplication);
					aRun->ThreadedReplyDiagnostic = bpr::app::detail::
						github_application_fixture_access::threaded_reply_diagnostic(aApplication);
					if (result == bpr::app::detail::threaded_reply_probe_result::pending) {
						break;
					}
					aRun->ThreadedReplyEvidence = bpr::app::detail::
						github_application_fixture_access::threaded_reply_evidence(aApplication);
					aRun->ThreadedReplyPassed = result == bpr::app::detail::threaded_reply_probe_result::passed;
					if (!aRun->ThreadedReplyPassed) {
						fail_automated_run(aApplication, *aRun);
						break;
					}
					aRun->PresentationPassed = true;
					transition_to_shutdown(aApplication, *aRun);
					break;
				}
				if (aRun->ReviewRoundTripCompositionProbe
					&& aRun->ReviewRoundTripCompositionStarted
					&& !aRun->ReviewRoundTripCompositionPassed) {
					const auto result = bpr::app::detail::
						github_application_fixture_access::
							exercise_review_round_trip_composition(aApplication);
					if (result
						== bpr::app::detail::
							review_round_trip_composition_probe_result::pending) {
						break;
					}
					aRun->ReviewRoundTripCompositionEvidence
						= bpr::app::detail::github_application_fixture_access::
							review_round_trip_composition_evidence(aApplication);
					aRun->ReviewRoundTripCompositionPassed
						= result == bpr::app::detail::review_round_trip_composition_probe_result::passed;
					if (!aRun->ReviewRoundTripCompositionPassed) {
						fail_automated_run(aApplication, *aRun);
						break;
					}
					aRun->PresentationPassed = true;
					transition_to_shutdown(aApplication, *aRun);
					break;
				}
				if (aRun->DefectCompositionProbe.has_value()
					&& aRun->DefectCompositionStarted
					&& !aRun->DefectCompositionPassed) {
					const auto result = bpr::app::detail::
						github_application_fixture_access::exercise_defect_composition(
							aApplication, *aRun->DefectCompositionProbe);
					if (result
						== bpr::app::detail::defect_composition_probe_result::pending) {
						break;
					}
					aRun->DefectCompositionEvidence = bpr::app::detail::
						github_application_fixture_access::defect_composition_evidence(
							aApplication);
					aRun->DefectCompositionPassed = result
						== bpr::app::detail::defect_composition_probe_result::passed;
					if (!aRun->DefectCompositionPassed) {
						fail_automated_run(aApplication, *aRun);
						break;
					}
					aRun->PresentationPassed = true;
					transition_to_shutdown(aApplication, *aRun);
					break;
				}
				if (aRun->MaintenanceProbe
					== automated_run::epoch_maintenance_probe::verify_deleted) {
					if (begin_epoch_maintenance_probe(aApplication, *aRun)) {
						aRun->PresentationPassed = true;
						transition_to_shutdown(aApplication, *aRun);
					}
					break;
				}
				if (fixture_presentation_passed(
						window,
						aRun->ExpectedActiveHostText,
						aRun->Expectations,
						window.comparison_surface()->current_context().has_value())) {
					const auto evidence = bpr::app::detail::
						github_application_fixture_access::evidence(aApplication);
					const auto persistentPhase = aRun->EpochPhase
						!= bpr::app::detail::
							github_epoch_fixture_phase::single;
					const auto initialHead   = aRun->EpochPhase
							== bpr::app::detail::
								github_epoch_fixture_phase::reuse
						? evidence.HeadTwoOid
						: evidence.HeadOneOid;
					const auto initialEpochs = aRun->EpochPhase
							== bpr::app::detail::
								github_epoch_fixture_phase::reuse
						? 0U
						: 1U;
					if (aRun->MaintenanceProbe
						!= automated_run::epoch_maintenance_probe::none) {
						// [[BPR-0725]]. The core now loads the newest page as
						// soon as the revision settles, so a restarted run can
						// already hold both epochs here and skip the
						// Return-to-newest hop. A probe step that returns true
						// without leaving `open` (the pruned run's diff request)
						// must continue in the history stage, which polls the
						// probe alone, rather than be re-gated on this stage's
						// unfocused presentation once the diff is displayed.
						if (begin_epoch_maintenance_probe(aApplication, *aRun)
							&& aRun->Stage == automated_run::stage::open) {
							advance_fixture_stage(
								*aRun, automated_run::stage::epoch_maintenance_history);
						}
						break;
					}
					if (!fixture_epoch_pair_passed(
							window,
							evidence.BaseOid,
							initialHead,
							initialEpochs)) {
						break;
					}
					if (aRun->ReviewBehaviourRequested
						&& aRun->EpochPhase
							== bpr::app::detail::github_epoch_fixture_phase::seed
						&& !aRun->StartReviewAttempted) {
						// [[BPR-0919]]. Exercise the natural first-visit projection before
						// the ledger probe below creates a receipt and turns it into Continue.
						window.choose_modality(bpr::qt::review_modality::overview);
						QApplication::processEvents();
						auto* const overview = window.overview_page();
						if (overview == nullptr || !overview->presented()
							|| overview->projection()->Entry
								!= bpr::application::overview_entry_kind::start_review
							|| !overview->projection()->EntryPath.has_value()
							|| !overview->entry_path().has_value()) {
							break;
						}
						const auto before = bpr::app::detail::
							github_application_fixture_access::review_mutation_evidence(
								aApplication);
						// [[BPR-1588]]. Start review is gone; ⌘2 is its entry.
						window.choose_modality(bpr::qt::review_modality::review, bpr::core::workbench_modality_entry::choose);
						QApplication::processEvents();
						const auto after = bpr::app::detail::
							github_application_fixture_access::review_mutation_evidence(
								aApplication);
						aRun->StartReviewAttempted     = true;
						aRun->StartReviewEnteredReview = window.current_modality()
							== bpr::qt::review_modality::review;
						aRun->StartReviewPublishedNothing
							= before.Submissions == after.Submissions
							&& before.StoredComments == after.StoredComments
							&& before.Replies == after.Replies
							&& before.Resolutions == after.Resolutions;
						if (!aRun->StartReviewEnteredReview
							|| !aRun->StartReviewPublishedNothing) {
							fail_automated_run(aApplication, *aRun);
						}
						break;
					}
					if (aRun->ReviewLedgerCompositionProbe.has_value()
						&& !aRun->ReviewLedgerCompositionPassed) {
						const auto result = bpr::app::detail::
							github_application_fixture_access::
								exercise_review_ledger_composition(
									aApplication,
									*aRun->ReviewLedgerCompositionProbe);
						if (result
							== bpr::app::detail::
								review_ledger_composition_probe_result::pending) {
							break;
						}
						aRun->ReviewLedgerCompositionEvidence
							= bpr::app::detail::github_application_fixture_access::
								review_ledger_composition_evidence(aApplication);
						aRun->ReviewLedgerCompositionPassed
							= result == bpr::app::detail::review_ledger_composition_probe_result::passed;
						aRun->LedgerPresentOnEntry
							= aRun->ReviewLedgerCompositionEvidence.ReceiptLoadedOnEntry;
						aRun->LedgerRoundTripped
							= aRun->ReviewLedgerCompositionEvidence.DurableReceipt;
						if (!aRun->ReviewLedgerCompositionPassed) {
							fail_automated_run(aApplication, *aRun);
							break;
						}
						aRun->PresentationPassed = true;
						transition_to_shutdown(aApplication, *aRun);
						break;
					}
					if (aRun->ThreadedReplyProbe && !aRun->ThreadedReplyPassed) {
						aRun->ThreadedReplyStarted = true;
						const auto result          = bpr::app::detail::
							github_application_fixture_access::exercise_threaded_reply(aApplication);
						aRun->ThreadedReplyDiagnostic = bpr::app::detail::
							github_application_fixture_access::threaded_reply_diagnostic(aApplication);
						if (result == bpr::app::detail::threaded_reply_probe_result::pending) {
							break;
						}
						aRun->ThreadedReplyEvidence = bpr::app::detail::
							github_application_fixture_access::threaded_reply_evidence(aApplication);
						aRun->ThreadedReplyPassed = result == bpr::app::detail::threaded_reply_probe_result::passed;
						if (!aRun->ThreadedReplyPassed) {
							fail_automated_run(aApplication, *aRun);
							break;
						}
						aRun->PresentationPassed = true;
						transition_to_shutdown(aApplication, *aRun);
						break;
					}
					if (aRun->ReviewRoundTripCompositionProbe
						&& !aRun->ReviewRoundTripCompositionPassed) {
						aRun->ReviewRoundTripCompositionStarted = true;
						const auto result                       = bpr::app::detail::
							github_application_fixture_access::
								exercise_review_round_trip_composition(aApplication);
						if (result == bpr::app::detail::review_round_trip_composition_probe_result::pending) {
							break;
						}
						aRun->ReviewRoundTripCompositionEvidence
							= bpr::app::detail::github_application_fixture_access::
								review_round_trip_composition_evidence(aApplication);
						aRun->ReviewRoundTripCompositionPassed
							= result == bpr::app::detail::review_round_trip_composition_probe_result::passed;
						if (!aRun->ReviewRoundTripCompositionPassed) {
							fail_automated_run(aApplication, *aRun);
							break;
						}
						aRun->PresentationPassed = true;
						transition_to_shutdown(aApplication, *aRun);
						break;
					}
					if (aRun->DefectCompositionProbe.has_value()
						&& !aRun->DefectCompositionPassed) {
						aRun->DefectCompositionStarted = true;
						const auto result              = bpr::app::detail::
							github_application_fixture_access::exercise_defect_composition(
								aApplication, *aRun->DefectCompositionProbe);
						if (result
							== bpr::app::detail::defect_composition_probe_result::pending) {
							break;
						}
						aRun->DefectCompositionEvidence = bpr::app::detail::
							github_application_fixture_access::defect_composition_evidence(
								aApplication);
						aRun->DefectCompositionPassed = result
							== bpr::app::detail::defect_composition_probe_result::passed;
						if (!aRun->DefectCompositionPassed) {
							fail_automated_run(aApplication, *aRun);
							break;
						}
						aRun->PresentationPassed = true;
						transition_to_shutdown(aApplication, *aRun);
						break;
					}
					if (!aRun->WorkbenchCompositionProbe
						&& !aRun->UIforEtwSelectedDiffProbe
						&& !aRun->Appearance.Enabled
						&& !aRun->LedgerRoundTripped) {
						aRun->LedgerRoundTripped = bpr::app::detail::
							github_application_fixture_access::
								review_ledger_round_trip(aApplication);
						if (!aRun->LedgerRoundTripped) {
							break;
						}
						aRun->LedgerPresentOnEntry = bpr::app::detail::
							github_application_fixture_access::
								review_ledger_receipt_present(aApplication);
					}
					if (aRun->EpochPhase
						== bpr::app::detail::github_epoch_fixture_phase::seed) {
						window.github_refresh_action()->trigger();
						advance_fixture_stage(
							*aRun, automated_run::stage::epoch_refresh);
					} else if (persistentPhase) {
						auto* const control = window.epoch_selectors();
						if (control->history_model()->epoch_count() < 2U) {
							if (control->return_to_newest_action()->isEnabled()) {
								control->return_to_newest_action()->trigger();
							} else if (control->load_history_action()->isEnabled()) {
								control->load_history_action()->trigger();
							} else {
								break;
							}
							advance_fixture_stage(
								*aRun, automated_run::stage::epoch_history);
						} else {
							control->whole_pr_action()->trigger();
							advance_fixture_stage(
								*aRun, automated_run::stage::epoch_whole_pr);
						}
					} else if (aRun->WorkbenchCompositionProbe) {
						aRun->WorkbenchCompositionStarted = true;
						advance_workbench_composition_probe(aApplication, *aRun);
					} else if (aRun->UIforEtwSelectedDiffProbe) {
						if (!bpr::app::detail::github_application_fixture_access::
								apply_appearance_gesture(
									aApplication,
									*aRun->DiffEvidenceAppearance,
									8U)) {
							fail_automated_run(aApplication, *aRun);
							break;
						}
						aRun->UIforEtwSelectedDiffStarted = true;
					} else if (aRun->Appearance.Enabled) {
						aRun->Appearance.ExpectedEpochLeftOid  = QString::fromStdString(evidence.BaseOid);
						aRun->Appearance.ExpectedEpochRightOid = QString::fromStdString(evidence.HeadOneOid);
						aRun->Appearance.SelectedDiffResult
							= bpr::app::detail::github_application_fixture_access::
								exercise_native_appearance_selected_diff(aApplication);
						aRun->Appearance.SelectedDiffEvidence
							= bpr::app::detail::github_application_fixture_access::
								native_appearance_selected_diff_evidence(aApplication);
						if (aRun->Appearance.SelectedDiffResult
							== bpr::app::detail::
								native_appearance_selected_diff_probe_result::pending) {
							break;
						}
						if (aRun->Appearance.SelectedDiffResult
							== bpr::app::detail::
								native_appearance_selected_diff_probe_result::refused) {
							aRun->Appearance.PreconditionRefusal
								= native_appearance_precondition_refusal::
									selected_diff_refused;
							fail_automated_run(aApplication, *aRun);
							break;
						}
						const auto waitingForOwnerFocus = QGuiApplication::platformName() == "cocoa"
							&& (!window.isActiveWindow()
								|| QApplication::focusWidget() == nullptr);
						if (waitingForOwnerFocus) {
							aRun->Appearance.PreconditionRefusal
								= native_appearance_precondition_refusal::
									owner_focus_required;
							if (!aRun->Appearance.WaitingForOwnerFocusReported) {
								QTextStream stream{ stdout };
								stream
									<< "NATIVE_APPEARANCE_WAITING_FOR_OWNER_FOCUS\n";
								stream.flush();
								aRun->Appearance.WaitingForOwnerFocusReported = true;
							}
							break;
						}
						aRun->Appearance.PreconditionRefusal
							= prepare_native_appearance_probe(window, *aRun);
						if (aRun->Appearance.PreconditionRefusal
							== native_appearance_precondition_refusal::none) {
							aRun->Appearance.StageEntered = true;
							// Read here rather than inside the preparation,
							// which sees the window and not the application.
							// This is the variant the composed profile
							// resolved while the operating system still
							// reported Light.
							aRun->Appearance.VariantBeforeChange
								= static_cast<int>(
									aApplication.status().ProfileVariant);
							aRun->Stage = automated_run::stage::appearance;
						} else {
							fail_automated_run(aApplication, *aRun);
						}
					} else if (aRun->DiffShutdownProbe) {
						aRun->DiffRequested = bpr::app::detail::
							github_application_fixture_access::request_fixture_diff(
								aApplication);
						aRun->PresentationPassed = aRun->DiffRequested;
						if (aRun->DiffRequested) {
							transition_to_shutdown(aApplication, *aRun);
						} else {
							fail_automated_run(aApplication, *aRun);
						}
					} else if (aRun->DiffProbe) {
						// [[BPR-0823]]. Since [[BPR-0771]] the course names its
						// pull request in the Home bar, and a pull request opened
						// that way lands on Overview, as RFC-BPR-0028 and
						// [[BPR-0661]]'s default opening modality say it does.
						// The centre then shows the overview page, so the
						// comparison this probe loads, measures and captures is
						// hidden. A reviewer reaches it by leaving Overview, so
						// the course does that first: Review, the modality the
						// window showed on this path before the Home bar
						// carried it, entered through the step every course
						// shares ([[BPR-0863]]).
						const auto modality = bpr::app::detail::
							github_application_fixture_access::enter_course_modality(
								aApplication, aRun->DiffModality);
						if (modality
							== bpr::app::detail::course_modality_result::pending) {
							break;
						}
						if (modality
							== bpr::app::detail::course_modality_result::failed) {
							fail_automated_run(aApplication, *aRun);
							break;
						}
						if (!aRun->DiffRequested) {
							aRun->DiffRequested = bpr::app::detail::
								github_application_fixture_access::request_fixture_diff(
									aApplication);
							if (!aRun->DiffRequested) {
								fail_automated_run(aApplication, *aRun);
							}
							break;
						}
						auto* const workbench = window.comparison_surface();
						if (workbench->current_result() == nullptr) {
							break;
						}
						const auto& segments = workbench->current_result()->Alignment.Segments;
						const auto  hasKind  = [&segments](
												   const bpr::core::alignment_kind aKind) {
							return std::ranges::any_of(
								segments,
								[aKind](const auto& aSegment) {
									return aSegment.Kind == aKind;
								});
						};
						const auto ready = !workbench->left_pane()->toPlainText().isEmpty()
							&& !workbench->right_pane()->toPlainText().isEmpty()
							&& hasKind(bpr::core::alignment_kind::equal)
							&& hasKind(bpr::core::alignment_kind::replacement)
							&& hasKind(bpr::core::alignment_kind::left_only)
							&& hasKind(bpr::core::alignment_kind::right_only)
							&& workbench->selection().has_value()
							&& workbench->link_map()->selected().has_value()
							&& line_details_show_selection(*workbench);
						// An accepted result does not mean the state derived
						// from it has arrived. Selection, the link map, and the
						// detail pane are populated by a scheduled geometry
						// rebuild, so they lag the result by at least one tick.
						// Sampling them in the tick that first sees a result
						// made this probe fail about one run in six, with no
						// retry and nothing in the output naming the cause.
						// Waiting is what the branch above already does for the
						// result itself; the attempt budget still bounds it.
						if (!ready) {
							break;
						}
						if (aRun->ThemeCustomizationPath.has_value()
							&& !aRun->ThemeCustomizationPassed) {
							const auto outcome = bpr::app::detail::
								github_application_fixture_access::
									exercise_appearance_theme_customization(
										aApplication,
										*aRun->ThemeCustomizationPath);
							if (outcome == bpr::app::detail::appearance_theme_customization_probe_result::pending) {
								break;
							}
							if (outcome == bpr::app::detail::appearance_theme_customization_probe_result::failed) {
								fail_automated_run(aApplication, *aRun);
								break;
							}
							aRun->ThemeCustomizationPassed = true;
						}
						window.resize(1'280, 1'000);
						QApplication::processEvents();
						// The same assertion the appearance probe makes, in the
						// surface that writes the captures. A capture of a
						// clipped comparison is evidence of the wrong thing,
						// and the code that used to sit here could not notice:
						// it was a `qobject_cast` in an `if`, so a shell whose
						// structure had changed simply skipped the call.
						//
						// Fails the run rather than waiting, because a structural
						// fault does not resolve by retrying. The failure moves
						// the run to shutdown, so the tick must still be rearmed
						// for shutdown to finish: returning here left the process
						// running until the harness timeout, which reported this
						// failure as a timeout ([[BPR-0823]]).
						if (!comparison_is_wholly_visible(window, *workbench)) {
							// [[BPR-0863]]. Named with the modality and what it
							// withholds, so a course in the wrong one says so.
							QTextStream{ stdout }
								<< "DIFF_EVIDENCE_COMPARISON_VISIBLE_FAILED:"
								<< bpr::app::detail::github_application_fixture_access::
									   course_modality_facts(aApplication)
								<< '\n';
							fail_automated_run(aApplication, *aRun);
							break;
						}
						// Selected before the rasters are written, not after.
						// BPR-0201: the appearance-gesture assertion changes
						// the mode later in this same process, so a capture
						// only shows the scheme it was taken under and the
						// end-of-run marker is no guide to it.
						if (aRun->DiffEvidenceAppearance.has_value()) {
							static_cast<void>(
								bpr::app::detail::
									github_application_fixture_access::
										apply_appearance_gesture(
											aApplication,
											*aRun->DiffEvidenceAppearance,
											8U));
							QApplication::processEvents();
						}
						aRun->DiffInteractionEvidencePassed = ready
							&& capture_diff_interaction_evidence(
																  window, aRun->DiffEvidenceDirectory);
						if (aRun->DiffInteractionEvidencePassed
							&& aRun->Expectations.ExpectedThreadId.has_value()) {
							const auto thread = window.conversation_model()->index_for_id(
								*aRun->Expectations.ExpectedThreadId);
							window.conversation_view()->setCurrentIndex(thread);
							QApplication::processEvents();
							const auto& anchor                     = workbench->conversation_anchor();
							aRun->ConversationAnchorEvidencePassed = thread.isValid()
								&& anchor.has_value()
								&& anchor->Side == bpr::core::diff_side::right
								&& anchor->Line == 41U
								&& window.conversation_model()->rowCount() == 1
								&& window.conversation_model()
									   ->index_for_id(*aRun->Expectations.ExpectedThreadId)
									   .isValid()
								&& !workbench
										->conversation_anchor_marker_rect(
											bpr::core::diff_side::right)
										.isEmpty();
						}
						aRun->RenderSaved = aRun->ConversationAnchorEvidencePassed
							&& save_render_evidence(
												window,
												aRun->RenderPath,
												aRun->RenderCollapsesFilesDrawer);

						// Measured here, while a classified comparison is on
						// screen and before the reaccept sequence clears it.
						// A theme change must repaint from the retained spans;
						// if it reparses, the submission count says so.
						{
							if (aRun->ThemeCustomizationPath.has_value()) {
								// The customization course already changed colours
								// twice on this selected classified comparison and
								// compared the host submission count exactly. A
								// second mode gesture here would add an unrelated
								// durable write and weaken the one-write contract.
								aRun->SyntaxThemeRepaintPassed
									= aRun->ThemeCustomizationPassed;
							} else {
								const auto adoptedBefore   = aApplication.status()
																 .AdoptedClassifications;
								const auto submittedBefore = aApplication.status()
																 .ClassificationSubmissions;
								const auto switched        = bpr::app::detail::
									github_application_fixture_access::
										select_other_appearance_mode(aApplication);
								QApplication::processEvents();
								aRun->SyntaxThemeRepaintPassed = switched
									&& adoptedBefore > 0U
									&& aApplication.status().ClassificationSubmissions
										== submittedBefore;
							}
						}

						const auto retainedResult    = workbench->current_result();
						const auto retainedSelection = workbench->selection();
						const auto retainedContext   = workbench->current_context();
						const auto unchangedAccepted = aRun->DiffInteractionEvidencePassed
							&& aRun->ConversationAnchorEvidencePassed
							&& bpr::app::detail::github_application_fixture_access::
								reaccept_fixture_revision(aApplication, false);
						QApplication::processEvents();
						const auto unchangedPreserved = unchangedAccepted
							&& workbench->current_result() == retainedResult
							&& workbench->selection() == retainedSelection
							&& workbench->current_context() == retainedContext;
						const auto changedAccepted = unchangedPreserved
							&& bpr::app::detail::github_application_fixture_access::
								reaccept_fixture_revision(aApplication, true);
						QApplication::processEvents();
						aRun->PresentationPassed = aRun->DiffInteractionEvidencePassed
							&& changedAccepted
							&& workbench->current_result() == nullptr
							&& !workbench->current_context().has_value()
							&& workbench->status_text()
								== QStringLiteral("Select a file comparison");
						transition_to_shutdown(aApplication, *aRun);
					} else {
						// [[BPR-0647]]. The overview over the fixture: Overview
						// shows the host-decided page with every file of the
						// pull request and its one action enabled; Continue
						// review returns to Review. The modality the course had
						// is restored before the render evidence, so that
						// evidence is of the state the course reached.
						const auto modalityBefore = window.current_modality();
						window.choose_modality(bpr::qt::review_modality::overview);
						QApplication::processEvents();
						auto* const overview = window.overview_page();
						aRun->OverviewShown  = overview != nullptr && window.showing_overview()
							&& overview->presented()
							&& overview->file_model()->file_count()
								== static_cast<std::size_t>(
									window.files_drawer()->contents()->rowCount())
							&& overview->entry_path().has_value();
						if (overview != nullptr) {
							// [[BPR-1588]]. Start review is gone; ⌘2 is its entry.
							window.choose_modality(bpr::qt::review_modality::review, bpr::core::workbench_modality_entry::choose);
						}
						QApplication::processEvents();
						aRun->OverviewReturned = !window.showing_overview()
							&& window.current_modality() == bpr::qt::review_modality::review;
						window.choose_modality(modalityBefore);
						QApplication::processEvents();
						aRun->PresentationPassed = aRun->OverviewShown && aRun->OverviewReturned;
						if (!aRun->PresentationPassed) {
							QTextStream{ stdout }
								<< "OVERVIEW_COURSE_FAILED shown="
								<< (aRun->OverviewShown ? 1 : 0)
								<< " returned=" << (aRun->OverviewReturned ? 1 : 0)
								<< " files=" << static_cast<unsigned long long>(overview != nullptr ? overview->file_model()->file_count() : 0U)
								<< " drawer=" << window.files_drawer()->contents()->rowCount()
								<< '\n';
						}
						aRun->RenderSaved = save_render_evidence(
							window, aRun->RenderPath, aRun->RenderCollapsesFilesDrawer);
						transition_to_shutdown(aApplication, *aRun);
					}
				}
#else
				fail_automated_run(aApplication, *aRun);
#endif
				break;

#if defined(BPR_BUILD_TESTING)
			case automated_run::stage::epoch_history: {
				const auto evidence = bpr::app::detail::
					github_application_fixture_access::evidence(aApplication);
				if (fixture_epoch_pair_passed(
						window, evidence.BaseOid, evidence.HeadTwoOid)
					&& fixture_epoch_cause_passed(
						*window.epoch_selectors()->history_model(),
						2U,
						bpr::core::epoch_primary_cause::force_push_rebase)) {
					window.epoch_selectors()->whole_pr_action()->trigger();
					advance_fixture_stage(
						*aRun, automated_run::stage::epoch_whole_pr);
				}
				break;
			}

			case automated_run::stage::epoch_refresh: {
				const auto identity            = bpr::app::detail::github_application_fixture_access::epoch_refresh_identity(aApplication);
				aRun->LastEpochRefreshIdentity = fixture_epoch_refresh_identity_text(identity, window);
				aRun->LastEpochRefreshFocused  = identity.TabModality && identity.ActiveTab.has_value();
				const auto evidence            = bpr::app::detail::
					github_application_fixture_access::evidence(aApplication);
				if (fixture_epoch_refresh_identity_passed(identity, window)
					&& fixture_presentation_passed(window, aRun->ExpectedActiveHostText,
												   aRun->Expectations, aRun->LastEpochRefreshFocused)
					&& fixture_epoch_pair_passed(
						window,
						evidence.BaseOid,
						evidence.HeadTwoOid)
					&& fixture_epoch_cause_passed(
						*window.epoch_selectors()->history_model(),
						2U,
						bpr::core::epoch_primary_cause::force_push_rebase)) {
					QTextStream{ stdout }
						<< "EPOCH_REFRESH_PRESENTATION_OK:focused=" << aRun->LastEpochRefreshFocused
						<< ":roots=" << window.conversation_model()->rowCount() << '\n'
						<< "EPOCH_REFRESH_IDENTITY:" << aRun->LastEpochRefreshIdentity << '\n';
					window.epoch_selectors()->whole_pr_action()->trigger();
					advance_fixture_stage(
						*aRun, automated_run::stage::epoch_whole_pr);
				}
				break;
			}

			case automated_run::stage::epoch_whole_pr: {
				const auto evidence = bpr::app::detail::
					github_application_fixture_access::evidence(aApplication);
				auto* const control = window.epoch_selectors();
				if (fixture_epoch_pair_passed(
						window, evidence.BaseOid, evidence.HeadTwoOid)
					&& control->whole_pr_action()->isChecked()) {
					control->previous_upload_action()->trigger();
					advance_fixture_stage(
						*aRun,
						automated_run::stage::epoch_previous_upload);
				}
				break;
			}

			case automated_run::stage::epoch_previous_upload: {
				const auto evidence = bpr::app::detail::
					github_application_fixture_access::evidence(aApplication);
				auto* const control = window.epoch_selectors();
				if (fixture_epoch_pair_passed(
						window, evidence.HeadOneOid, evidence.HeadTwoOid)
					&& control->previous_upload_action()->isChecked()) {
					control->last_reviewed_action()->trigger();
					advance_fixture_stage(
						*aRun,
						automated_run::stage::epoch_last_reviewed);
				}
				break;
			}

			case automated_run::stage::epoch_last_reviewed: {
				const auto evidence = bpr::app::detail::
					github_application_fixture_access::evidence(aApplication);
				auto* const control = window.epoch_selectors();
				if (fixture_epoch_pair_passed(
						window, evidence.HeadOneOid, evidence.HeadTwoOid)
					&& control->last_reviewed_action()->isChecked()) {
					aRun->EpochLeftRow = fixture_anchor_row(
						*control->history_model(),
						1U,
						bpr::core::comparison_anchor_kind::epoch_head);
					aRun->EpochRightRow = fixture_anchor_row(
						*control->history_model(),
						2U,
						bpr::core::comparison_anchor_kind::epoch_base);
					if (aRun->EpochLeftRow < 0 || aRun->EpochRightRow < 0) {
						fail_automated_run(aApplication, *aRun);
						break;
					}
					control->left_selector()->setCurrentIndex(
						aRun->EpochLeftRow);
					advance_fixture_stage(
						*aRun, automated_run::stage::epoch_arbitrary_left);
				}
				break;
			}

			case automated_run::stage::epoch_arbitrary_left: {
				const auto evidence = bpr::app::detail::
					github_application_fixture_access::evidence(aApplication);
				auto* const control = window.epoch_selectors();
				if (fixture_epoch_pair_passed(
						window, evidence.HeadOneOid, evidence.HeadTwoOid)
					&& control->left_selector()->currentIndex()
						== aRun->EpochLeftRow
					&& !control->whole_pr_action()->isChecked()
					&& !control->previous_upload_action()->isChecked()
					&& !control->last_reviewed_action()->isChecked()) {
					control->right_selector()->setCurrentIndex(
						aRun->EpochRightRow);
					advance_fixture_stage(
						*aRun, automated_run::stage::epoch_arbitrary);
				}
				break;
			}

			case automated_run::stage::epoch_arbitrary: {
				const auto evidence = bpr::app::detail::
					github_application_fixture_access::evidence(aApplication);
				auto* const control = window.epoch_selectors();
				if (fixture_epoch_pair_passed(
						window, evidence.HeadOneOid, evidence.BaseOid)
					&& control->left_selector()->currentIndex()
						== aRun->EpochLeftRow
					&& control->right_selector()->currentIndex()
						== aRun->EpochRightRow
					&& !control->whole_pr_action()->isChecked()
					&& !control->previous_upload_action()->isChecked()
					&& !control->last_reviewed_action()->isChecked()) {
					std::swap(aRun->EpochLeftRow, aRun->EpochRightRow);
					control->left_selector()->setCurrentIndex(
						aRun->EpochLeftRow);
					advance_fixture_stage(
						*aRun, automated_run::stage::epoch_reverse_left);
				}
				break;
			}

			case automated_run::stage::epoch_reverse_left: {
				const auto evidence = bpr::app::detail::
					github_application_fixture_access::evidence(aApplication);
				auto* const control = window.epoch_selectors();
				if (fixture_epoch_pair_passed(
						window, evidence.BaseOid, evidence.BaseOid)
					&& control->left_selector()->currentIndex()
						== aRun->EpochLeftRow
					&& control->right_selector()->currentIndex()
						== aRun->EpochLeftRow) {
					control->right_selector()->setCurrentIndex(
						aRun->EpochRightRow);
					advance_fixture_stage(
						*aRun, automated_run::stage::epoch_reverse);
				}
				break;
			}

			case automated_run::stage::epoch_reverse: {
				const auto evidence = bpr::app::detail::
					github_application_fixture_access::evidence(aApplication);
				auto* const control = window.epoch_selectors();
				if (fixture_epoch_pair_passed(
						window, evidence.BaseOid, evidence.HeadOneOid)
					&& control->left_selector()->currentIndex()
						== aRun->EpochLeftRow
					&& control->right_selector()->currentIndex()
						== aRun->EpochRightRow) {
					const auto identical = fixture_anchor_row(
						*control->history_model(),
						2U,
						bpr::core::comparison_anchor_kind::epoch_head);
					if (identical < 0) {
						fail_automated_run(aApplication, *aRun);
						break;
					}
					aRun->EpochLeftRow  = identical;
					aRun->EpochRightRow = identical;
					control->left_selector()->setCurrentIndex(identical);
					advance_fixture_stage(
						*aRun, automated_run::stage::epoch_identical_left);
				}
				break;
			}

			case automated_run::stage::epoch_identical_left: {
				const auto evidence = bpr::app::detail::
					github_application_fixture_access::evidence(aApplication);
				auto* const control = window.epoch_selectors();
				if (fixture_epoch_pair_passed(
						window, evidence.HeadTwoOid, evidence.HeadOneOid)
					&& control->left_selector()->currentIndex()
						== aRun->EpochLeftRow) {
					control->right_selector()->setCurrentIndex(
						aRun->EpochRightRow);
					advance_fixture_stage(
						*aRun, automated_run::stage::epoch_identical);
				}
				break;
			}

			case automated_run::stage::epoch_identical: {
				const auto evidence = bpr::app::detail::
					github_application_fixture_access::evidence(aApplication);
				auto* const control = window.epoch_selectors();
				if (fixture_epoch_pair_passed(
						window, evidence.HeadTwoOid, evidence.HeadTwoOid)
					&& control->left_selector()->currentIndex()
						== aRun->EpochLeftRow
					&& control->right_selector()->currentIndex()
						== aRun->EpochRightRow) {
					aRun->PresentationPassed = true;
					aRun->RenderSaved        = save_render_evidence(
						window, aRun->RenderPath, aRun->RenderCollapsesFilesDrawer);
					// [[BPR-0654]]. Asked for, the epoch course goes on: the seed
					// run marks the first head, the one it opened before its
					// refresh brought the second, as reviewed and stops; the
					// reuse run, open at the second head over the retained cache
					// with both epochs in the history, asks the overview which
					// files changed between the two. Left in Overview so the page
					// is the one publishing.
					if (aRun->OverviewSinceReviewRequested
						&& aRun->EpochPhase
							== bpr::app::detail::github_epoch_fixture_phase::seed) {
						if (bpr::app::detail::github_application_fixture_access::
								mark_head_reviewed(aApplication, evidence.HeadOneOid)) {
							QTextStream{ stdout } << "OVERVIEW_SINCE_REVIEW_SEEDED\n";
						} else {
							aRun->PresentationPassed = false;
							QTextStream{ stdout } << "OVERVIEW_SINCE_REVIEW_FAILED:seed\n";
						}
						transition_to_shutdown(aApplication, *aRun);
					} else if (aRun->OverviewSinceReviewRequested
							   && aRun->EpochPhase
								   == bpr::app::detail::github_epoch_fixture_phase::reuse) {
						window.choose_modality(bpr::qt::review_modality::overview);
						QApplication::processEvents();
						advance_fixture_stage(
							*aRun, automated_run::stage::overview_since_review);
					} else if (aRun->ReviewBehaviourRequested) {
						// [[BPR-0661]]. The seed run chooses two preferences
						// on the page as a reviewer would; the reuse run opens
						// over the same store and must find them honoured.
						advance_fixture_stage(*aRun, automated_run::stage::review_behaviour);
					} else if (aRun->SavedServerRequested) {
						// [[BPR-0660]], [[BPR-0774]]. The seed run keeps an
						// enterprise server as a reviewer would, by choosing it
						// in the account setup; the reuse run opens over the same
						// store and must find that server's card remembering it.
						if (aRun->EpochPhase
							== bpr::app::detail::github_epoch_fixture_phase::seed) {
							// RFC-BPR-0032 amendment r1. The account setup
							// adds an enterprise server when it is chosen.
							window.begin_account_setup(bpr::core::account_setup_server::enterprise, "ghe.kept.example");
							QApplication::processEvents();
							for (auto* const next : window.account_setup()->findChildren<QPushButton*>(QStringLiteral("accountSetupServerContinue"))) {
								if (next->isVisibleTo(window.account_setup())) {
									next->click();
									break;
								}
							}
						}
						advance_fixture_stage(*aRun, automated_run::stage::saved_server);
					} else {
						transition_to_shutdown(aApplication, *aRun);
					}
				}
				break;
			}

			case automated_run::stage::epoch_maintenance_history:
				// Poll, do not race. `stage::open` calls this same predicate
				// and discards a false return, and it is the same predicate:
				// every condition inside it is established asynchronously, so
				// a refusal on one tick means "not yet", not "wrong". Reading
				// it as "wrong" failed the restarted pruned-delete run 163 ms
				// into a 60-second budget it never touched, while the epoch
				// selectors still read "Resolving the exact comparison…" —
				// about one run in three under a loaded matrix, and never in
				// isolation. The budget is what bounds a condition that never
				// becomes true, and `MaintenanceGate` is what names it.
				// BPR-0447.
				if (window.epoch_selectors()->history_model()->epoch_count() >= 2U) {
					if (begin_epoch_maintenance_probe(aApplication, *aRun)
						&& aRun->MaintenanceProbe
							== automated_run::epoch_maintenance_probe::
								verify_deleted
						&& aRun->Stage
							== automated_run::stage::epoch_maintenance_history) {
						aRun->PresentationPassed = true;
						transition_to_shutdown(aApplication, *aRun);
					}
				}
				break;

			case automated_run::stage::epoch_maintenance_select_right: {
				auto* const control = window.epoch_selectors();
				// [[BPR-0664]]. The control blanks the left selector the moment
				// the core starts resolving the anchor the previous stage
				// dispatched, so reading a blank selector as "not applied" and
				// re-asserting on the next 10 ms tick superseded every
				// resolution slower than a tick: each completion arrived one
				// generation stale and the course never left `resolving`.
				// Wait while the core resolves; only a settled core showing
				// another row is asked again (BPR-0655's cure for the defect
				// probe).
				if (aApplication.status().EpochStatus == bpr::core::epoch_status::resolving) {
					break;
				}
				if (control->left_selector()->currentIndex()
					!= aRun->MaintenanceLeftRow) {
					// The previous stage set this index and then advanced. An
					// epoch projection arriving in between repopulates the
					// model and clears the selection, and waiting for an index
					// that was already discarded never ends — which is what
					// made this contract fail about one run in seven.
					//
					// Re-asserting is what the selection needs: the row is
					// still the right one, it merely stopped being selected.
					// The attempt budget still bounds the wait if the row
					// genuinely cannot be selected.
					control->left_selector()->setCurrentIndex(
						aRun->MaintenanceLeftRow);
					break;
				}
				control->right_selector()->setCurrentIndex(
					aRun->MaintenanceRightRow);
				advance_fixture_stage(
					*aRun, automated_run::stage::epoch_maintenance_prune);
				break;
			}

			case automated_run::stage::epoch_maintenance_prune: {
				auto* const control = window.epoch_selectors();
				if (control->left_selector()->currentIndex()
						== aRun->MaintenanceLeftRow
					&& control->right_selector()->currentIndex()
						== aRun->MaintenanceRightRow
					&& control->prune_action()->isEnabled()) {
					accept_maintenance_confirmation(
						QStringLiteral("pruneSelectedEpochsConfirmationDialog"));
					trigger_settings_maintenance(window, control->prune_action());
					advance_fixture_stage(
						*aRun,
						automated_run::stage::epoch_maintenance_prune_result);
				}
				break;
			}

			case automated_run::stage::epoch_maintenance_prune_result: {
				auto* const control  = window.epoch_selectors();
				const auto  provider = bpr::app::detail::
					github_application_fixture_access::evidence(aApplication);
				const auto maintenance = bpr::app::detail::
					github_application_fixture_access::maintenance_evidence(
						aApplication, aRun->MaintenanceTarget);
				if (fixture_epoch_availability_is(*control->history_model(),
												  1U,
												  bpr::core::anchor_availability::pruned)
					&& maintenance.PruneIntentDispatchCount == 1U
					&& maintenance.DeleteIntentDispatchCount == 0U
					&& maintenance.CatalogRevision >= 3
					&& !maintenance.TargetBaseRefPresent
					&& !maintenance.TargetHeadRefPresent
					&& maintenance.NonTargetBaseRefPresent
					&& maintenance.NonTargetHeadRefPresent
					&& maintenance.RepositoryPresent
					&& !maintenance.CacheDeletionMarkerPresent
					&& provider.AccountReadCount == aRun->MaintenanceAccountReads
					&& provider.SmartAcquireCount
						== aRun->MaintenanceSmartAcquires
					&& control->history_model()->statistics().ModelResets
						== aRun->MaintenanceModelResets) {
					aRun->PresentationPassed = true;
					transition_to_shutdown(aApplication, *aRun);
				}
				break;
			}

			case automated_run::stage::epoch_maintenance_delete_result: {
				auto* const control  = window.epoch_selectors();
				const auto  provider = bpr::app::detail::
					github_application_fixture_access::evidence(aApplication);
				const auto maintenance = bpr::app::detail::
					github_application_fixture_access::maintenance_evidence(
						aApplication, aRun->MaintenanceTarget);
				auto* const workbench = window.comparison_surface();
				if (fixture_all_epoch_availability_is(*control->history_model(),
													  bpr::core::anchor_availability::cache_deleted)
					&& maintenance.PruneIntentDispatchCount == 0U
					&& maintenance.DeleteIntentDispatchCount == 1U
					&& !maintenance.TargetBaseRefPresent
					&& !maintenance.TargetHeadRefPresent
					&& !maintenance.NonTargetBaseRefPresent
					&& !maintenance.NonTargetHeadRefPresent
					&& !maintenance.RepositoryPresent
					&& maintenance.CacheDeletionMarkerPresent
					&& maintenance.TargetBaseCacheDeleted
					&& maintenance.TargetHeadCacheDeleted
					&& provider.AccountReadCount == aRun->MaintenanceAccountReads
					&& provider.SmartAcquireCount
						== aRun->MaintenanceSmartAcquires
					&& control->history_model()->statistics().ModelResets
						== aRun->MaintenanceModelResets
					&& workbench->current_result() == nullptr
					&& !workbench->current_context().has_value()
					&& workbench->status_text()
						== QStringLiteral("Comparison invalidated")) {
					aRun->PresentationPassed = true;
					transition_to_shutdown(aApplication, *aRun);
				}
				break;
			}

			case automated_run::stage::overview_since_review: {
				// [[BPR-0654]]. Poll, do not race: the second head is ingested
				// over the seed's retained cache and looked up asynchronously, and
				// the budget bounds a set that never resolves. Two epochs in the
				// history say both heads are retained; a row still "unknown" says
				// the set is not yet decided.
				auto* const overview = window.overview_page();
				if (overview == nullptr || !overview->presented()
					|| window.epoch_selectors()->history_model()->epoch_count() < 2U) {
					break;
				}
				const auto& projection = *overview->projection();
				const auto  undecided  = std::ranges::any_of(
					projection.Files, [](const bpr::application::overview_file_row& aRow) {
						return aRow.Changed == bpr::application::overview_change_since_review::unknown;
					});
				if (undecided || !projection.SinceLastReview.FilesChanged.has_value()) {
					break;
				}
				auto changed = QString{ };
				for (const auto& row : projection.Files) {
					if (row.Changed != bpr::application::overview_change_since_review::unchanged) {
						changed += (changed.isEmpty() ? QString{ } : QStringLiteral(","))
							+ QString::fromStdString(row.Path);
					}
				}
				const auto entry                = QString::fromStdString(projection.EntryPath.value_or(""));
				aRun->OverviewSinceReviewPassed = *projection.SinceLastReview.FilesChanged == 1U
					&& changed == QStringLiteral("review.cpp") && entry == changed
					&& projection.Entry == bpr::application::overview_entry_kind::continue_review;
				QTextStream{ stdout } << "OVERVIEW_SINCE_REVIEW:files="
									  << static_cast<unsigned long long>(*projection.SinceLastReview.FilesChanged)
									  << ":changed=" << changed << ":entry=" << entry << '\n';
				aRun->PresentationPassed = aRun->PresentationPassed && aRun->OverviewSinceReviewPassed;
				transition_to_shutdown(aApplication, *aRun);
				break;
			}

			case automated_run::stage::review_behaviour: {
				// [[BPR-0661]]. Poll, do not race: the host stores the record
				// and publishes it back, and the budget bounds a store that
				// never answers. The seed run retains the original composed Continue
				// gesture after the first-visit Start probe. The reuse run requires
				// the drawer to open on the restored unread filter.
				const auto seed = aRun->EpochPhase
					== bpr::app::detail::github_epoch_fixture_phase::seed;
				// [[BPR-1295]]. "Continue review enters" went with Read: Continue
				// review enters Review with no preference, and the course still
				// proves it does.
				if (seed && !aRun->ReviewBehaviourPreferencesSelected) {
					auto* const unread
						= window.findChild<QToolButton*>(QStringLiteral("commentsFilterUnread"));
					if (unread == nullptr || window.findChild<QToolButton*>(QStringLiteral("continueModalityReview")) != nullptr) {
						fail_automated_run(aApplication, *aRun);
						break;
					}
					unread->click();
					aRun->ReviewBehaviourPreferencesSelected = true;
					break;
				}
				const auto expected = bpr::application::review_behaviour_settings{
					.CommentsFilter = bpr::application::review_comments_filter::unread,
				};
				if (window.behaviour() != expected) {
					break;
				}
				auto passed = false;
				if (seed) {
					window.choose_modality(bpr::qt::review_modality::overview);
					QApplication::processEvents();
					auto* const overview = window.overview_page();
					if (overview == nullptr || !overview->presented()
						|| overview->projection()->Entry
							!= bpr::application::overview_entry_kind::continue_review
						|| !overview->projection()->EntryPath.has_value()
						|| !overview->entry_path().has_value()) {
						break;
					}
					const auto before = bpr::app::detail::
						github_application_fixture_access::review_mutation_evidence(
							aApplication);
					// [[BPR-1588]]. Start review is gone; ⌘2 is its entry.
					window.choose_modality(bpr::qt::review_modality::review, bpr::core::workbench_modality_entry::choose);
					QApplication::processEvents();
					const auto after = bpr::app::detail::
						github_application_fixture_access::review_mutation_evidence(
							aApplication);
					aRun->ContinueReviewEnteredReview = window.current_modality()
						== bpr::qt::review_modality::review;
					aRun->ContinueReviewPublishedNothing
						= before.Submissions == after.Submissions
						&& before.StoredComments == after.StoredComments
						&& before.Replies == after.Replies
						&& before.Resolutions == after.Resolutions;
					passed = aRun->StartReviewEnteredReview
						&& aRun->StartReviewPublishedNothing
						&& aRun->ContinueReviewEnteredReview
						&& aRun->ContinueReviewPublishedNothing;
				} else {
					const auto* const panel = window.conversation_panel();
					QTextStream{ stdout } << "REVIEW_BEHAVIOUR_FILTER_CONTEXT:modality=" << static_cast<int>(window.current_modality())
										  << ":conversation=" << panel->pull_request_conversation() << ":discuss=" << panel->discuss()
										  << ":unread=" << panel->filter_unread_button()->isChecked()
										  << ":unresolved=" << panel->filter_unresolved_button()->isChecked() << '\n';
					// [[BPR-1808]], [[BPR-1818]]. Overview owns separate filters.
					// Restore the first-filter preference in Review, where it applies,
					// and prove that the round trip leaves Overview's filters alone.
					const auto overviewUnread     = panel->filter_unread_button()->isChecked();
					const auto overviewUnresolved = panel->filter_unresolved_button()->isChecked();
					const auto overviewOwnsPanel  = panel->pull_request_conversation() && !panel->discuss();
					window.choose_modality(bpr::qt::review_modality::review, bpr::core::workbench_modality_entry::choose);
					QApplication::processEvents();
					passed = overviewOwnsPanel && !overviewUnread && !overviewUnresolved
						&& window.current_modality() == bpr::qt::review_modality::review
						&& !panel->pull_request_conversation() && !panel->discuss()
						&& panel->filter_unread_button()->isChecked() && !panel->filter_unresolved_button()->isChecked();
					window.choose_modality(bpr::qt::review_modality::overview);
					QApplication::processEvents();
					passed = passed && panel->pull_request_conversation() && !panel->discuss()
						&& panel->filter_unread_button()->isChecked() == overviewUnread
						&& panel->filter_unresolved_button()->isChecked() == overviewUnresolved;
					window.choose_modality(bpr::qt::review_modality::review, bpr::core::workbench_modality_entry::choose);
					QApplication::processEvents();
				}
				QTextStream{ stdout } << (seed ? "REVIEW_BEHAVIOUR_SEEDED" : "REVIEW_BEHAVIOUR")
									  << ":continue=review:filter=unread:honoured="
									  << (passed ? 1 : 0);
				if (seed) {
					QTextStream{ stdout }
						<< ":start=review:start-publication=none:continue-publication=none";
				}
				QTextStream{ stdout } << '\n';
				aRun->PresentationPassed = aRun->PresentationPassed && passed;
				transition_to_shutdown(aApplication, *aRun);
				break;
			}

			case automated_run::stage::saved_server: {
				// [[BPR-0660]], [[BPR-0774]]. Poll, do not race: the queue host
				// stores the server and publishes it back. The seed run requires
				// exactly the stored record to reach the window; the reuse run
				// opens over the same store and requires the server offered as a
				// host, its card remembering exactly that record, which is what a
				// kept server is for.
				if (window.account_setup() == nullptr) {
					transition_to_shutdown(aApplication, *aRun);
					break;
				}
				const auto seed = aRun->EpochPhase
					== bpr::app::detail::github_epoch_fixture_phase::seed;
				const auto expected = bpr::application::saved_server{
					.Hostname = "ghe.kept.example",
					.Account  = "",
				};
				const auto cards      = window.server_cards();
				const auto card       = std::ranges::find_if(cards, [](const bpr::qt::server_card* const aCard) {
					return aCard->hostname() == "ghe.kept.example";
				});
				const auto offered    = card != cards.end();
				const auto remembered = offered && (*card)->presentation().Remembered == expected;
				const auto kept       = seed
					? std::ranges::find(window.kept_servers(), expected) != window.kept_servers().end()
					: remembered;
				if (!kept) {
					break;
				}
				const auto passed = kept && (seed || offered);
				QTextStream{ stdout } << (seed ? "SAVED_SERVER_SEEDED" : "SAVED_SERVER")
									  << ":host=ghe.kept.example:kept=" << (kept ? 1 : 0)
									  << ":offered=" << (offered ? 1 : 0) << '\n';
				aRun->PresentationPassed = aRun->PresentationPassed && passed;
				transition_to_shutdown(aApplication, *aRun);
				break;
			}

			case automated_run::stage::appearance:
				if (
					aRun->Appearance.SignalObserved
					&& aRun->Appearance.ObservedColorScheme
						== Qt::ColorScheme::Dark
					&& ++aRun->Appearance.GlobalPollTicks >= 10U) {
					aRun->Appearance.GlobalPollTicks = 0U;
					const auto globalScheme          = macos_global_color_scheme();
					if (
						globalScheme
						!= aRun->Appearance.ObservedGlobalColorScheme) {
						aRun->Appearance.SettleAttempts = 0U;
					}
					aRun->Appearance.ObservedGlobalColorScheme = globalScheme;
				}
				if (
					aRun->Appearance.SignalObserved
					&& aRun->Appearance.ObservedColorScheme
						== Qt::ColorScheme::Dark
					&& aRun->Appearance.ObservedGlobalColorScheme
						== Qt::ColorScheme::Dark
					&& QGuiApplication::styleHints()->colorScheme()
						== Qt::ColorScheme::Dark
					&& ++aRun->Appearance.SettleAttempts >= 50U) {
					// The schemes have settled; the owner has not necessarily
					// come back. Wait for the focus the measurement below
					// requires, rather than measuring into its absence and
					// reporting the owner's trip to System Settings as a state
					// failure. Bounded only by the run budget, which is checked
					// at the top of every tick before this switch, so the wait
					// cannot outlive the run. BPR-0391.
					aRun->Appearance.OwnerReturnEvaluated         = true;
					aRun->Appearance.OwnerWindowActive            = window.isActiveWindow();
					aRun->Appearance.OwnerApplicationActiveWindow = QApplication::activeWindow() == &window;
					aRun->Appearance.OwnerExactFocus              = QApplication::focusWidget()
						== aRun->Appearance.InitialFocus;
					if (!native_appearance_owner_returned(window, *aRun)) {
						if (!aRun->Appearance.WaitingForOwnerReturn) {
							++aRun->Appearance.OwnerWaitEpisode;
							QTextStream stream{ stdout };
							stream
								<< "NATIVE_APPEARANCE_WAITING_FOR_OWNER_RETURN:"
								<< static_cast<unsigned long long>(
									   aRun->Appearance.OwnerWaitEpisode)
								<< '\n'
								<< "NATIVE_APPEARANCE_OWNER_WINDOW_ACTIVE:"
								<< (aRun->Appearance.OwnerWindowActive ? "true" : "false")
								<< '\n'
								<< "NATIVE_APPEARANCE_OWNER_APPLICATION_ACTIVE_WINDOW:"
								<< (aRun->Appearance.OwnerApplicationActiveWindow ? "true" : "false")
								<< '\n'
								<< "NATIVE_APPEARANCE_OWNER_EXACT_FOCUS:"
								<< (aRun->Appearance.OwnerExactFocus ? "true" : "false")
								<< '\n';
							stream.flush();
							aRun->Appearance.WaitingForOwnerReturn = true;
						}
						break;
					}
					if (!aRun->Appearance.OwnerReturnReported) {
						QTextStream stream{ stdout };
						stream << "NATIVE_APPEARANCE_OWNER_RETURNED\n";
						stream.flush();
						aRun->Appearance.OwnerReturnReported = true;
					}
					// A later loss starts a new indexed wait episode instead of
					// silently re-arming the old one.
					aRun->Appearance.WaitingForOwnerReturn = false;
					const auto* const appearanceWorkbench
						= window.comparison_surface();
					aRun->Appearance.ObservedDiffPalette
						= appearanceWorkbench->palette();
					aRun->Appearance.ObservedDiffFont
						= appearanceWorkbench->font();
					const auto finalGeometryStatistics
						= appearanceWorkbench->statistics();
					const auto finalGeometryRebuilds
						= finalGeometryStatistics.GeometryRebuilds;
					aRun->Appearance.DiffGeometryRebuildDelta
						= finalGeometryRebuilds
							>= aRun->Appearance.InitialDiffGeometryRebuilds
						? finalGeometryRebuilds
							- aRun->Appearance.InitialDiffGeometryRebuilds
						: 0U;
					const auto historyStart
						= aRun->Appearance.InitialDiffGeometryHistorySize;
					const auto historyEnd
						= finalGeometryStatistics.GeometryRebuildHistorySize;
					const auto historyCount                        = historyEnd >= historyStart
						? historyEnd - historyStart
						: 0U;
					aRun->Appearance.DiffGeometryRebuildCauseCount = std::min(
						historyCount,
						aRun->Appearance.DiffGeometryRebuildCauses.size());
					for (
						auto index = std::size_t{ 0U };
						index < aRun->Appearance.DiffGeometryRebuildCauseCount;
						++index) {
						aRun->Appearance.DiffGeometryRebuildCauses[index]
							= finalGeometryStatistics.GeometryRebuildHistory[historyStart + index];
					}
					aRun->Appearance.DiffGeometryAttributionComplete
						= !aRun->Appearance.InitialDiffGeometryHistoryOverflow
						&& !finalGeometryStatistics.GeometryRebuildHistoryOverflow
						&& historyEnd >= historyStart
						&& historyCount
							== aRun->Appearance.DiffGeometryRebuildDelta
						&& historyCount
							<= aRun->Appearance.DiffGeometryRebuildCauses.size();
					const auto stateBeforeRender = native_appearance_dark_state_passed(window, *aRun);
					auto       changedCapture    = stateBeforeRender
						? capture_normalized_render(window)
						: native_appearance_capture_result{ };
					aRun->Appearance.ChangedCaptureDisposition
						= changedCapture.Disposition;
					const auto stateAfterRender = stateBeforeRender
						&& !changedCapture.Image.isNull()
						&& native_appearance_dark_state_passed(window, *aRun);
					aRun->Appearance.StatePassed  = stateAfterRender;
					aRun->Appearance.PixelsDiffer = aRun->Appearance.StatePassed
						&& aRun->Appearance.InitialRender.size()
							== changedCapture.Image.size()
						&& aRun->Appearance.InitialRender.devicePixelRatio()
							== changedCapture.Image.devicePixelRatio()
						&& !same_render_pixels(
														aRun->Appearance.InitialRender,
														changedCapture.Image);
					if (aRun->Appearance.PixelsDiffer) {
						aRun->Appearance.ChangedRender
							= std::move(changedCapture.Image);
					}
					// BPR-0114 proper. The scheme has moved and the mode is
					// still System, so the profile's variant must have moved
					// with it.
					aRun->Appearance.VariantAfterChange
						= static_cast<int>(aApplication.status().ProfileVariant);
					aRun->Appearance.ProfileFollowsPassed
						= aRun->Appearance.VariantBeforeChange
							== static_cast<int>(bpr::core::appearance_variant::light)
						&& aRun->Appearance.VariantAfterChange
							== static_cast<int>(bpr::core::appearance_variant::dark)
						&& aApplication.status().ProfileMode
							== bpr::core::appearance_mode::system;

					// And the other half, which needs no further help from the
					// owner: with the operating system still reporting Dark,
					// select an explicit Light mode and require the variant to
					// be light. An explicit mode that merely happened to agree
					// with the scheme would prove nothing, so this is asserted
					// while the two disagree.
					const auto explicitSelected = bpr::app::detail::
						github_application_fixture_access::select_appearance_mode(
							aApplication, bpr::core::appearance_mode::light);
					QApplication::processEvents();
					aRun->Appearance.VariantUnderExplicit
						= static_cast<int>(aApplication.status().ProfileVariant);
					const auto restored = bpr::app::detail::
						github_application_fixture_access::select_appearance_mode(
							aApplication, bpr::core::appearance_mode::system);
					QApplication::processEvents();
					aRun->Appearance.VariantBackOnSystem
						= static_cast<int>(aApplication.status().ProfileVariant);
					aRun->Appearance.ExplicitIgnoresPassed = explicitSelected
						&& restored
						&& QGuiApplication::styleHints()->colorScheme()
							== Qt::ColorScheme::Dark
						&& aRun->Appearance.VariantUnderExplicit
							== static_cast<int>(bpr::core::appearance_variant::light)
						&& aRun->Appearance.VariantBackOnSystem
							== static_cast<int>(bpr::core::appearance_variant::dark);

					aRun->PresentationPassed = aRun->Appearance.StatePassed
						&& aRun->Appearance.PixelsDiffer
						&& aRun->Appearance.ProfileFollowsPassed
						&& aRun->Appearance.ExplicitIgnoresPassed;
					transition_to_shutdown(aApplication, *aRun);
				}
				break;
#endif

			case automated_run::stage::shutdown:
				if (aApplication.status().ShutdownComplete) {
					finish_automated_run(aApplication, *aRun);
					return;
				}
				break;
			}
			QTimer::singleShot(10, &window, *tick);
		};
		QTimer::singleShot(0, &aApplication.window(), *tick);
	}

#if defined(BPR_BUILD_TESTING)
	enum class native_notification_stage {
		connect,
		await_connection,
		await_rule_surface,
		await_quiet_baseline,
		await_changed_head,
		await_submission,
		await_activation,
		shutdown,
	};

	struct native_notification_run
	{
		native_notification_stage   Stage = native_notification_stage::connect;
		std::chrono::milliseconds   Budget{ };
		automated_clock::time_point Started;
		bool                        Attended                  = false;
		bool                        RequestCut                = false;
		bool                        ActivationCut             = false;
		bool                        SignalObservationCut      = false;
		bool                        Failed                    = false;
		std::size_t                 PlatformActivationSignals = 0U;
		QSystemTrayIcon*            PlatformTray              = nullptr;
	};

	[[nodiscard]] auto notification_fixture_ref() -> bpr::core::pull_request_ref
	{
		return {
			.Host       = "github.com",
			.Account    = "octo-reviewer",
			.Repository = "octo-org/review-repository",
			.Number     = 17,
		};
	}

	void fail_native_notification_run(
		bpr::app::github_application& aApplication,
		native_notification_run&      aRun,
		const std::string_view        aReason)
	{
		QTextStream{ stdout }
			<< "NATIVE_NOTIFICATION_REFUSED:"
			<< QString::fromUtf8(aReason.data(), static_cast<qsizetype>(aReason.size()))
			<< '\n'
			<< Qt::flush;
		aRun.Failed = true;
		aRun.Stage  = native_notification_stage::shutdown;
		aApplication.begin_shutdown();
	}

	[[nodiscard]] auto exact_notification_queue_item(
		bpr::qt::workbench_window&        aWindow,
		const bpr::core::attention_bucket aBucket) -> bool
	{
		if (aWindow.queue_landing()->rowCount() != 1) {
			return false;
		}
		const auto item = aWindow.queue_landing()->item_at(
			aWindow.queue_landing()->index(0));
		return item.has_value() && item->Ref == notification_fixture_ref()
			&& item->Membership.Role == bpr::core::github_role::none
			&& item->Membership.MatchedRule
			&& item->Membership.Rule
			== bpr::core::observer_rule{
				   .Kind    = bpr::core::observer_rule_kind::repository,
				   .Pattern = "octo-org/review-repository",
			   }
		&& item->Bucket == aBucket;
	}

	void schedule_native_notification_run(
		bpr::app::github_application&                  aApplication,
		const std::shared_ptr<native_notification_run> aRun)
	{
		aRun->Started = automated_clock::now();
		// [[BPR-0861]]. The profile runtime owns the sink (BPR-0705), so its tray
		// is no child of the window; ask the runtime for it.
		aRun->PlatformTray = bpr::app::detail::github_application_fixture_access::notification_tray(
			aApplication);
		if (!aRun->SignalObservationCut) {
			if (aRun->PlatformTray == nullptr) {
				fail_native_notification_run(
					aApplication, *aRun, "platform_tray_not_composed");
			} else {
				QObject::connect(
					aRun->PlatformTray,
					&QSystemTrayIcon::messageClicked,
					&aApplication.window(),
					[aWeakRun = std::weak_ptr<native_notification_run>{ aRun }] {
						if (const auto aLockedRun = aWeakRun.lock()) {
							++aLockedRun->PlatformActivationSignals;
						}
					});
			}
		}
		auto tick = std::make_shared<std::function<void()>>();
		*tick     = [&aApplication,
					 aRun,
					 tick,
					 alive = aApplication.liveness()] {
			if (alive.expired()) {
				return;
			}
			if (aRun->Stage != native_notification_stage::shutdown
				&& automated_clock::now() - aRun->Started >= aRun->Budget) {
				fail_native_notification_run(
					aApplication, *aRun, "automated_budget_exhausted");
			}

			auto& window = aApplication.window();
			switch (aRun->Stage) {
			case native_notification_stage::connect: {
				// Before anything is armed, because this is the precondition
				// every later marker silently assumed. macOS Notification
				// Center registers applications by bundle identity; a process
				// without one cannot request authorization, never gains a
				// System Settings entry, and its delivery requests go nowhere.
				// The course substitutes the display boundary, so it is exactly
				// the fact the course cannot otherwise notice, and an entire
				// attended packet was built on a bare Mach-O that no banner
				// could ever have been addressed to. Refused rather than
				// reported: a preflight that passes here is claiming a banner is
				// possible. BPR-0392.
				const auto identity = notification_bundle_identity();
				QTextStream{ stdout }
					<< "NATIVE_NOTIFICATION_BUNDLE_IDENTITY:" << identity << '\n'
					<< Qt::flush;
				if (identity == QStringLiteral("none")) {
					fail_native_notification_run(
						aApplication, *aRun, "bundle_identity_absent");
					break;
				}
				window.github_connect_action()->trigger();
				aRun->Stage = native_notification_stage::await_connection;
				break;
			}

			case native_notification_stage::await_connection:
				if (window.github_status_text() == "GitHub account connected."
					&& window.github_open_action()->isEnabled()) {
					// [[BPR-0771]]. A pull request is named in the Home bar; the locator is retired.
					window.home_open_bar()->setText(QStringLiteral("%1/%2#%3").arg(QStringLiteral("octo-org"), QStringLiteral("review-repository"), QString::number(17)));
					window.home_open_action()->trigger();
					window.queue_rule_kind_selector()->setCurrentIndex(
						window.queue_rule_kind_selector()->findData(static_cast<int>(
							bpr::core::observer_rule_kind::repository)));
					window.queue_rule_pattern_editor()->setText(
						QStringLiteral("octo-org/review-repository"));
					aRun->Stage = native_notification_stage::await_rule_surface;
				}
				break;

			case native_notification_stage::await_rule_surface:
				if (window.add_queue_rule_action()->isEnabled()) {
					window.add_queue_rule_action()->trigger();
					aRun->Stage = native_notification_stage::await_quiet_baseline;
				}
				break;

			case native_notification_stage::await_quiet_baseline: {
				const auto evidence = bpr::app::detail::
					github_application_fixture_access::queue_notification_evidence(
						aApplication);
				if (!window.remove_queue_rule_action()->isEnabled()
					|| !exact_notification_queue_item(
						window, bpr::core::attention_bucket::quiet)) {
					break;
				}
				if (evidence.RequestsAttempted != 0U || evidence.Submitted != 0U
					|| evidence.DisplaySubmissions != 0U
					|| aRun->PlatformActivationSignals != 0U
					|| evidence.LastSubmitted.has_value()) {
					fail_native_notification_run(
						aApplication, *aRun, "quiet_baseline_requested_notification");
					break;
				}
				QTextStream{ stdout }
					<< "NATIVE_NOTIFICATION_QUIET_BASELINE_OK\n"
					<< Qt::flush;
				window.github_refresh_action()->trigger();
				aRun->Stage = native_notification_stage::await_changed_head;
				break;
			}

			case native_notification_stage::await_changed_head:
				if (!exact_notification_queue_item(
						window,
						bpr::core::attention_bucket::changed_since_my_review)) {
					break;
				}
				if (aRun->RequestCut) {
					const auto evidence = bpr::app::detail::
						github_application_fixture_access::queue_notification_evidence(
							aApplication);
					if (evidence.RequestsAttempted != 0U || evidence.Submitted != 0U
						|| evidence.DisplaySubmissions != 0U
						|| aRun->PlatformActivationSignals != 0U
						|| evidence.LastSubmitted.has_value()) {
						fail_native_notification_run(
							aApplication, *aRun, "request_cut_reached_sink");
						break;
					}
					aRun->Stage = native_notification_stage::shutdown;
					aApplication.begin_shutdown();
					break;
				}
				aRun->Stage = native_notification_stage::await_submission;
				break;

			case native_notification_stage::await_submission: {
				const auto evidence = bpr::app::detail::
					github_application_fixture_access::queue_notification_evidence(
						aApplication);
				const auto expected = bpr::application::delivered_notification{
					.Title  = "octo-org/review-repository #17",
					.Body   = "The code moved after you reviewed it.",
					.Target = bpr::application::queue_notification_target{
						.Ref = notification_fixture_ref(),
					},
				};
				if (evidence.RequestsAttempted != 1U || evidence.Submitted != 1U
					|| evidence.LastSubmitted != std::optional{ expected }) {
					break;
				}
				if (!aRun->Attended && evidence.DisplaySubmissions != 1U) {
					fail_native_notification_run(
						aApplication, *aRun, "display_boundary_not_reached");
					break;
				}
				if (aRun->PlatformActivationSignals != 0U
					|| evidence.Activations != 0U || evidence.Selections != 0U) {
					fail_native_notification_run(
						aApplication, *aRun, "activation_signal_before_click");
					break;
				}
				QTextStream{ stdout }
					<< "NATIVE_NOTIFICATION_REQUEST_SUBMITTED_OK\n"
					<< "NATIVE_NOTIFICATION_PAYLOAD:octo-org/review-repository #17|"
					<< "The code moved after you reviewed it.\n"
					<< (aRun->Attended
							? "NATIVE_NOTIFICATION_AWAITING_PLATFORM_CLICK\n"
							: "NATIVE_NOTIFICATION_DISPLAY_BOUNDARY_OK\n")
					<< Qt::flush;
				if (!aRun->Attended) {
					// Cocoa may keep an unattended command-line test application
					// natively inactive. Establish only Qt's logical active window;
					// the real notification selection path must still acquire focus.
					QT_WARNING_PUSH
					QT_WARNING_DISABLE_DEPRECATED
					QApplication::setActiveWindow(&window);
					QT_WARNING_POP
					QApplication::processEvents();
					if (QApplication::activeWindow() != &window) {
						fail_native_notification_run(
							aApplication,
							*aRun,
							"qt_active_window_not_acquired");
						break;
					}
					QTextStream{ stdout }
						<< "NATIVE_NOTIFICATION_QT_ACTIVE_WINDOW_OK\n"
						<< Qt::flush;
					if (aRun->PlatformTray == nullptr) {
						fail_native_notification_run(
							aApplication, *aRun, "platform_tray_not_composed");
						break;
					}
					aRun->PlatformTray->messageClicked();
				}
				aRun->Stage = native_notification_stage::await_activation;
				break;
			}

			case native_notification_stage::await_activation: {
				const auto evidence = bpr::app::detail::
					github_application_fixture_access::queue_notification_evidence(
						aApplication);
				if (evidence.Activations != 1U) {
					break;
				}
				if (aRun->PlatformActivationSignals != 1U) {
					fail_native_notification_run(
						aApplication, *aRun, "tray_signal_count_mismatch");
					break;
				}
				QTextStream{ stdout }
					<< "NATIVE_NOTIFICATION_TRAY_SIGNAL_OK\n"
					<< Qt::flush;
				if (aRun->ActivationCut) {
					if (evidence.Selections != 0U) {
						fail_native_notification_run(
							aApplication, *aRun, "activation_cut_selected_row");
						break;
					}
				} else {
					const auto selected = window.selected_queue_item();
					if (evidence.Selections != 1U || !selected.has_value()
						|| selected->Ref != notification_fixture_ref()
						|| QApplication::focusWidget() != window.home_list()->current_view()) {
						break;
					}
					QTextStream{ stdout }
						<< "NATIVE_NOTIFICATION_ACTIVATION_OK\n"
						<< "NATIVE_NOTIFICATION_EXACT_LANDING_SELECTION_OK\n"
						<< Qt::flush;
				}
				aRun->Stage = native_notification_stage::shutdown;
				aApplication.begin_shutdown();
				break;
			}

			case native_notification_stage::shutdown:
				if (!aApplication.status().ShutdownComplete) {
					break;
				}
				if (!aRun->Failed
					&& !aApplication.status().ShutdownCleanupFailed) {
					QTextStream{ stdout } << "NATIVE_NOTIFICATION_SHUTDOWN_OK\n";
					if (aRun->RequestCut) {
						QTextStream{ stdout }
							<< "NATIVE_NOTIFICATION_REQUEST_CUT_OK\n";
					} else if (aRun->ActivationCut) {
						QTextStream{ stdout }
							<< "NATIVE_NOTIFICATION_ACTIVATION_CUT_OK\n";
					} else if (aRun->Attended) {
						QTextStream{ stdout }
							<< "NATIVE_NOTIFICATION_ATTENDED_RUN_OK\n";
					} else {
						QTextStream{ stdout }
							<< "NATIVE_NOTIFICATION_ATTENDED_CONTRACT_OK\n";
					}
				} else if (!aRun->Failed) {
					// [[BPR-0875]]. The refusal keeps its wording; the source it
					// refused on follows it.
					const auto detail = aApplication.shutdown_cleanup_detail();
					QTextStream{ stdout }
						<< "NATIVE_NOTIFICATION_REFUSED:shutdown_cleanup_failed\n"
						<< "NATIVE_NOTIFICATION_CLEANUP_SOURCE:"
						<< QString::fromStdString(detail.empty() ? std::string{ "unnamed" } : detail)
						<< "\n";
				}
				aApplication.request_quit(
					aRun->Failed || aApplication.status().ShutdownCleanupFailed
						? EXIT_FAILURE
						: EXIT_SUCCESS);
				return;
			}
			QTimer::singleShot(10, &window, *tick);
		};
		QTimer::singleShot(0, &aApplication.window(), *tick);
	}
#endif

}

auto main(int argc, char** argv) -> int
{
	bpr::app::detail::terminal_diagnostics terminalDiagnostics;
#if defined(__APPLE__) && !defined(BPR_BUILD_TESTING)
	if (const auto preflight = run_designated_live_preflight_probe(argc, argv);
		preflight.has_value()) {
		return *preflight;
	}
	// BPR-0262 fact_4, and the reason it has to be here rather than anywhere
	// more convenient: attended authority is refused unless the exact bound
	// supervisor launched this process, and that has to be settled before
	// QApplication exists and before any public observation. Everything below
	// this line has already decided the process is allowed to run.
	//
	// Only the flag's presence is read here. Whether the approval itself is
	// well-formed is settled further down, because a malformed approval and an
	// unauthenticated parent are different refusals and answering the second
	// first is what keeps a direct launch from learning anything.
	if (raw_has_argument(argc, argv, "--attended-designated-live-approval")) {
		const auto image      = bpr::app::designated_live_provenance::running_executable_path();
		const auto supervisor = image.has_value()
			? bpr::app::designated_live_provenance::supervisor_image_for(*image)
			: std::nullopt;
		if (!supervisor.has_value()
			|| !bpr::app::designated_live_provenance::authenticate_supervisor(
				*supervisor)) {
			// Deliberately the same words a malformed approval produces. A
			// caller that cannot authenticate learns that it failed, not which
			// check refused it.
			std::fputs("STARTUP_FAILED\n", stdout);
			return EXIT_FAILURE;
		}
	}
#endif
	if (!bpr::app::restrict_installed_runtime(argc, argv)) {
		bpr::app::detail::record_terminal_diagnostic("INSTALLED_RUNTIME_REFUSED\n");
		return EXIT_FAILURE;
	}
	// [[BPR-0974]]. A tests-disabled Windows image keeps its Qt resources in a
	// bundle beside it. Registered here, before anything reads a resource, and
	// declared before QApplication so the registration outlives every Qt
	// object. A missing or different bundle ends startup instead of leaving
	// the window without its icon, Dif or syntax highlighting. A graph that
	// embeds its resources gets an empty owner.
	const auto installedResources = bpr::app::load_image_resources();
	if (!installedResources) {
		const auto file    = bpr::app::installed_resources_file_name;
		const auto refusal = bpr::app::installed_resources_refusal_name(installedResources.error());
		bpr::app::detail::terminal_text_stream{ } << "INSTALLED_RESOURCES_REFUSED:"
												  << QLatin1StringView{ file.data(), static_cast<qsizetype>(file.size()) } << ':'
												  << QLatin1StringView{ refusal.data(), static_cast<qsizetype>(refusal.size()) } << '\n';
		return EXIT_FAILURE;
	}
	QApplication qtApplication{ argc, argv };
	// The owner, 2026-11-15: Settings… in the macOS application menu too,
	// where Qt's Cocoa integration otherwise says Preferences…. Before any
	// menu bar is built.
	bpr::qt::install_application_menu_wording(qtApplication);
	// [[BPR-2279]]. A trackpad gesture moves only the scroller it began in,
	// momentum included, wherever one scroller sits in another.
	bpr::qt::nested_scroll_latch::install();
	// [[BPR-1437]]. Read once, now that QApplication has taken its own options.
	const auto launchLine = bpr::app::command_line::parse(QCoreApplication::arguments().mid(1), launch_options());
	if (!launchLine || !launchLine->words().isEmpty()) {
		QTextStream{ stdout } << (launchLine || !profile_launch_option(launchLine.error().Option) ? "LAUNCH_ARGUMENTS_INVALID\n" : "PROFILE_LAUNCH_ARGUMENTS_INVALID\n");
		return EXIT_FAILURE;
	}
	const auto launch        = launch_arguments{ *launchLine };
	const auto profileLaunch = profile_launch_from(launch);
	if (!profileLaunch) {
		QTextStream{ stdout } << "PROFILE_LAUNCH_ARGUMENTS_INVALID\n";
		return EXIT_FAILURE;
	}
#if defined(__linux__)
	// [[BPR-1024]]. Keys go to the window the X server focused, not to one
	// whose activation the window manager may have refused.
	bpr::app::xcb_activation_host activationHost;
#endif
	QApplication::setQuitOnLastWindowClosed(false);
	QCoreApplication::setApplicationName(QStringLiteral("BetterPullReview"));
	QGuiApplication::setApplicationDisplayName(
		QStringLiteral("BetterPullReview"));
	QCoreApplication::setApplicationVersion(QStringLiteral(BPR_VERSION));
	QCoreApplication::setOrganizationName(
		QStringLiteral("BetterPullReview"));
	QApplication::setWindowIcon(application_icon());
	// [[BPR-1270]]. The bundled default code font, before anything composes
	// an appearance. A failure is not fatal: the default code font is then
	// the platform's fixed font.
	[[maybe_unused]] const auto bundledCodeFont = bpr::qt::register_bundled_code_font();

#if defined(BPR_BUILD_TESTING)
	if (launch.has("--code-font-probe")) {
		// The fresh profile's code font as the composition would apply it,
		// resolved by this process's font database.
		const auto defaults = bpr::qt::default_typography_settings();
		const auto font     = bpr::qt::to_presentation_font(defaults.Code);
		const auto resolved = QFontInfo{ font };
		const auto family   = QString::fromStdString(defaults.Code.Font.Family);
		const auto valid    = bundledCodeFont
			&& family == bpr::qt::bundled_code_font_family()
			&& resolved.family() == family && resolved.fixedPitch();
		QTextStream{ stdout }
			<< "CODE_FONT_PROBE registered=" << (bundledCodeFont ? "yes" : "no")
			<< " default=\"" << family << "\" resolved=\"" << resolved.family()
			<< "\" fixed_pitch=" << (resolved.fixedPitch() ? "yes" : "no") << '\n'
			<< (valid ? "CODE_FONT_OK\n" : "CODE_FONT_INVALID\n");
		return valid ? EXIT_SUCCESS : EXIT_FAILURE;
	}
	if (launch.has("--application-icon-probe")) {
		const auto icon  = QApplication::windowIcon();
		const auto valid = !icon.isNull()
			&& !icon.pixmap(QSize{ 16, 16 }).isNull()
			&& !icon.pixmap(QSize{ 256, 256 }).isNull()
			&& !icon.pixmap(QSize{ 512, 512 }).isNull();
		QTextStream{ stdout }
			<< (valid ? "APPLICATION_ICON_OK\n" : "APPLICATION_ICON_INVALID\n");
		return valid ? EXIT_SUCCESS : EXIT_FAILURE;
	}
#endif

	try {
		auto config = bpr::app::github_application_config{
			.EnterpriseHostname = std::nullopt,
		};
		// Automated evidence runs exercise the real host with a private temporary
		// profile, so they never compete for the interactive owner's lease. In
		// every build ([[BPR-0820]]); `automated_run_uses_private_profile` names
		// the runs that choose their root some other way. The directory is owned
		// by this scope and outlives `desktop`, which is declared after it.
		auto automatedData        = std::unique_ptr<QTemporaryDir>{ };
		auto automatedProfileRoot = std::optional<std::filesystem::path>{ };
		if (automated_run_uses_private_profile(launch)) {
			automatedData = std::make_unique<QTemporaryDir>(
				QDir::temp().filePath(QStringLiteral("bpr-automated-profile-XXXXXX")));
			if (!automatedData->isValid()) {
				QTextStream{ stdout } << "STARTUP_FAILED\n";
				return EXIT_FAILURE;
			}
			const auto automatedParent = native_filesystem_path(
				QFileInfo{ automatedData->path() }.canonicalFilePath());
			// Narrowed with the stores' own definition of owner-private, so the
			// seam adds no platform refusal of its own: `mkdtemp`'s `0700`
			// already is that on POSIX, but a Windows temporary directory
			// inherits its parent's access-control list. The `data` leaf does
			// not exist yet, and the composition creates it under the same
			// rule, as it creates any default root.
			if (!bpr::adapters::sqlite::make_storage_root_owner_private(
					automatedParent)) {
				QTextStream{ stdout } << "AUTOMATED_PROFILE_PRIVATE_FAILED\n";
				return EXIT_FAILURE;
			}
			automatedProfileRoot       = automatedParent / "data";
			config.ApplicationDataRoot = automatedProfileRoot;
		}
		config.Profile             = profileLaunch->Profile;
		config.ProfileLaunchIntent = profileLaunch->Intent;
#if !defined(BPR_BUILD_TESTING)
		// The launch reader refuses a repeated option. A tests-enabled build
		// declares neither of these, so it refuses both as unknown options.
		const auto attendedApproval = launch.has("--attended-designated-live-approval");
		const auto replayReset      = launch.has("--initialize-or-reset-designated-live-replay-state");
		if (attendedApproval && replayReset) {
			QTextStream{ stdout } << "STARTUP_FAILED\n";
			return EXIT_FAILURE;
		}
		const auto applicationDataRoot = native_filesystem_path(
											 QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation))
											 .lexically_normal();
		if (replayReset) {
			if (argc != 2
				|| !bpr::app::initialize_or_reset_designated_live_replay_state(
					applicationDataRoot)) {
				QTextStream{ stdout } << "STARTUP_FAILED\n";
				return EXIT_FAILURE;
			}
			QTextStream{ stdout } << "DESIGNATED_LIVE_REPLAY_STATE_READY\n";
			return EXIT_SUCCESS;
		}
		if (attendedApproval) {
			const auto approval = launch.value("--attended-designated-live-approval");
			if (!approval.has_value()) {
				QTextStream{ stdout } << "STARTUP_FAILED\n";
				return EXIT_FAILURE;
			}
			const auto approvalPath = std::filesystem::path{ std::string{ *approval } };
			if (!approvalPath.is_absolute()
				|| approvalPath.lexically_normal() != approvalPath) {
				QTextStream{ stdout } << "STARTUP_FAILED\n";
				return EXIT_FAILURE;
			}
			const auto executableUtf8             = QCoreApplication::applicationFilePath().toUtf8();
			config.AttendedDesignatedLiveApproval = approvalPath;
			config.ApplicationDataRoot            = applicationDataRoot;
			config.RunningExecutable              = std::filesystem::path{ std::string{
				executableUtf8.constData(), static_cast<std::size_t>(executableUtf8.size()) } };
			config.AttendedSourceSha256           = bpr::app::attended_source_sha256;
			config.BuildConfiguration             = BPR_BUILD_CONFIGURATION;
			config.BuildTesting                   = false;
	#if !defined(__APPLE__)
			// The capsule, its supervisor, and the provenance handshake are the
			// macOS designated-live path (BPR-0352); no other platform ships
			// one, so an attended approval here has nothing to verify against
			// and refuses. A tests-off build on Windows or Linux did not
			// compile this branch at all until the refusal was written
			// (BPR-0440).
			QTextStream{ stdout } << "STARTUP_FAILED\n";
			return EXIT_FAILURE;
	#else
			// fact_5. The supervisor digest is computed here rather than
			// accepted, from the fixed position stage one occupies inside this
			// capsule -- the same derivation the handshake above already used
			// to decide whose reply to believe.
			const auto supervisorImage
				= bpr::app::designated_live_provenance::supervisor_image_for(
					config.RunningExecutable);
			if (!supervisorImage.has_value()) {
				QTextStream{ stdout } << "STARTUP_FAILED\n";
				return EXIT_FAILURE;
			}
			auto supervisorFile = QFile{ QString::fromStdString(
				supervisorImage->string()) };
			if (!supervisorFile.open(QIODevice::ReadOnly)) {
				QTextStream{ stdout } << "STARTUP_FAILED\n";
				return EXIT_FAILURE;
			}
			auto supervisorHash = QCryptographicHash{ QCryptographicHash::Sha256 };
			if (!supervisorHash.addData(&supervisorFile)) {
				QTextStream{ stdout } << "STARTUP_FAILED\n";
				return EXIT_FAILURE;
			}
			config.AttendedSupervisorSha256
				= supervisorHash.result().toHex().toStdString();
			// The inventory describes the capsule and therefore cannot live
			// inside it, so this one is supplied by the supervisor that
			// verified it. A wrong value renders a subject the operator never
			// approved, which refuses; it cannot make a bad capsule pass.
			const auto inventoryDigest = launch.value("--attended-designated-live-inventory-sha256");
			if (!inventoryDigest.has_value()) {
				QTextStream{ stdout } << "STARTUP_FAILED\n";
				return EXIT_FAILURE;
			}
			config.AttendedInventorySha256 = std::string{ *inventoryDigest };
	#endif
		}
#endif
		if (const auto host = launch.value("--ghes-host");
			host.has_value()) {
			config.EnterpriseHostname = std::string{ *host };
		}
		auto enterpriseHostname = config.EnterpriseHostname;

#if defined(BPR_BUILD_TESTING)
		if (launch.has("--network-isolation-probe")) {
			const auto denied = bpr::app::detail::
				github_application_fixture_access::network_isolation_probe();
			QTextStream{ stdout }
				<< (denied ? "APPLICATION_NETWORK_ISOLATION_DENIED\n"
						   : "APPLICATION_NETWORK_ISOLATION_NOT_DENIED\n");
			return denied ? EXIT_SUCCESS : EXIT_FAILURE;
		}
		// [[BPR-0515]]. Tests-enabled only, and deliberately so: this is the
		// one flag that changes where the shipped device-authorization wire
		// dials, and a released binary must not carry a way to redirect its
		// own egress from a command line. The string exists nowhere else, so
		// the RFC-BPR-0017 fixture-seam scan can prove its absence from a
		// tests-disabled Release by looking for it.
		//
		// What it buys is one gate's determinism.
		// `application_device_authorization_unavailable` is exempt from the
		// Windows AppContainer ([[BPR-0362]]), so on Windows nothing denied
		// the connect and the gate's expectation depended on reaching
		// github.com. With this the denial is the application's own, on every
		// platform, and the expectation is the local `failed` macOS and Linux
		// already recorded.
		config.NetworkDenied               = launch.has("--network-denied");
		const auto testApplicationDataRoot = launch.value("--test-application-data-root");
		if (testApplicationDataRoot.has_value()) {
			config.ApplicationDataRoot = std::filesystem::path{
				std::string{ *testApplicationDataRoot }
			};
		}
		auto fixtureName            = std::string{ };
		auto expectedActiveHostText = std::string{ };
		auto fixtureExpectations    = fixture_run_expectations{ };
		auto selectedFixture        = std::optional<
			bpr::app::detail::github_public_path_fixture>{ };
		auto fixtureOptions                = bpr::app::detail::github_public_path_fixture_options{ };
		fixtureOptions.Profile             = profileLaunch->Profile;
		fixtureOptions.ProfileLaunchIntent = profileLaunch->Intent;
		// Read here rather than beside the other device flag further down,
		// because the fixture options are assembled before that point.
		fixtureOptions.RegisteredDeviceCourse = launch.has("--device-authorization-registered-course");
		// RFC-BPR-0032 amendment r1. `--attended-account-setup-look`: Home's
		// in-window account setup, signed out, over the registered device
		// fixture and two synthetic gh accounts. The device fixture answers
		// pending until the look approves the shown code.
		auto accountSetupApproval = std::shared_ptr<std::atomic_bool>{ };
		if (launch.has("--attended-account-setup-look")) {
			accountSetupApproval                      = std::make_shared<std::atomic_bool>(true);
			fixtureOptions.RegisteredDeviceCourse     = true;
			fixtureOptions.DeviceAuthorizationPending = accountSetupApproval;
			auto second                               = bpr::app::detail::github_public_path_fixture_options::github_cli_discovery_account{ };
			second.Hostname                           = "github.com";
			second.Login                              = "octo-second";
			second.Active                             = false;
			auto first                                = bpr::app::detail::github_public_path_fixture_options::github_cli_discovery_account{ };
			first.Hostname                            = "github.com";
			first.Login                               = "octo-reviewer";
			fixtureOptions.GithubCliDiscoveryAccounts = std::vector{ std::move(first), std::move(second) };
		}
		// [[BPR-0536]]. The renewal course composes the registered grant and
		// two more seams: a real second vault slot and the documented renewal
		// answer. Read here for the same reason as the line above it.
		fixtureOptions.DeviceRefreshCourse = launch.has("--device-authorization-refresh-course");
		// [[BPR-0540]]. The orphan course composes the renewal course's graph
		// -- the registered capability and the second vault slot -- and adds
		// the one thing no run of this process could produce: material already
		// in that slot when the run starts. Read here with the two above it
		// because the fixture options are assembled before the run flags.
		fixtureOptions.SeedOrphanedRefreshMaterial = launch.has("--device-authorization-orphan-course");
		fixtureOptions.DeviceRefreshCourse         = fixtureOptions.DeviceRefreshCourse
			|| fixtureOptions.SeedOrphanedRefreshMaterial;
		// [[BPR-0657]]. The threaded-reply course refreshes the pull request
		// after publishing, so the fixture replays its read script.
		// [[BPR-1741]]. With `--reaction-probe` the fixture serves
		// reactions and resolves threads; with the threaded-reply course too,
		// the course goes on to them, and alone it is an attended look.
		fixtureOptions.ServesReactions = launch.has("--reaction-probe");
		// [[BPR-1774]]. With `--description-edit-probe` the viewer is the pull
		// request's author and the fixture edits its description; with the
		// threaded-reply course too, the course goes on to it.
		fixtureOptions.EditsDescription = launch.has("--description-edit-probe");
		// [[BPR-1775]]. With `--comment-edit-probe` the fixture edits the
		// replies it published; with the threaded-reply course too, the course
		// goes on to edit one.
		fixtureOptions.EditsComments = launch.has("--comment-edit-probe");
		// [[BPR-1804]]. With `--reviewer-request-probe` the fixture searches
		// reviewers and requests reviews; with the threaded-reply course too,
		// the course goes on to request one from People.
		fixtureOptions.RequestsReviewers = launch.has("--reviewer-request-probe");
		// [[BPR-1852]]. With `--draft-state-probe` the viewer is the author of
		// a draft and the fixture changes its draft state; with the
		// threaded-reply course too, the course goes on to Ready for review.
		fixtureOptions.ChangesDraftState = launch.has("--draft-state-probe");
		// [[BPR-2460]]. The author-worktree look is of the viewer's own draft:
		// a fixture whose viewer already is the author is read as a draft.
		// [[BPR-2684]]. With `--author-worktree-open` it is read as it is: an
		// open pull request, whose worktree wears no chip.
		fixtureOptions.ServesDraft     = launch.has("--attended-author-worktree") && !launch.has("--author-worktree-open");
		fixtureOptions.ResolvesThreads = launch.has("--threaded-reply-probe") || fixtureOptions.ServesReactions;
		// [[BPR-0932]]. Attended Home/Recent navigation reopens the same
		// recording through either public preview or the fixture account.
		fixtureOptions.RepeatReadSessions = fixtureOptions.ResolvesThreads
			|| launch.has("--attended-launch");
		// The renewal course is the registered course plus a renewal, so it
		// composes the registered capability rather than a second one. Every
		// stage up to the vault store is the same graph, which is what makes
		// the rotation after it evidence about the shipped composition.
		fixtureOptions.RegisteredDeviceCourse
			= fixtureOptions.RegisteredDeviceCourse
			|| fixtureOptions.DeviceRefreshCourse;
		// RFC-BPR-0016 construction cut. Composes the device host with no
		// browser capability, which is what every build had before
		// [[BPR-0516]] composed one.
		fixtureOptions.PublicPreviewEnabledCourse
			= launch.has("--public-preview-enabled-course");
		fixtureOptions.PublicPreviewGhesCourse
			= launch.has("--public-preview-ghes-course");
		fixtureOptions.TimelineCourse = launch.value("--public-preview-history-course").value_or("");
		fixtureOptions.EmptyHistoricalTimeline
			= launch.has("--public-preview-empty-timeline-course");
		fixtureOptions.UnfetchableFirstHistoricalHead
			= launch.has("--public-preview-unfetchable-first-head-course");
		// [[BPR-1083]]. The label-authoring course types `:qu:` with the helper
		// on, to show it stays text ([[BPR-1565]]), and reads the pull request
		// again after publishing.
		const auto labelAuthoringProbe    = launch.has("--label-authoring-probe");
		fixtureOptions.LabelHelper        = launch.has("--label-helper") || labelAuthoringProbe;
		fixtureOptions.RepeatReadSessions = fixtureOptions.RepeatReadSessions || labelAuthoringProbe;
		// [[BPR-1331]]. The private progress course across a push: `before`
		// on the first head, `after` on the pushed one, over one data root.
		const auto reviewProgressPushProbe = launch.value("--review-progress-push-probe");
		// [[BPR-1326]]. The file-switch course reads again after publishing.
		const auto publishedFileSwitchProbe  = launch.has("--published-file-switch-probe");
		const auto publishedFileSwitchTiming = launch.value("--published-file-switch-timing");
		fixtureOptions.RepeatReadSessions    = fixtureOptions.RepeatReadSessions || publishedFileSwitchProbe;
		// [[BPR-1345]]. The start-a-review course reads again after publishing.
		const auto startReviewCourse      = launch.value("--start-review-course");
		fixtureOptions.RepeatReadSessions = fixtureOptions.RepeatReadSessions || startReviewCourse.has_value();
		// [[BPR-1541]]. The restored course holds the review list's reads, so
		// the restarted window shows the reason its record kept before Check
		// status answers.
		if (startReviewCourse == std::optional<std::string_view>{ "restored" }) {
			fixtureOptions.ReviewSubmissionServer                   = std::make_shared<bpr::app::detail::review_submission_fixture_state>();
			fixtureOptions.ReviewSubmissionServer->StallReviewReads = true;
		}
		// [[BPR-1478]]. The refresh-pick course reads the pull request again.
		const auto refreshPickCourseName = launch.value("--refresh-pick-course");
		auto       refreshPickCourse     = std::optional<bpr::app::detail::refresh_pick_course>{ };
		if (refreshPickCourseName == std::optional<std::string_view>{ "refresh" }) {
			refreshPickCourse = bpr::app::detail::refresh_pick_course::refresh;
		} else if (refreshPickCourseName == std::optional<std::string_view>{ "reread" }) {
			refreshPickCourse = bpr::app::detail::refresh_pick_course::reread;
		}
		fixtureOptions.RepeatReadSessions = fixtureOptions.RepeatReadSessions || refreshPickCourse.has_value();
		// [[BPR-1862]]. The draft-delete course.
		const auto draftDeleteCourseName = launch.value("--draft-delete-course");
		const auto draftDeleteCourse     = [&]() -> std::optional<bpr::app::detail::draft_delete_course> {
			using course = bpr::app::detail::draft_delete_course;
			for (const auto& [name, value] : std::array{ std::pair{ std::string_view{ "line" }, course::line }, std::pair{ std::string_view{ "off-hunk" }, course::off_hunk },
														 std::pair{ std::string_view{ "agent" }, course::agent }, std::pair{ std::string_view{ "reopened" }, course::reopened } }) {
				if (draftDeleteCourseName == std::optional{ name }) {
					return value;
				}
			}
			return std::nullopt;
		}();
		// [[BPR-1374]]. The unsent-reply course reads again on its Refresh.
		const auto replyDraftCourseName = launch.value("--reply-draft-course");
		const auto replyDraftCourse     = [&]() -> std::optional<bpr::app::detail::reply_draft_course> {
			using course = bpr::app::detail::reply_draft_course;
			for (const auto& [name, value] : std::array{ std::pair{ std::string_view{ "refresh" }, course::refresh }, std::pair{ std::string_view{ "edited" }, course::edited },
														 std::pair{ std::string_view{ "write" }, course::write }, std::pair{ std::string_view{ "restart" }, course::restart },
														 std::pair{ std::string_view{ "deleted" }, course::deleted }, std::pair{ std::string_view{ "kept" }, course::kept },
														 std::pair{ std::string_view{ "resolved" }, course::resolved },
														 // [[BPR-1745]]. The outdated-thread reply.
														 std::pair{ std::string_view{ "outdated-publish" }, course::outdated_publish },
														 std::pair{ std::string_view{ "outdated-write" }, course::outdated_write },
														 std::pair{ std::string_view{ "outdated-restart" }, course::outdated_restart } }) {
				if (replyDraftCourseName == std::optional{ name }) {
					return value;
				}
			}
			return std::nullopt;
		}();
		// RFC-BPR-0124 ([[BPR-2112]]). Push and post replies' GitHub steps:
		// read again, replies, resolutions and review requests.
		const auto feedbackResponseCourse    = launch.has("--feedback-response-course");
		fixtureOptions.RepeatReadSessions    = fixtureOptions.RepeatReadSessions || replyDraftCourse.has_value() || feedbackResponseCourse;
		fixtureOptions.ResolvesThreads       = fixtureOptions.ResolvesThreads || feedbackResponseCourse;
		fixtureOptions.RequestsReviewers     = fixtureOptions.RequestsReviewers || feedbackResponseCourse;
		fixtureOptions.ThreadOriginalCommits = fixtureOptions.ThreadOriginalCommits || feedbackResponseCourse;
		fixtureOptions.SuppressDeviceBrowser = launch.has("--device-authorization-browser-absent");
		// [[BPR-0526]] construction cut. The window still mounts the device
		// sign-in panel; composition adopts neither of its edges, so it is
		// drawn and inert while the flow stays reachable through this
		// self-test.
		fixtureOptions.DisableDeviceAuthorizationPanelComposition = launch.has("--device-authorization-panel-absent");
		if (const auto fixture = launch.value("--github-fixture");
			fixture.has_value()) {
			if (*fixture == "github-com") {
				selectedFixture        = bpr::app::detail::github_public_path_fixture::github_com;
				fixtureName            = "github.com";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = synthetic_fixture_expectations();
			} else if (*fixture == "modified-missing-endpoint-v1") {
				selectedFixture                              = bpr::app::detail::github_public_path_fixture::profile_window_restoration_v1;
				fixtureName                                  = "modified-missing-endpoint-v1";
				expectedActiveHostText                       = "github.com";
				fixtureExpectations                          = synthetic_fixture_expectations();
				fixtureOptions.ModifiedMissingEndpointCourse = true;
			} else if (*fixture == "tour-moved-v1") {
				// [[BPR-2676]]. The reading fixture with the pull request the
				// tour-moved course pushes: both heads served to one run.
				selectedFixture                = bpr::app::detail::github_public_path_fixture::profile_window_restoration_v1;
				fixtureName                    = "tour-moved-v1";
				expectedActiveHostText         = "github.com";
				fixtureExpectations            = synthetic_fixture_expectations();
				fixtureOptions.TourMovedCourse = true;
			} else if (*fixture == "ghes-3.18") {
				selectedFixture        = bpr::app::detail::github_public_path_fixture::ghes_3_18;
				fixtureName            = "ghes-3.18";
				expectedActiveHostText = "ghe.example.invalid";
				fixtureExpectations    = synthetic_fixture_expectations();
			} else if (*fixture == "uiforetw-74") {
				selectedFixture = bpr::app::detail::github_public_path_fixture::uiforetw_74;
				fixtureName     = "uiforetw-74";
				// The recorded pull request is on github.com, so the active-host
				// text is github.com's. Only the served pull request differs.
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner               = "google",
					.Repository          = "UIforETW",
					.Number              = 74,
					.ExpectedTitle       = "add CLR runtime tracing support",
					.ExpectedAccountText = "MikeMarcin (@MikeMarcin)",
					// Measured against the recording, not assumed: it carries no
					// review, no review thread and no issue comment, and the
					// conversation model's roots are exactly those three kinds.
					.ExpectedConversationRows = 0,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "commit-filter-v1") {
				// RFC-BPR-0089. Constructed: a source change, a regeneration of
				// 300 files and follow-ups to both, for judging the Commits tab
				// and its filters; see `scripts/build_commit_filter_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::commit_filter_v1;
				fixtureName            = "commit-filter-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-fixtures",
					.Repository               = "commit-filter",
					.Number                   = 89,
					.ExpectedTitle            = "Change the generator input and regenerate",
					.ExpectedAccountText      = "fixture-author (@fixture-author)",
					.ExpectedConversationRows = 0,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "commit-selection-v1") {
				// [[BPR-2248]]. commit-filter-v1's chain with a merge of the base
				// branch among its four commits, for judging the Commits tab's
				// agent prompts; see `scripts/build_commit_filter_fixture.py --merges`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::commit_selection_v1;
				fixtureName            = "commit-selection-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-fixtures",
					.Repository               = "commit-selection",
					.Number                   = 2248,
					.ExpectedTitle            = "Change the generator input and regenerate",
					.ExpectedAccountText      = "fixture-author (@fixture-author)",
					.ExpectedConversationRows = 0,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "nested-folders-v1") {
				// [[BPR-1213]]. Constructed, not recorded: several folders,
				// nested subfolders and a root file, for judging the Overview's
				// folder rows. It carries no review, thread or comment.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::nested_folders_v1;
				fixtureName            = "nested-folders-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-fixtures",
					.Repository               = "nested-folders",
					.Number                   = 21,
					.ExpectedTitle            = "Move renderer, shaders and widgets into nested folders",
					.ExpectedAccountText      = "fixture-author (@fixture-author)",
					.ExpectedConversationRows = 0,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "line-details-v1") {
				// [[BPR-1334]]. Constructed long changed lines for judging Line
				// details; see `scripts/build_line_details_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::line_details_v1;
				fixtureName            = "line-details-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-fixtures",
					.Repository               = "line-details",
					.Number                   = 34,
					.ExpectedTitle            = "Explain export failures in one sentence and widen the weekly totals",
					.ExpectedAccountText      = "fixture-author (@fixture-author)",
					.ExpectedConversationRows = 0,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "flag-move-v1") {
				// [[BPR-1996]], RFC-BPR-0100 AC08. A loader moved unchanged behind
				// a flag; see `scripts/build_flag_move_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::flag_move_v1;
				fixtureName            = "flag-move-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-fixtures",
					.Repository               = "flag-move",
					.Number                   = 41,
					.ExpectedTitle            = "Read settings as TOML behind --strict-toml",
					.ExpectedAccountText      = "fixture-author (@fixture-author)",
					.ExpectedConversationRows = 0,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "intraline-v1") {
				// [[BPR-1537]]. Constructed everyday changed lines for judging
				// intraline emphasis; see `scripts/build_intraline_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::intraline_v1;
				fixtureName            = "intraline-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-fixtures",
					.Repository               = "intraline",
					.Number                   = 37,
					.ExpectedTitle            = "Rename the comparison helpers and tidy their messages",
					.ExpectedAccountText      = "fixture-author (@fixture-author)",
					.ExpectedConversationRows = 0,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "conventional-comments-v1") {
				// [[BPR-1083]]. The nested-folders pull request with labelled
				// review threads; see `scripts/build_conventional_comments_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::conventional_comments_v1;
				fixtureName            = "conventional-comments-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-fixtures",
					.Repository               = "nested-folders",
					.Number                   = 21,
					.ExpectedTitle            = "Move renderer, shaders and widgets into nested folders",
					.ExpectedAccountText      = "fixture-author (@fixture-author)",
					.ExpectedConversationRows = 6,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "returning-review-v1") {
				// RFC-BPR-0116 ([[BPR-2073]], [[BPR-2074]]). conventional-comments-v1
				// read by a returning reviewer; see
				// `scripts/build_returning_review_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::returning_review_v1;
				fixtureName            = "returning-review-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-fixtures",
					.Repository               = "nested-folders",
					.Number                   = 21,
					.ExpectedTitle            = "Move renderer, shaders and widgets into nested folders",
					.ExpectedAccountText      = "jiayin (@jiayin)",
					.ExpectedConversationRows = 6,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "babysat-update-v1" || *fixture == "babysat-quiet-update-v1") {
				// RFC-BPR-0140 ([[BPR-2559]]). A reviewed pull request whose next
				// push merges the base branch in; see
				// `scripts/build_returning_review_fixture.py`.
				// One frozen look serves both: its launcher passes the
				// environment through, so the owner's command can ask for #32.
				const auto quiet = *fixture == "babysat-quiet-update-v1"
					|| (launch.has("--attended-babysat-update") && qEnvironmentVariable("BPR_ATTENDED_BABYSAT_QUIET") == QStringLiteral("1"));
				selectedFixture        = quiet ? bpr::app::detail::github_public_path_fixture::babysat_quiet_update_v1 : bpr::app::detail::github_public_path_fixture::babysat_update_v1;
				fixtureName            = quiet ? "babysat-quiet-update-v1" : "babysat-update-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-fixtures",
					.Repository               = "babysat-update",
					.Number                   = quiet ? 32 : 31,
					.ExpectedTitle            = quiet ? "Clamp sizes before the frame" : "Clamp sizes and keys before the frame",
					.ExpectedAccountText      = "octo-reviewer (@octo-reviewer)",
					.ExpectedConversationRows = 0,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "check-failure-v1") {
				// RFC-BPR-0119 ([[BPR-2080]]). returning-review-v1 with failed
				// checks; see `scripts/build_check_failure_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::check_failure_v1;
				fixtureName            = "check-failure-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-fixtures",
					.Repository               = "nested-folders",
					.Number                   = 21,
					.ExpectedTitle            = "Move renderer, shaders and widgets into nested folders",
					.ExpectedAccountText      = "jiayin (@jiayin)",
					.ExpectedConversationRows = 6,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "overview-labels-v1" || *fixture == "insights-budget-v1") {
				// [[BPR-1089]]. The nested-folders pull request with many
				// labelled conversations; see `scripts/build_overview_labels_fixture.py`.
				selectedFixture        = *fixture == "insights-budget-v1" ? bpr::app::detail::github_public_path_fixture::insights_budget_v1 : bpr::app::detail::github_public_path_fixture::overview_labels_v1;
				fixtureName            = std::string{ *fixture };
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-fixtures",
					.Repository               = "nested-folders",
					.Number                   = 21,
					.ExpectedTitle            = "Move renderer, shaders and widgets into nested folders",
					.ExpectedAccountText      = "fixture-author (@fixture-author)",
					.ExpectedConversationRows = 39,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "markdown-images-v1") {
				// RFC-BPR-0084. The nested-folders pull request whose bodies hold
				// GitHub's image forms; see `scripts/build_markdown_images_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::markdown_images_v1;
				fixtureName            = "markdown-images-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                          = "bpr-fixtures",
					.Repository                     = "nested-folders",
					.Number                         = 21,
					.ExpectedTitle                  = "Show the weekly export summary as a card",
					.ExpectedAccountText            = "fixture-author (@fixture-author)",
					.ExpectedConversationRows       = 2,
					.ExpectedConversationIdentities = { "issue-comment:IC_mi_1", "issue-comment:IC_mi_2" },
					.ExpectedThreadId               = std::nullopt,
				};
			} else if (*fixture == "markdown-parity-v1") {
				// [[BPR-1543]]. The nested-folders pull request whose bodies are
				// the GitHub-parity Markdown fixtures; see
				// `scripts/build_markdown_parity_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::markdown_parity_v1;
				fixtureName            = "markdown-parity-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                          = "bpr-fixtures",
					.Repository                     = "nested-folders",
					.Number                         = 21,
					.ExpectedTitle                  = "Move the cache writer onto the serialized lane",
					.ExpectedAccountText            = "fixture-author (@fixture-author)",
					.ExpectedConversationRows       = 4,
					.ExpectedConversationIdentities = { "issue-comment:IC_mp_1", "issue-comment:IC_mp_2", "issue-comment:IC_mp_3", "issue-comment:IC_mp_4" },
					.ExpectedThreadId               = std::nullopt,
				};
			} else if (*fixture == "markdown-code-v1") {
				// [[BPR-1562]]. The conventional-comments pull request whose
				// bodies hold fenced code and suggestions; see
				// `scripts/build_markdown_code_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::markdown_code_v1;
				fixtureName            = "markdown-code-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-fixtures",
					.Repository               = "nested-folders",
					.Number                   = 21,
					.ExpectedTitle            = "Move the cache writer onto the serialized lane",
					.ExpectedAccountText      = "fixture-author (@fixture-author)",
					.ExpectedConversationRows = 7,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "markdown-html-v1") {
				// [[BPR-1544]]. The nested-folders pull request whose bodies are
				// the GitHub-parity HTML fixtures; see
				// `scripts/build_markdown_html_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::markdown_html_v1;
				fixtureName            = "markdown-html-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                          = "bpr-fixtures",
					.Repository                     = "nested-folders",
					.Number                         = 21,
					.ExpectedTitle                  = "Speed up the cache writer and fix the crash on resume",
					.ExpectedAccountText            = "fixture-author (@fixture-author)",
					.ExpectedConversationRows       = 3,
					.ExpectedConversationIdentities = { "issue-comment:IC_mh_1", "issue-comment:IC_mh_2", "issue-comment:IC_mh_3" },
					.ExpectedThreadId               = std::nullopt,
				};
			} else if (*fixture == "status-attention-v1") {
				// [[BPR-1589]]. overview-labels-v1 read by a reviewer with failed
				// checks; see `scripts/build_status_attention_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::status_attention_v1;
				fixtureName            = "status-attention-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-fixtures",
					.Repository               = "nested-folders",
					.Number                   = 21,
					.ExpectedTitle            = "Move renderer, shaders and widgets into nested folders",
					.ExpectedAccountText      = "tbutler (@tbutler)",
					.ExpectedConversationRows = 39,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "inline-drawer-v1") {
				// [[BPR-1290]]. conventional-comments-v1's threads plus a long
				// file with eight; see `scripts/build_inline_drawer_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::inline_drawer_v1;
				fixtureName            = "inline-drawer-v1";
				expectedActiveHostText = "github.com";
				// Fourteen threads, each its root then its posts in order.
				auto identities = std::vector<std::string>{ };
				for (auto thread = 1; const auto posts : { 4, 3, 2, 2, 2, 2, 3, 1, 4, 5, 8, 3, 3, 2 }) {
					identities.push_back("review-thread:PRRT_cc_" + std::to_string(thread));
					for (auto post = 1; post <= posts; ++post) {
						identities.push_back("review-comment:PRRC_cc_" + std::to_string(thread) + "_" + std::to_string(post));
					}
					++thread;
				}
				fixtureExpectations = {
					.Owner                          = "bpr-fixtures",
					.Repository                     = "inline-drawer",
					.Number                         = 22,
					.ExpectedTitle                  = "Keep the conversation cards in the ui folder",
					.ExpectedAccountText            = "fixture-author (@fixture-author)",
					.ExpectedConversationRows       = 14,
					.ExpectedConversationIdentities = std::move(identities),
					.ExpectedThreadId               = std::nullopt,
				};
			} else if (*fixture == "conversations-v1") {
				// [[BPR-1293]]. Prototype v2's pull request; see
				// `scripts/build_conversations_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::conversations_v1;
				fixtureName            = "conversations-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-fixtures",
					.Repository               = "conversations",
					.Number                   = 418,
					.ExpectedTitle            = "Keep the selected conversation across a rebuild",
					.ExpectedAccountText      = "fixture-author (@fixture-author)",
					.ExpectedConversationRows = 21,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "threads-im-in-v1") {
				// [[BPR-2471]]. conversations-v1 with its viewer's outdated
				// threads and open questions; see
				// `scripts/build_threads_im_in_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::threads_im_in_v1;
				fixtureName            = "threads-im-in-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-fixtures",
					.Repository               = "conversations",
					.Number                   = 418,
					.ExpectedTitle            = "Keep the selected conversation across a rebuild",
					.ExpectedAccountText      = "fixture-author (@fixture-author)",
					.ExpectedConversationRows = 23,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "bot-threads-v1") {
				// [[BPR-2504]]. conversations-v1 with threads by two GitHub
				// Apps; see `scripts/build_bot_threads_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::bot_threads_v1;
				fixtureName            = "bot-threads-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-fixtures",
					.Repository               = "conversations",
					.Number                   = 418,
					.ExpectedTitle            = "Keep the selected conversation across a rebuild",
					.ExpectedAccountText      = "fixture-author (@fixture-author)",
					.ExpectedConversationRows = 26,
					.ExpectedThreadId         = std::nullopt,
				};
			} else if (*fixture == "promo-v1") {
				// [[BPR-1676]]. The promotional captures' pull request; see
				// `scripts/build_promo_fixture.py`.
				selectedFixture        = bpr::app::detail::github_public_path_fixture::promo_v1;
				fixtureName            = "promo-v1";
				expectedActiveHostText = "github.com";
				fixtureExpectations    = {
					.Owner                    = "bpr-demo",
					.Repository               = "lantern",
					.Number                   = 512,
					.ExpectedTitle            = "Pace frames to the display's vblank instead of sleeping",
					.ExpectedAccountText      = "sam (@sam)",
					.ExpectedConversationRows = 8,
					.ExpectedThreadId         = std::nullopt,
				};
			} else {
				QTextStream{ stdout } << "PUBLIC_PATH_FAILED\n";
				return EXIT_FAILURE;
			}
		}
		const auto epochFixtureRoot      = launch.value("--epoch-fixture-root");
		const auto epochFixturePhase     = launch.value("--epoch-fixture-phase");
		const auto epochMaintenanceProbe = launch.value("--epoch-maintenance-probe");
		if (epochFixtureRoot.has_value() != epochFixturePhase.has_value()
			|| (epochFixtureRoot.has_value()
				&& !selectedFixture.has_value())) {
			QTextStream{ stdout }
				<< "EPOCH_FIXTURE_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		if (epochFixtureRoot) {
			fixtureOptions.ApplicationDataRoot = std::filesystem::path{ std::string{ *epochFixtureRoot } };
			if (*epochFixturePhase == "seed") {
				fixtureOptions.EpochPhase = bpr::app::detail::github_epoch_fixture_phase::seed;
			} else if (*epochFixturePhase == "reuse") {
				fixtureOptions.EpochPhase = bpr::app::detail::github_epoch_fixture_phase::reuse;
			} else if (*epochFixturePhase == "single") {
				// A persistent application data root with no epoch phase. The
				// enum already had this state and it was the default; naming
				// it is what lets a probe that cares about durable settings
				// rather than about epochs choose a root, without a second
				// flag meaning the same thing or a weakened root/phase gate.
				fixtureOptions.EpochPhase = bpr::app::detail::github_epoch_fixture_phase::single;
			} else {
				QTextStream{ stdout }
					<< "EPOCH_FIXTURE_CONFIGURATION_FAILED\n";
				return EXIT_FAILURE;
			}
		}
		// Seed, reuse, and every maintenance probe compare a second head against
		// a first. A fixture that records one head cannot run a reduced version
		// of those courses, so the pairing is refused here rather than degraded
		// into the single-head course, which would print a phase marker for a
		// phase the run never took. Asked of the serving descriptor, so a
		// fixture added later answers for itself.
		if (selectedFixture.has_value()
			&& (fixtureOptions.EpochPhase
					!= bpr::app::detail::github_epoch_fixture_phase::single
				|| epochMaintenanceProbe.has_value())
			&& !bpr::app::detail::
				   github_public_path_fixture_serves_second_head(
					   *selectedFixture)) {
			QTextStream{ stdout } << "EPOCH_FIXTURE_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		auto selectedMaintenanceProbe = automated_run::epoch_maintenance_probe::none;
		if (epochMaintenanceProbe) {
			if (!epochFixtureRoot
				|| fixtureOptions.EpochPhase
					!= bpr::app::detail::github_epoch_fixture_phase::reuse) {
				QTextStream{ stdout }
					<< "EPOCH_MAINTENANCE_CONFIGURATION_FAILED\n";
				return EXIT_FAILURE;
			}
			if (*epochMaintenanceProbe == "prune") {
				selectedMaintenanceProbe = automated_run::epoch_maintenance_probe::prune;
			} else if (*epochMaintenanceProbe == "verify-pruned-delete") {
				selectedMaintenanceProbe = automated_run::
					epoch_maintenance_probe::verify_pruned_and_delete;
			} else if (*epochMaintenanceProbe == "verify-deleted") {
				selectedMaintenanceProbe = automated_run::epoch_maintenance_probe::verify_deleted;
			} else {
				QTextStream{ stdout }
					<< "EPOCH_MAINTENANCE_CONFIGURATION_FAILED\n";
				return EXIT_FAILURE;
			}
		}
#endif

		const auto selfTest = launch.has("--self-test");
		const auto deviceProbe
			= launch.has("--device-authorization-probe");
		// [[BPR-0537]]. Tests-enabled only, like the browser probe below.
		// In a released image this flag suppressed the device probe's own
		// cancel, so `--self-test --device-authorization-probe
		// --device-authorization-registered-course` polled GitHub until the
		// run budget expired. Every registration that passes it is a
		// tests-enabled row, so gating it costs no course; what it buys is
		// the string's absence from a tests-disabled image, which is how the
		// RFC-BPR-0016 inventory scan proves the flag is gone rather than
		// merely inert.
		const auto registeredDeviceCourse =
#if defined(BPR_BUILD_TESTING)
			launch.has("--device-authorization-registered-course");
#else
			false;
#endif
		// [[BPR-0536]]. Tests-enabled only, exactly like the registered course
		// it extends: it forces a registered capability against the recorded
		// fixture, and a released image must not be able to do that from a
		// command line. Its absence from a tests-disabled binary is what the
		// RFC-BPR-0016 inventory scan reads.
		const auto deviceRefreshCourse =
#if defined(BPR_BUILD_TESTING)
			launch.has("--device-authorization-refresh-course");
#else
			false;
#endif
		// [[BPR-0540]]. Tests-enabled only, exactly like the renewal course
		// whose composition it borrows: it forces a registered capability and
		// seeds a vault slot against the recorded fixture, and a released
		// image must not be able to do either from a command line. Its
		// absence from a tests-disabled binary is what the RFC-BPR-0016
		// inventory scan reads.
		const auto deviceOrphanCourse =
#if defined(BPR_BUILD_TESTING)
			launch.has("--device-authorization-orphan-course");
#else
			false;
#endif
		// Tests-enabled only. A shipped binary opens a browser when the
		// reviewer asks it to and at no other time: the stations run the
		// release courses unattended, and a command-line flag that could start
		// a browser in one of those runs is a failure nobody would be watching
		// for. The composed opener is proven in a shipped graph by linkage and
		// construction instead.
		const auto deviceBrowserProbe =
#if defined(BPR_BUILD_TESTING)
			launch.has("--device-authorization-browser-probe");
#else
			false;
#endif
		// [[BPR-0797]]. Tests-enabled only, like every other probe here, and
		// for a plainer reason than most: it exists to be run with the
		// automated test boundary taken away, which is the configuration a
		// person's own application runs in, and a released image has no
		// boundary to take away.
		const auto capabilityProbe =
#if defined(BPR_BUILD_TESTING)
			launch.has("--composition-capability-probe");
#else
			false;
#endif
		// [[BPR-0526]]. Starts the flow through the mounted panel rather than
		// through `select_device_authorization`, which is the only difference
		// between this course and the registered one beside it, and
		// tests-enabled only for the same reason ([[BPR-0537]]).
		const auto devicePanelCourse =
#if defined(BPR_BUILD_TESTING)
			launch.has("--device-authorization-panel-course");
#else
			false;
#endif
		// [[BPR-0535]]. Tests-enabled only, like the forced courses below.
		// It drives the picker onto an enterprise profile and presses the
		// mounted panel's begin, which is a reviewer's gesture; a shipped
		// binary offers it from the window and from no command line.
		const auto deviceGhesCourse =
#if defined(BPR_BUILD_TESTING)
			launch.has("--device-authorization-ghes-course");
#else
			false;
#endif
		// RFC-BPR-0017. Unconditional, exactly like the device probe beside
		// it: a shipped binary reports its selected signed-out mode and sends
		// nothing merely by activating it. A flag that
		// existed only in a tests-enabled build could not make it.
		const auto publicPreviewProbe
			= launch.has("--public-preview-probe");
		// The two forced courses are tests-enabled only. They override the
		// shipped selection, which is the one thing a released binary must
		// never be able to do from a command line.
		const auto publicPreviewEnabledCourse =
#if defined(BPR_BUILD_TESTING)
			launch.has("--public-preview-enabled-course");
#else
			false;
#endif
		const auto publicPreviewHistoricalCourse =
#if defined(BPR_BUILD_TESTING)
			launch.has("--public-preview-historical-course");
#else
			false;
#endif
		const auto publicPreviewDragCourse =
#if defined(BPR_BUILD_TESTING)
			launch.has("--public-preview-handle-drag-course");
#else
			false;
#endif
		const auto publicPreviewGhesCourse =
#if defined(BPR_BUILD_TESTING)
			launch.has("--public-preview-ghes-course");
#else
			false;
#endif
		// [[BPR-0316]]. The forced selection with no fixture underneath it.
		// Tests-enabled only, for the reason the two courses above are: a
		// released binary must never be able to override its own selection
		// from a command line. `--public-preview-selection-enabled-probe`
		// activates the mode and stops, which is what a shipped build whose
		// selection is enabled does; the live candidate additionally opens the
		// named pull request through the production anonymous authority, and
		// its dry-run twin reports the same wiring having issued nothing.
		auto publicPreviewSelectionForced = false;
		auto publicPreviewLiveCandidate   = false;
		auto publicPreviewLiveDryRun      = false;
#if defined(BPR_BUILD_TESTING)
		publicPreviewLiveDryRun = launch.has("--public-preview-live-candidate-dry-run");
		// [[BPR-1437]]. One value, OWNER/REPOSITORY/NUMBER: the launch reader
		// takes one word per option.
		if (const auto candidate = launch.value("--public-preview-live-candidate");
			candidate.has_value()) {
			const auto parts  = QString::fromUtf8(candidate->data(), static_cast<qsizetype>(candidate->size())).split(u'/');
			auto       number = 0;
			const auto digits = parts.size() == 3 ? parts[2].toStdString() : std::string{ };
			const auto parsed = std::from_chars(digits.data(), digits.data() + digits.size(), number);
			if (parts.size() != 3 || parsed.ec != std::errc{ } || parsed.ptr != digits.data() + digits.size() || number <= 0
				|| parts[0].isEmpty() || parts[1].isEmpty()) {
				QTextStream{ stdout }
					<< "PUBLIC_PREVIEW_LIVE_CANDIDATE_CONFIGURATION_FAILED\n";
				return EXIT_FAILURE;
			}
			publicPreviewLiveCandidate = true;
			// The same three fields the fixture courses drive the session
			// panel from, so the live candidate opens through the shipped
			// control rather than through a path of its own.
			fixtureExpectations.Owner      = parts[0].toStdString();
			fixtureExpectations.Repository = parts[1].toStdString();
			fixtureExpectations.Number     = number;
		}
		if (publicPreviewLiveDryRun && !publicPreviewLiveCandidate) {
			QTextStream{ stdout }
				<< "PUBLIC_PREVIEW_LIVE_CANDIDATE_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		publicPreviewSelectionForced = publicPreviewLiveCandidate
			|| launch.has("--public-preview-selection-enabled-probe");
		// Refused here, before a graph exists and so before anything could be
		// sent. A profile that is not GitHub.com has no anonymous read
		// authority at all; a fixture would replace the production factories
		// this is composed to exercise; a course flag would override the
		// selection a second time; and the run bound is mandatory, because
		// this is the one self-test whose requests leave the machine.
		if (publicPreviewSelectionForced
			&& (!selfTest || selectedFixture.has_value()
				|| enterpriseHostname.has_value() || publicPreviewEnabledCourse
				|| publicPreviewGhesCourse || deviceProbe
				|| registeredDeviceCourse
				|| !launch.has("--automated-run-budget-ms"))) {
			QTextStream{ stdout }
				<< "PUBLIC_PREVIEW_LIVE_CANDIDATE_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
#endif
		const auto renderPath                 = launch.value("--render-evidence");
		const auto renderCollapsesFilesDrawer = launch.has("--render-evidence-collapse-files");

#if defined(BPR_BUILD_TESTING)
		// An explicit root without a fixture. Restart contracts pass it with
		// `--self-test` so a second process reuses the first one's stores, and
		// `runtime_process_surface` passes it to an interactive-shaped launch so
		// the idle application it inspects never reaches the default profile
		// ([[BPR-0820]]). It is accepted without `--self-test` because the flag
		// exists only in a tests-enabled build and is explicit rather than
		// silent: a launch is redirected only when its command line names the
		// root. A fixture still refuses it, because a fixture owns its root.
		if (testApplicationDataRoot.has_value() && selectedFixture.has_value()) {
			QTextStream{ stdout }
				<< "TEST_APPLICATION_DATA_ROOT_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
#endif

		// The harness that starts this process knows its own timeout; this is
		// how it tells the run to stop first. Refused rather than clamped when
		// it does not parse: a budget silently replaced by the default is one
		// the harness believes it set, and the first thing anyone would learn
		// is a timeout with nothing reported — the failure this exists to end.
		auto automatedRunBudget = default_automated_run_budget;
		if (const auto budget
			= launch.value("--automated-run-budget-ms");
			budget.has_value()) {
			auto              milliseconds = 0LL;
			const auto* const first        = budget->data();
			const auto* const last         = first + budget->size();
			const auto        parsed       = std::from_chars(first, last, milliseconds);
			if (parsed.ec != std::errc{ } || parsed.ptr != last
				|| milliseconds <= 0) {
				QTextStream{ stdout }
					<< "AUTOMATED_RUN_BUDGET_CONFIGURATION_FAILED\n";
				return EXIT_FAILURE;
			}
			automatedRunBudget = std::chrono::milliseconds{ milliseconds };
		}
#if defined(BPR_BUILD_TESTING)
		const auto automatedStallProbe              = launch.has("--automated-stall-probe");
		const auto nativeAppearanceProbe            = launch.has("--native-appearance-probe");
		const auto nativeAppearanceCutSelectionWire = launch.has("--native-appearance-cut-selection-wire");
		const auto attendedLaunch                   = launch.has("--attended-launch");
		const auto reviewSamples                    = launch.has("--attended-review-samples");
		if (reviewSamples && (!attendedLaunch || fixtureName != "check-failure-v1" || !launch.has("--attended-open-pull-request"))) {
			QTextStream{ stdout } << "ATTENDED_SAMPLE_FAILED:fixture\n";
			return EXIT_FAILURE;
		}
		if (reviewSamples && qEnvironmentVariableIsSet("BPR_ATTENDED_HOME_WIDTH")) {
			bpr::tests::apply_test_font_stretch();
		}
		// [[BPR-1338]]. A person is watching an attended look, so the window's
		// own opens reach their default browser. Never inside the automated
		// test boundary: a CTest row that passes `--attended-launch` keeps the
		// recorder.
		fixtureOptions.AttendedWindowBrowser = attendedLaunch && !bpr::app::inside_automated_test_boundary();
		// [[BPR-2177]] (owner, 2026-11-14: "why am I wasting a ton of money
		// just seeing how buttons and UI flow works"). A person's session on a
		// tests-on build (any `--attended…` launch) runs the fixture agent and
		// never the person's own agents, which only a `freeze --live`
		// (tests-off) build may run.
		fixtureOptions.AttendedAgentSearch                = false;
		fixtureOptions.FixtureAgentSession                = std::ranges::any_of(QCoreApplication::arguments(), [](const QString& aArgument) { return aArgument.startsWith(QStringLiteral("--attended")); });
		const auto nativeNotificationProbe                = launch.has("--native-notification-probe");
		const auto nativeNotificationAttended             = launch.has("--native-notification-attended");
		const auto nativeNotificationRequestCut           = launch.has("--native-notification-cut-request-wire");
		const auto nativeNotificationActivationCut        = launch.has("--native-notification-cut-activation-wire");
		const auto nativeNotificationSignalObservationCut = launch.has("--native-notification-cut-signal-observation");
		const auto nativeNotificationCourse
			= nativeNotificationProbe || nativeNotificationAttended;
		fixtureOptions.CaptureSystemNotificationDisplay
			= nativeNotificationProbe && !nativeNotificationRequestCut;
		fixtureOptions.DisableNotificationRequestWire
			= nativeNotificationRequestCut;
		fixtureOptions.DisableNotificationSelectionWire
			= nativeNotificationActivationCut;
		const auto diffWorkbenchProbe                   = launch.has("--diff-workbench-probe");
		const auto diffWorkbenchShutdownProbe           = launch.has("--diff-workbench-shutdown-probe");
		const auto workbenchCompositionProbe            = launch.has("--workbench-composition-probe");
		const auto workbenchCompositionCutSelectionWire = launch.has("--workbench-composition-cut-selection-wire");
		const auto uiforetwSelectedDiffDirectory        = launch.value("--uiforetw-selected-diff-evidence");
		const auto uiforetwSelectedDiffProbe
			= uiforetwSelectedDiffDirectory.has_value();
		const auto uiforetwSelectedDiffCutSelectionWire = launch.has("--uiforetw-selected-diff-cut-selection-wire");
		fixtureOptions.DisableWorkbenchSelectionWire
			= workbenchCompositionCutSelectionWire
			|| uiforetwSelectedDiffCutSelectionWire
			|| nativeAppearanceCutSelectionWire;
		const auto reviewLedgerCompositionProbeName = launch.value("--review-ledger-composition-probe");
		auto       reviewLedgerCompositionProbe     = std::optional<
			bpr::app::detail::review_ledger_composition_probe>{ };
		if (reviewLedgerCompositionProbeName == "seed") {
			reviewLedgerCompositionProbe
				= bpr::app::detail::review_ledger_composition_probe::seed;
		} else if (reviewLedgerCompositionProbeName == "reopen") {
			reviewLedgerCompositionProbe
				= bpr::app::detail::review_ledger_composition_probe::reopen;
		} else if (reviewLedgerCompositionProbeName == "unavailable") {
			reviewLedgerCompositionProbe
				= bpr::app::detail::review_ledger_composition_probe::unavailable;
		} else if (reviewLedgerCompositionProbeName.has_value()) {
			QTextStream{ stdout }
				<< "REVIEW_LEDGER_COMPOSITION_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		const auto privateReviewCourse         = launch.value("--private-review-course");
		const auto privateReviewRepresentation = launch.value("--private-review-representation").value_or("native");
		if (privateReviewCourse) {
			const auto agent = launch.value("--private-review-agent");
			if (!selectedFixture || !agent || (*privateReviewCourse != "seed" && *privateReviewCourse != "compose" && *privateReviewCourse != "publish") || (privateReviewRepresentation != "native" && privateReviewRepresentation != "file")) {
				return EXIT_FAILURE;
			}
			fixtureOptions.CodexAgentExecutable = std::filesystem::path{ std::string{ *agent } };
			fixtureOptions.RepeatReadSessions   = true;
		}
		const auto reviewRoundTripCompositionProbe = launch.has("--review-round-trip-composition-probe");
		const auto threadedReplyProbe              = launch.has("--threaded-reply-probe");
		const auto defectCompositionProbeName      = launch.value("--defect-composition-probe");
		auto       defectCompositionProbe
			= std::optional<bpr::app::detail::defect_composition_probe>{ };
		if (defectCompositionProbeName == "seed") {
			defectCompositionProbe = bpr::app::detail::defect_composition_probe::seed;
		} else if (defectCompositionProbeName == "reopen") {
			defectCompositionProbe = bpr::app::detail::defect_composition_probe::reopen;
		} else if (defectCompositionProbeName.has_value()) {
			QTextStream{ stdout } << "DEFECT_COMPOSITION_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		fixtureOptions.LoseFirstReviewMutationResult
			= reviewRoundTripCompositionProbe || (privateReviewCourse && launch.has("--private-review-lose-first-result"));
		const auto appearanceGestureProbe           = launch.has("--appearance-gesture-probe");
		const auto overviewSinceReview              = launch.has("--overview-since-review");
		const auto reviewBehaviour                  = launch.has("--review-behaviour");
		const auto savedServerCourse                = launch.has("--saved-server");
		const auto appearanceThemeCustomizationPath = launch.value("--appearance-theme-customization-probe");
		const auto diffEvidenceAppearanceName       = launch.value("--diff-evidence-appearance");
		// Named rather than boolean, so adding a scheme later is a new name and
		// not a new flag. An unrecognised name is refused rather than ignored:
		// a capture silently taken under the wrong appearance is exactly the
		// confusion BPR-0201 cost a session to unpick.
		const auto diffEvidenceAppearance
			= [&diffEvidenceAppearanceName]()
			-> std::optional<std::optional<bpr::core::appearance_mode>> {
			if (!diffEvidenceAppearanceName.has_value()) {
				return std::optional<bpr::core::appearance_mode>{ };
			}
			if (*diffEvidenceAppearanceName == "light") {
				return bpr::core::appearance_mode::light;
			}
			if (*diffEvidenceAppearanceName == "dark") {
				return bpr::core::appearance_mode::dark;
			}
			if (*diffEvidenceAppearanceName == "system") {
				return bpr::core::appearance_mode::system;
			}
			if (*diffEvidenceAppearanceName == "high-contrast-light") {
				return bpr::core::appearance_mode::high_contrast_light;
			}
			if (*diffEvidenceAppearanceName == "high-contrast-dark") {
				return bpr::core::appearance_mode::high_contrast_dark;
			}
			if (*diffEvidenceAppearanceName == "high-contrast-system") {
				return bpr::core::appearance_mode::high_contrast_system;
			}
			return std::nullopt;
		}();
		if (!diffEvidenceAppearance.has_value()) {
			QTextStream{ stdout }
				<< "DIFF_EVIDENCE_APPEARANCE_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}

		const auto diffEvidenceDirectory = launch.value("--diff-interaction-evidence");
		const auto changedRenderPath     = launch.value("--changed-render-evidence");
		auto       nativeAppearancePaths = std::optional<native_appearance_evidence_paths>{ };
		if (nativeAppearanceProbe) {
			nativeAppearancePaths = resolve_native_appearance_evidence_paths(
				renderPath,
				changedRenderPath);
		}
		if (
			nativeAppearanceProbe
			&& (!selectedFixture.has_value()
				|| *selectedFixture
					!= bpr::app::detail::
						github_public_path_fixture::github_com
				|| !nativeAppearancePaths.has_value())) {
			QTextStream{ stdout }
				<< "NATIVE_APPEARANCE_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		if (!nativeAppearanceProbe && changedRenderPath.has_value()) {
			QTextStream{ stdout }
				<< "NATIVE_APPEARANCE_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		if (nativeAppearanceCutSelectionWire && !nativeAppearanceProbe) {
			QTextStream{ stdout }
				<< "NATIVE_APPEARANCE_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		if (nativeAppearanceProbe
			&& fixtureOptions.EpochPhase
				!= bpr::app::detail::github_epoch_fixture_phase::single) {
			QTextStream{ stdout }
				<< "EPOCH_FIXTURE_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		// An attended launch and an automated run are contradictory
		// instructions about who is driving, so the pair is refused here rather
		// than letting one quietly win. It also requires a fixture: without one
		// the composition takes the real credentialed path, which is not a
		// thing to hold open for inspection.
		if (attendedLaunch
			&& (selfTest || renderPath.has_value() || fixtureName.empty()
				|| diffWorkbenchProbe || diffWorkbenchShutdownProbe
				|| workbenchCompositionProbe
				|| uiforetwSelectedDiffProbe
				|| appearanceGestureProbe
				|| appearanceThemeCustomizationPath.has_value()
				|| reviewRoundTripCompositionProbe
				|| defectCompositionProbe.has_value()
				|| automatedStallProbe
				|| epochMaintenanceProbe || nativeAppearanceProbe
				|| diffEvidenceDirectory.has_value())) {
			QTextStream{ stdout } << "ATTENDED_LAUNCH_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		// [[BPR-1083]]. An attended look that should start on a file, signed in
		// with the fixture's account: without it the window opens on Home,
		// where the Home bar's public-preview reading is read-only.
		const auto attendedOpenFile = launch.value("--attended-open-file");
		// [[BPR-1287]]. The same, stopping at the pull request's own opening
		// page, so a person can go to Review with no file chosen.
		const auto attendedOpenPullRequest = launch.has("--attended-open-pull-request");
		const auto attendedUpdateConflict  = launch.has("--attended-update-conflict");
		// [[BPR-2460]]. The viewer's own pull request with no worktree on
		// this computer: the look is ready once Author's Workflow tab shows
		// its worktree row with its offer.
		const auto attendedAuthorWorktree = launch.has("--attended-author-worktree");
		if (const auto clone = launch.value("--author-worktree-clone"); clone.has_value()) {
			AttendedAuthorWorktreeClone = std::string{ *clone };
		}
		if (const auto folder = launch.value("--author-clone-folder"); folder.has_value()) {
			AttendedAuthorCloneFolder = std::string{ *folder };
		}
		if (const auto folder = launch.value("--address-feedback-worktree"); folder.has_value()) {
			AttendedAddressFeedbackWorktree = std::string{ *folder };
		}
		const auto attendedUpdateRenderRoot      = attendedUpdateConflict ? qEnvironmentVariable("BPR_ATTENDED_UPDATE_RENDER_ROOT") : QString{ };
		fixtureOptions.InlineDrawerMergeConflict = attendedUpdateConflict;
		if (!attendedUpdateRenderRoot.isEmpty()) {
			fixtureOptions.HiddenAttendedWindow  = true;
			fixtureOptions.AttendedWindowBrowser = false;
			const auto platform                  = QGuiApplication::platformName();
			if (!QDir::isAbsolutePath(attendedUpdateRenderRoot) || !QDir{ attendedUpdateRenderRoot }.exists()
				|| (platform != QStringLiteral("offscreen") && (platform != QStringLiteral("cocoa") || qEnvironmentVariable("QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM") != QStringLiteral("1")))) {
				QTextStream{ stdout } << "ATTENDED_UPDATE_RENDER_FAILED\n";
				return EXIT_FAILURE;
			}
			const auto scheme = qEnvironmentVariable("BPR_NATIVE_LOOK_SCHEME");
			if (scheme == QStringLiteral("light")) {
				QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Light);
			} else if (scheme == QStringLiteral("dark")) {
				QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Dark);
			}
		}
		// [[BPR-1338]]. Once the pull request is open, press its title row's
		// Open on GitHub once, so one native check needs no hand on the desktop.
		const auto attendedOpenOnGithub = launch.has("--attended-open-on-github");
		// [[BPR-1289]]. Or opening Settings over Home, for a look at Settings.
		const auto attendedOpenSettings = launch.has("--attended-open-settings");
		// [[BPR-1084]] and [[BPR-1085]]. Or, on conventional-comments-v1 after
		// the file, a seeded suggestion draft and, for `review`, the preflight.
		const auto attendedPreflightLook = launch.value("--attended-preflight-look");
		// [[BPR-1541]]. The held review that says why it is unknown.
		const auto attendedUnknownReviewLook = launch.has("--attended-unknown-review-look");
		const auto attendedFinishReviewLook  = launch.has("--attended-finish-review-look") || launch.has("--attended-drafts-look");
		// [[BPR-1592]]. Private notes written at their lines.
		// RFC-BPR-0108. A local draft of the named worktree, opened from Home.
		const auto attendedLocalDraft = launch.value("--attended-local-draft");
		// [[BPR-1593]]. A private tour written on renderer.cpp.
		// [[BPR-2458]]. That tour and, beside it, a report by the Fixture
		// agent: the drawer's tabs for each document tab.
		const auto attendedDrawerContextLook = launch.has("--attended-drawer-context-look");
		const auto attendedTourLook          = launch.has("--attended-tour-look") || attendedDrawerContextLook;
		// [[BPR-2676]]. A tour the viewer published, then a push: the fixture
		// takes the publication and serves both heads to one run.
		const auto attendedTourMovedLook = launch.has("--attended-tour-moved-look");
		if (attendedTourMovedLook) {
			fixtureOptions.ReviewSubmissionServer                  = std::make_shared<bpr::app::detail::review_submission_fixture_state>();
			fixtureOptions.ReviewSubmissionServer->StagedQualified = true;
			fixtureOptions.ViewerAuthors                           = true;
			fixtureOptions.RepeatReadSessions                      = false;
			fixtureOptions.EpochPhase                              = bpr::app::detail::github_epoch_fixture_phase::seed;
		}
		// [[BPR-2680]]. The same pull request with no push to come: the tour
		// the viewer writes meets a review they left pending when it publishes.
		const auto attendedTourLeftoverLook = launch.has("--attended-tour-leftover-look");
		if (attendedTourLeftoverLook) {
			fixtureOptions.ReviewSubmissionServer                  = std::make_shared<bpr::app::detail::review_submission_fixture_state>();
			fixtureOptions.ReviewSubmissionServer->StagedQualified = true;
			fixtureOptions.ViewerAuthors                           = true;
			fixtureOptions.RepeatReadSessions                      = true;
		}
		// [[BPR-2458]]. The follower of a tour the author published, for a
		// viewer who did not open the pull request.
		const auto attendedTourFollowerLook = launch.has("--attended-tour-follower-look");
		if (attendedTourFollowerLook) {
			fixtureOptions.AuthorsPublishedTour = true;
		}
		// [[BPR-1878]]. The new tour's first step, with the Claude stream-JSON
		// fixture agent named here offered for drafting.
		const auto attendedTourAuthoringAgent = launch.value("--attended-tour-authoring");
		const auto attendedTourAuthoring      = attendedTourAuthoringAgent.has_value() && !attendedTourAuthoringAgent->empty();
		if (attendedTourAuthoring) {
			fixtureOptions.ClaudeAgentExecutable = std::filesystem::path{ std::string{ *attendedTourAuthoringAgent } };
			// [[BPR-1881]]. The look's offscreen evidence finishes the setup
			// with the `claude` on a search path of its own, never the
			// person's own agents; the person's session finds theirs.
			if (const auto search = qEnvironmentVariable("BPR_ATTENDED_TOUR_AGENT_PATH"); !search.isEmpty()) {
				fixtureOptions.AttendedAgentSearch = false;
				fixtureOptions.ClaudeSearch        = bpr::app::detail::claude_search_environment{ .PathVariable = search.toStdString() };
			}
			// [[BPR-1892]]. The failing agent is a `claude` in a folder of its
			// own, and the setup finds only it, so the person's own agents
			// are never run.
			if (launch.has("--attended-tour-agent-failure") || launch.has("--attended-tour-drafting") || launch.has("--attended-agent-picker")) {
				fixtureOptions.AttendedAgentSearch = false;
				fixtureOptions.ClaudeSearch        = bpr::app::detail::claude_search_environment{ .PathVariable = std::filesystem::path{ std::string{ *attendedTourAuthoringAgent } }.parent_path().string() };
			}
		}
		const auto attendedConversationLook = launch.has("--attended-conversation-look");
		if (attendedConversationLook) {
			fixtureOptions.ReviewSubmissionServer                        = std::make_shared<bpr::app::detail::review_submission_fixture_state>();
			fixtureOptions.RepeatReadSessions                            = true;
			fixtureOptions.ReviewSubmissionServer->AttendedCommentReview = "pr-chip-review-one";
			fixtureOptions.ReviewSubmissionServer->ReviewHistory         = R"json([{"id":4001,"node_id":"pr-chip-review-one","state":"CHANGES_REQUESTED","submitted_at":"2026-10-16T01:00:00Z","body":"The clamp reads well. Two things before this lands: the retry budget needs a test that exhausts it, and begin_frame now returns early without recording timing.","commit_id":"2222222222222222222222222222222222222222","user":{"node_id":"U_reviewer_one","login":"reviewer-one","type":"User"}},{"id":4002,"node_id":"pr-chip-review-two","state":"APPROVED","submitted_at":"2026-10-18T02:00:00Z","body":"Looks good once the skipped-frame counter is in.","commit_id":"2222222222222222222222222222222222222222","user":{"node_id":"U_author_two","login":"author-two","type":"User"}}])json";
			fixtureOptions.ReviewSubmissionServer->ConversationComments  = R"json([{"id":5001,"node_id":"pr-chip-author","created_at":"2026-10-17T01:00:00Z","body":"Added a test that runs the budget out. On the early return: I would rather not record a frame that never submitted. OK to leave Stats_ untouched there?","user":{"node_id":"U_jiayin","login":"jiayin","type":"User"}},{"id":5002,"node_id":"pr-chip-perf","created_at":"2026-10-17T02:00:00Z","body":"Perf run on the 5K panel: frame time unchanged within noise. Fine by me.","user":{"node_id":"U_tbutler","login":"tbutler","type":"User"}},{"id":5003,"node_id":"pr-chip-reply","created_at":"2026-10-18T01:00:00Z","body":"Agreed on not recording it. Please count the skipped frames instead, so the soak run shows how often the budget runs out.","user":{"node_id":"U_reviewer_one","login":"reviewer-one","type":"User"}}])json";
		}
		// [[BPR-2171]]. conversations-v1 as a busy pull request: reviews with
		// Markdown summaries bundling its threads, bot reports in a row.
		if (launch.has("--attended-busy-discuss-look")) {
			fixtureOptions.ReviewSubmissionServer = std::make_shared<bpr::app::detail::review_submission_fixture_state>();
			fixtureOptions.RepeatReadSessions     = true;
			bpr::app::detail::serve_busy_discuss(*fixtureOptions.ReviewSubmissionServer);
		}
		fixtureOptions.RepeatReadSessions = fixtureOptions.RepeatReadSessions || attendedUnknownReviewLook || attendedFinishReviewLook;
		// [[BPR-1293]]. On conversations-v1 after the file, its read state;
		// [[BPR-1676]] on promo-v1 too, [[BPR-2471]] threads-im-in-v1 and
		// [[BPR-2504]] bot-threads-v1.
		const auto attendedReadState = launch.has("--attended-read-state");
		// [[BPR-1086]]. On conventional-comments-v1 after the file, renderer.cpp's
		// line 12 thread as a published tour stop whose narrative is labelled.
		const auto attendedTourStop = launch.has("--attended-tour-stop");
		// [[BPR-1091]]. After the file, a workshop proposal from the fixture
		// agent named here, with its candidate line.
		const auto attendedWorkshopAgent = launch.value("--attended-workshop-agent");
		// [[BPR-1594]]. After the file, the Agent tab and one review by the
		// fixture agent named here.
		const auto attendedAgentLook = launch.value("--attended-agent-look");
		// [[BPR-2005]]. After the file, the Agent tab and one turn of the
		// scripted Claude named here, with its helpers.
		const auto attendedAgentHelpers = launch.value("--attended-agent-helpers");
		// [[BPR-1879]]. The Agent tab's Repository step, for a look at it.
		const auto attendedRepositoryLook = launch.has("--attended-repository-look");
		// [[BPR-1916]], [[BPR-1917]]. A fixture home of skills that stands in
		// for the person's own, and after the file, Settings' built-in prompts
		// with one changed to name a skill.
		if (const auto skills = launch.value("--attended-skill-home"); skills.has_value() && !skills->empty()) {
			fixtureOptions.PersonalSkillHome = std::filesystem::path{ std::string{ *skills } };
		}
		const auto attendedPromptEditor = launch.has("--attended-prompt-editor");
		// [[BPR-2179]] look prompts-v002: prompts with nested conditions.
		fixtureOptions.PromptExamplesLook = launch.has("--attended-prompt-examples");
		// [[BPR-2227]]: prompts whose answers carry each Feature block, and a
		// second Rewrite text prompt.
		fixtureOptions.FeatureBlocksLook = launch.has("--attended-feature-blocks");
		// RFC-BPR-0126 AC04 ([[BPR-2151]]): a second window reads the same
		// pull request again, for the look at its one queue.
		fixtureOptions.RepeatReadSessions = fixtureOptions.RepeatReadSessions || launch.has("--attended-queue-windows");
		const auto attendedShareLook      = launch.has("--attended-share-look");
		if (attendedRepositoryLook) {
			// Every fixture review is read whole; the look shows the step as a
			// review read through `gh` shows it, where the choice is.
			fixtureOptions.SparseAgentSetupLook = true;
		}
		if (attendedAgentLook.has_value()) {
			fixtureOptions.CodexAgentExecutable = std::filesystem::path{ std::string{ *attendedAgentLook } };
			// [[BPR-2061]]. A fixture built as `codex` is the only agent the
			// setup finds, never the person's own, and the look finishes the
			// setup on it.
			if (const auto agent = std::filesystem::path{ std::string{ *attendedAgentLook } }; agent.stem() == "codex") {
				fixtureOptions.AttendedAgentSearch = false;
				fixtureOptions.CodexSearch         = bpr::app::detail::claude_search_environment{ .PathVariable = agent.parent_path().string() };
			}
		}
		if (attendedAgentHelpers.has_value()) {
			fixtureOptions.ClaudeAgentExecutable = std::filesystem::path{ std::string{ *attendedAgentHelpers } };
		}
		if (attendedWorkshopAgent.has_value()) {
			fixtureOptions.CodexAgentExecutable = std::filesystem::path{ std::string{ *attendedWorkshopAgent } };
			fixtureOptions.LabelHelper          = true;
		}
		// [[BPR-1357]]. A slow network for a pull request's first answers, and
		// a pull request whose reads fail after it; with `--attended-home-look`
		// it is armed only once Home is ready for the person.
		const auto attendedHomeLook = launch.has("--attended-home-look");
		// RFC-BPR-0032 amendment r1. Home's account setup, signed out.
		const auto attendedAccountSetupLook = launch.has("--attended-account-setup-look");
		// [[BPR-1865]]. With the home look, sixteen more rows with titles and
		// authors of their own, for judging Home's filter.
		const auto attendedHomeRows = launch.has("--attended-home-rows");
		// [[RFC-BPR-0098]]. With the home look, ten pull requests of mine,
		// one for each next move a fixture can show.
		const auto attendedHomeMoves = launch.has("--attended-home-moves");
		// RFC-BPR-0138 ([[BPR-2553]]). With the moves, three of mine babysat and
		// one that merged, each with a log already holding quiet notes and raises.
		const auto attendedHomeBabysitting = launch.has("--attended-home-babysitting");
		// [[BPR-2217]]. With the home look, the fixture's own pull request
		// (#17, the one that opens) is one I approved before commits were
		// pushed, so its review offers Seen beside Approve, and #4004 one
		// whose approval GitHub dismissed.
		const auto attendedHomeApprovals = launch.has("--attended-home-approvals");
		// RFC-BPR-0140 ([[BPR-2559]]). The babysat update look.
		const auto attendedBabysatUpdate = launch.has("--attended-babysat-update");
		const auto parseCount            = [](const std::optional<std::string_view> aText) -> std::optional<std::uint32_t> {
			if (!aText.has_value()) {
				return std::nullopt;
			}
			auto       value  = std::uint32_t{ 0U };
			const auto parsed = std::from_chars(aText->data(), aText->data() + aText->size(), value);
			return parsed.ec == std::errc{ } && parsed.ptr == aText->data() + aText->size() ? std::optional{ value } : std::nullopt;
		};
		const auto readDelayText    = launch.value("--fixture-read-delay-ms");
		const auto readFailText     = launch.value("--fixture-read-fail-number");
		const auto readDelay        = parseCount(readDelayText);
		const auto readFailNumber   = parseCount(readFailText);
		auto       readDelayFixture = std::shared_ptr<bpr::app::detail::github_read_delay_fixture>{ };
		if ((readDelayText.has_value() && !readDelay.has_value()) || (readFailText.has_value() && !readFailNumber.has_value())
			|| (attendedHomeRows && !attendedHomeLook) || (attendedHomeMoves && !attendedHomeLook) || (attendedHomeApprovals && !attendedHomeLook)
			|| (attendedHomeBabysitting && !attendedHomeMoves)
			|| (attendedBabysatUpdate && (!attendedLaunch || attendedHomeLook || attendedOpenPullRequest || !attendedOpenFile.has_value() || (fixtureName != "babysat-update-v1" && fixtureName != "babysat-quiet-update-v1")))
			|| (attendedHomeLook && (!attendedLaunch || attendedOpenPullRequest || attendedOpenSettings || attendedPreflightLook.has_value() || attendedTourStop || attendedWorkshopAgent.has_value() || attendedReadState))) {
			QTextStream{ stdout } << "ATTENDED_LAUNCH_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		// [[BPR-1575]], [[BPR-1576]]. A slow refresh, a slow rest of each read
		// and a slow discovery, and what successive refreshes meet
		// ("new-reply,serve,offline,rate-limited", round again).
		const auto refreshDelayText   = launch.value("--fixture-refresh-delay-ms");
		const auto pageDelayText      = launch.value("--fixture-page-delay-ms");
		const auto discoveryDelayText = launch.value("--fixture-discovery-delay-ms");
		// [[BPR-1871]]. A slow clone: each Git fetch is held this long.
		const auto cloneDelayText     = launch.value("--fixture-clone-delay-ms");
		const auto refreshScriptText  = launch.value("--fixture-refresh-script");
		const auto refreshDelay       = parseCount(refreshDelayText);
		const auto pageDelay          = parseCount(pageDelayText);
		const auto discoveryDelay     = parseCount(discoveryDelayText);
		const auto cloneDelay         = parseCount(cloneDelayText);
		auto       refreshScript      = std::vector<bpr::app::detail::github_read_delay_fixture::refresh_outcome>{ };
		auto       refreshScriptValid = true;
		if (refreshScriptText.has_value()) {
			using outcome = bpr::app::detail::github_read_delay_fixture::refresh_outcome;
			for (const auto& word : QString::fromUtf8(refreshScriptText->data(), static_cast<qsizetype>(refreshScriptText->size())).split(QLatin1Char{ ',' })) {
				if (word == QStringLiteral("serve")) {
					refreshScript.push_back(outcome::serve);
				} else if (word == QStringLiteral("new-reply")) {
					refreshScript.push_back(outcome::new_reply);
				} else if (word == QStringLiteral("offline")) {
					refreshScript.push_back(outcome::offline);
				} else if (word == QStringLiteral("rate-limited")) {
					refreshScript.push_back(outcome::rate_limited);
				} else {
					refreshScriptValid = false;
				}
			}
		}
		if ((refreshDelayText.has_value() && !refreshDelay.has_value()) || (pageDelayText.has_value() && !pageDelay.has_value())
			|| (discoveryDelayText.has_value() && !discoveryDelay.has_value()) || (cloneDelayText.has_value() && !cloneDelay.has_value()) || !refreshScriptValid) {
			QTextStream{ stdout } << "ATTENDED_LAUNCH_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		if (readDelay.has_value() || readFailNumber.has_value() || refreshDelay.has_value() || pageDelay.has_value() || discoveryDelay.has_value()
			|| cloneDelay.has_value() || !refreshScript.empty()) {
			readDelayFixture                        = std::make_shared<bpr::app::detail::github_read_delay_fixture>();
			readDelayFixture->Milliseconds          = attendedHomeLook ? 0U : readDelay.value_or(0U);
			readDelayFixture->FailNumber            = readFailNumber.value_or(0U);
			readDelayFixture->RefreshMilliseconds   = refreshDelay.value_or(0U);
			readDelayFixture->PageMilliseconds      = pageDelay.value_or(0U);
			readDelayFixture->DiscoveryMilliseconds = discoveryDelay.value_or(0U);
			readDelayFixture->GitFetchMilliseconds  = cloneDelay.value_or(0U);
			readDelayFixture->RefreshScript         = std::move(refreshScript);
			fixtureOptions.ReadDelay                = readDelayFixture;
			// A look that refreshes replays the recorded read for each refresh.
			fixtureOptions.RepeatReadSessions = fixtureOptions.RepeatReadSessions || refreshDelay.has_value() || !readDelayFixture->RefreshScript.empty();
		}
		if (attendedHomeLook) {
			// Home's rows: the fixture's own pull request asks for my review,
			// and one of mine waits on a reviewer; the second is the one whose
			// reads fail when `--fixture-read-fail-number` names it.
			fixtureOptions.RepeatReadSessions                       = true;
			fixtureOptions.ReviewSubmissionServer                   = std::make_shared<bpr::app::detail::review_submission_fixture_state>();
			fixtureOptions.ReviewSubmissionServer->DraftPullRequest = true;
			fixtureOptions.PersonalDiscovery                        = bpr::app::detail::github_personal_discovery_fixture{
				.OpenPullRequests = {
					{ .Number = 4002U, .Author = "contributor-a", .RequestedUsers = { "octo-reviewer" }, .Draft = std::make_shared<std::atomic<bool>>(false) },
					{ .Number = readFailNumber.value_or(4001U), .Author = "octo-reviewer", .RequestedUsers = { "alice" }, .Draft = std::make_shared<std::atomic<bool>>(true) },
					{ .Number = 4003U, .Author = "octo-reviewer", .Draft = std::make_shared<std::atomic<bool>>(true) },
				},
			};
			if (attendedHomeRows) {
				for (auto& row : bpr::app::detail::home_filter_fixture_pull_requests("octo-reviewer")) {
					fixtureOptions.PersonalDiscovery->OpenPullRequests.push_back(std::move(row));
				}
			}
			if (attendedHomeMoves) {
				for (auto& row : bpr::app::detail::home_next_move_fixture_pull_requests("octo-reviewer")) {
					fixtureOptions.PersonalDiscovery->OpenPullRequests.push_back(std::move(row));
				}
				// Owner, 2026-12-08: a bot's pull request assigned to me, in
				// My pull requests beside my own.
				fixtureOptions.PersonalDiscovery->OpenPullRequests.push_back(
					{ .Number = 4040U, .Author = "dependabot[bot]", .Draft = std::make_shared<std::atomic<bool>>(false), .Assignees = { "octo-reviewer" } });
			}
			if (attendedHomeApprovals) {
				fixtureOptions.PersonalDiscovery->OpenPullRequests.push_back(
					{ .Number = 17U, .Author = "contributor-a", .RequestedUsers = { "octo-reviewer" }, .ViewerVerdictBefore = "APPROVED" });
				fixtureOptions.PersonalDiscovery->OpenPullRequests.push_back(
					{ .Number = 4004U, .Author = "contributor-c", .RequestedUsers = { "octo-reviewer" }, .ViewerVerdictBefore = "DISMISSED" });
			}
		}
		if (attendedBabysatUpdate) {
			// Home lists the pull request I reviewed, and the babysat read
			// serves it at the update's head.
			const auto quiet                  = fixtureName == "babysat-quiet-update-v1";
			fixtureOptions.RepeatReadSessions = true;
			fixtureOptions.PersonalDiscovery  = bpr::app::detail::github_personal_discovery_fixture{
				.OpenPullRequests = {
					// Assigned to me, with my approval standing on an earlier
					// commit: the row is Changed since my review, where Seen
					// is mine to say.
					{ .Number = quiet ? 32U : 31U, .Author = "octo-author", .ViewerVerdictBefore = "APPROVED", .Assignees = { "octo-reviewer" }, .BabysatHead = quiet ? "66a2b5375e783d017a399f43bb77cd6ddae00063" : "15e9fe2a8b9e2689e5d049eebc5fae46aca2df6f" },
				},
			};
		}
		if ((attendedOpenFile.has_value() && (!attendedLaunch || attendedOpenFile->empty()))
			|| (attendedOpenPullRequest && (!attendedLaunch || attendedOpenFile.has_value()))
			|| (launch.has("--attended-saved-prompts") && !attendedOpenPullRequest)
			|| (attendedOpenOnGithub && !attendedOpenPullRequest)
			|| (attendedAuthorWorktree && (!attendedOpenPullRequest || attendedOpenOnGithub || attendedUpdateConflict))
			|| (!AttendedAuthorWorktreeClone.empty() && !attendedAuthorWorktree)
			|| ((launch.has("--author-worktree-open") || launch.has("--author-worktree-progress")) && !attendedAuthorWorktree)
			|| (!AttendedAuthorCloneFolder.empty() && (!attendedAuthorWorktree || !AttendedAuthorWorktreeClone.empty()))
			|| (!AttendedAddressFeedbackWorktree.empty() && (!attendedAuthorWorktree || !AttendedAuthorWorktreeClone.empty() || !AttendedAuthorCloneFolder.empty()))
			|| (attendedUpdateConflict && (!attendedOpenPullRequest || attendedOpenOnGithub || fixtureName != "inline-drawer-v1"))
			|| (attendedOpenSettings && (!attendedLaunch || attendedOpenFile.has_value() || attendedOpenPullRequest))
			|| (attendedPreflightLook.has_value()
				&& (!attendedOpenFile.has_value() || fixtureName != "conventional-comments-v1"
					|| (*attendedPreflightLook != "native" && *attendedPreflightLook != "text-only" && *attendedPreflightLook != "review")))
			|| (attendedReadState && (!attendedOpenFile.has_value() || (fixtureName != "conversations-v1" && fixtureName != "promo-v1" && fixtureName != "threads-im-in-v1" && fixtureName != "bot-threads-v1")))
			|| (attendedUnknownReviewLook && (!attendedOpenFile.has_value() || fixtureName != "conventional-comments-v1" || attendedPreflightLook.has_value() || attendedTourStop))
			|| (attendedFinishReviewLook && (!attendedOpenFile.has_value() || fixtureName != "conventional-comments-v1" || attendedPreflightLook.has_value() || attendedTourStop || attendedUnknownReviewLook))
			|| (attendedConversationLook && (!attendedOpenFile.has_value() || fixtureName != "conventional-comments-v1" || attendedTourLook || attendedUnknownReviewLook || attendedFinishReviewLook || attendedPreflightLook.has_value()))
			|| (attendedTourLook && (!attendedOpenFile.has_value() || fixtureName != "conventional-comments-v1" || attendedPreflightLook.has_value() || attendedTourStop || attendedUnknownReviewLook || attendedFinishReviewLook))
			|| (attendedTourAuthoring && (!attendedOpenFile.has_value() || fixtureName != "conventional-comments-v1" || attendedTourLook || attendedPreflightLook.has_value() || attendedTourStop || attendedUnknownReviewLook || attendedFinishReviewLook))
			|| (attendedTourStop && (!attendedOpenFile.has_value() || fixtureName != "conventional-comments-v1" || attendedPreflightLook.has_value()))
			|| (attendedTourFollowerLook && (!attendedOpenFile.has_value() || fixtureName != "returning-review-v1" || attendedTourLook || attendedTourStop || attendedPreflightLook.has_value()))
			|| (attendedTourMovedLook && (!attendedOpenFile.has_value() || fixtureName != "tour-moved-v1" || attendedTourLook || attendedTourFollowerLook || attendedTourStop || attendedPreflightLook.has_value()))
			|| (attendedTourLeftoverLook && (!attendedOpenFile.has_value() || fixtureName != "tour-moved-v1" || attendedTourMovedLook || attendedTourLook || attendedTourFollowerLook || attendedTourStop || attendedPreflightLook.has_value()))
			|| (attendedWorkshopAgent.has_value() && (!attendedOpenFile.has_value() || attendedWorkshopAgent->empty() || attendedPreflightLook.has_value() || attendedTourStop))) {
			QTextStream{ stdout } << "ATTENDED_LAUNCH_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		const auto attendedPullRequest      = QStringLiteral("%1/%2#%3").arg(QString::fromStdString(fixtureExpectations.Owner), QString::fromStdString(fixtureExpectations.Repository), QString::number(fixtureExpectations.Number));
		const auto labelAuthoringEvidence   = launch.value("--label-authoring-evidence");
		const auto lineDraftCourse          = launch.has("--line-draft-course");
		const auto cancelFirstBaseNumbering = launch.has("--cancel-first-base-numbering");
		const auto staleBaseNumbering       = launch.has("--stale-base-numbering");
		if ((labelAuthoringProbe && (fixtureName != "conventional-comments-v1" || attendedLaunch || selfTest || renderPath.has_value()))
			|| (labelAuthoringEvidence.has_value() && !labelAuthoringProbe) || (lineDraftCourse && !labelAuthoringProbe)
			|| (cancelFirstBaseNumbering && !lineDraftCourse) || (staleBaseNumbering && !lineDraftCourse)) {
			QTextStream{ stdout } << "LABEL_AUTHORING_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		if ((publishedFileSwitchProbe && (fixtureName != "conventional-comments-v1" || attendedLaunch || selfTest || renderPath.has_value() || labelAuthoringProbe))
			|| (publishedFileSwitchTiming.has_value() && (!publishedFileSwitchProbe || (*publishedFileSwitchTiming != "settled" && *publishedFileSwitchTiming != "late" && *publishedFileSwitchTiming != "draft")))) {
			QTextStream{ stdout } << "PUBLISHED_FILE_SWITCH_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		// [[BPR-1331]]. `before` runs on the first head (`single`), `after`
		// on the pushed one (`reuse`), both over one epoch data root.
		if (reviewProgressPushProbe.has_value()
			&& (fixtureName != "conventional-comments-v1" || attendedLaunch || selfTest || renderPath.has_value() || labelAuthoringProbe || publishedFileSwitchProbe
				|| !epochFixtureRoot.has_value()
				|| !((*reviewProgressPushProbe == "before" && fixtureOptions.EpochPhase == bpr::app::detail::github_epoch_fixture_phase::single)
					 || (*reviewProgressPushProbe == "after" && fixtureOptions.EpochPhase == bpr::app::detail::github_epoch_fixture_phase::reuse)))) {
			QTextStream{ stdout } << "REVIEW_PROGRESS_PUSH_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		if ((nativeNotificationProbe && nativeNotificationAttended)
			|| (nativeNotificationRequestCut
				&& nativeNotificationActivationCut)
			|| ((nativeNotificationRequestCut
				 || nativeNotificationActivationCut)
				&& !nativeNotificationProbe)
			|| (nativeNotificationCourse
				&& (!selectedFixture.has_value()
					|| *selectedFixture
						!= bpr::app::detail::
							github_public_path_fixture::github_com
					|| fixtureOptions.EpochPhase
						!= bpr::app::detail::github_epoch_fixture_phase::seed
					|| attendedLaunch || selfTest || renderPath.has_value()
					|| nativeAppearanceProbe || diffWorkbenchProbe
					|| diffWorkbenchShutdownProbe
					|| workbenchCompositionProbe
					|| uiforetwSelectedDiffProbe
					|| appearanceGestureProbe
					|| appearanceThemeCustomizationPath.has_value()
					|| reviewRoundTripCompositionProbe
					|| defectCompositionProbe.has_value()
					|| automatedStallProbe || epochMaintenanceProbe
					|| diffEvidenceDirectory.has_value()))) {
			QTextStream{ stdout }
				<< "NATIVE_NOTIFICATION_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}

		if (
			(diffWorkbenchProbe && diffWorkbenchShutdownProbe)
			|| ((diffWorkbenchProbe || diffWorkbenchShutdownProbe)
				&& (!selectedFixture.has_value()
					|| *selectedFixture
						!= bpr::app::detail::github_public_path_fixture::github_com
					|| fixtureOptions.EpochPhase
						!= bpr::app::detail::github_epoch_fixture_phase::single))) {
			QTextStream{ stdout }
				<< "DIFF_WORKBENCH_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		if ((workbenchCompositionProbe
			 && (!selectedFixture.has_value()
				 || *selectedFixture
					 != bpr::app::detail::
						 github_public_path_fixture::github_com
				 || !epochFixtureRoot.has_value()
				 || fixtureOptions.EpochPhase
					 != bpr::app::detail::github_epoch_fixture_phase::single
				 || diffWorkbenchProbe || diffWorkbenchShutdownProbe
				 || nativeAppearanceProbe || appearanceGestureProbe
				 || appearanceThemeCustomizationPath.has_value()
				 || epochMaintenanceProbe.has_value()
				 || automatedStallProbe || defectCompositionProbe.has_value()))
			|| (workbenchCompositionCutSelectionWire
				&& !workbenchCompositionProbe)) {
			QTextStream{ stdout }
				<< "WORKBENCH_COMPOSITION_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		if ((uiforetwSelectedDiffProbe
			 && (!selectedFixture.has_value()
				 || *selectedFixture
					 != bpr::app::detail::github_public_path_fixture::uiforetw_74
				 || !epochFixtureRoot.has_value()
				 || fixtureOptions.EpochPhase
					 != bpr::app::detail::github_epoch_fixture_phase::single
				 || !diffEvidenceAppearanceName.has_value()
				 || !diffEvidenceAppearance->has_value()
				 || workbenchCompositionProbe || diffWorkbenchProbe
				 || diffWorkbenchShutdownProbe || nativeAppearanceProbe
				 || appearanceGestureProbe
				 || appearanceThemeCustomizationPath.has_value()
				 || epochMaintenanceProbe.has_value() || automatedStallProbe
				 || reviewLedgerCompositionProbe.has_value()
				 || reviewRoundTripCompositionProbe
				 || defectCompositionProbe.has_value()))
			|| (uiforetwSelectedDiffCutSelectionWire
				&& !uiforetwSelectedDiffProbe)) {
			QTextStream{ stdout }
				<< "UIFORETW_SELECTED_DIFF_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		if (reviewLedgerCompositionProbe.has_value()
			&& (!selectedFixture.has_value()
				|| *selectedFixture
					!= bpr::app::detail::github_public_path_fixture::github_com
				|| !epochFixtureRoot.has_value()
				|| (*reviewLedgerCompositionProbe
							== bpr::app::detail::review_ledger_composition_probe::seed
						? fixtureOptions.EpochPhase
							!= bpr::app::detail::github_epoch_fixture_phase::seed
						: *reviewLedgerCompositionProbe
							== bpr::app::detail::review_ledger_composition_probe::reopen
						? fixtureOptions.EpochPhase
							!= bpr::app::detail::github_epoch_fixture_phase::reuse
						: fixtureOptions.EpochPhase
							!= bpr::app::detail::github_epoch_fixture_phase::single)
				|| workbenchCompositionProbe || diffWorkbenchProbe
				|| diffWorkbenchShutdownProbe || nativeAppearanceProbe
				|| appearanceGestureProbe
				|| appearanceThemeCustomizationPath.has_value()
				|| epochMaintenanceProbe.has_value() || automatedStallProbe
				|| defectCompositionProbe.has_value())) {
			QTextStream{ stdout }
				<< "REVIEW_LEDGER_COMPOSITION_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		if (reviewRoundTripCompositionProbe
			&& (!selectedFixture.has_value()
				|| *selectedFixture
					!= bpr::app::detail::github_public_path_fixture::github_com
				|| !epochFixtureRoot.has_value()
				|| fixtureOptions.EpochPhase
					!= bpr::app::detail::github_epoch_fixture_phase::single
				|| reviewLedgerCompositionProbe.has_value()
				|| workbenchCompositionProbe || diffWorkbenchProbe
				|| diffWorkbenchShutdownProbe || nativeAppearanceProbe
				|| appearanceGestureProbe
				|| appearanceThemeCustomizationPath.has_value()
				|| epochMaintenanceProbe.has_value() || automatedStallProbe
				|| defectCompositionProbe.has_value())) {
			QTextStream{ stdout }
				<< "REVIEW_ROUND_TRIP_COMPOSITION_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		if (defectCompositionProbe.has_value()
			&& (!selectedFixture.has_value()
				|| (*selectedFixture
						!= bpr::app::detail::github_public_path_fixture::github_com
					&& *selectedFixture
						!= bpr::app::detail::github_public_path_fixture::ghes_3_18)
				|| !epochFixtureRoot.has_value()
				|| (*defectCompositionProbe
							== bpr::app::detail::defect_composition_probe::seed
						? fixtureOptions.EpochPhase
							!= bpr::app::detail::github_epoch_fixture_phase::seed
						: fixtureOptions.EpochPhase
							!= bpr::app::detail::github_epoch_fixture_phase::reuse)
				|| reviewLedgerCompositionProbe.has_value()
				|| reviewRoundTripCompositionProbe || workbenchCompositionProbe
				|| diffWorkbenchProbe || diffWorkbenchShutdownProbe
				|| nativeAppearanceProbe || appearanceGestureProbe
				|| appearanceThemeCustomizationPath.has_value()
				|| epochMaintenanceProbe.has_value() || automatedStallProbe)) {
			QTextStream{ stdout } << "DEFECT_COMPOSITION_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		if (
			(diffWorkbenchProbe && !diffEvidenceDirectory.has_value())
			|| (!diffWorkbenchProbe && diffEvidenceDirectory.has_value())) {
			QTextStream{ stdout }
				<< "DIFF_WORKBENCH_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		// The gesture probe drives the composed settings surface, which only
		// exists on the fixture window. Refused rather than ignored, so a
		// mistyped invocation cannot report a silent success.
		if (appearanceGestureProbe && !selectedFixture.has_value()) {
			QTextStream{ stdout }
				<< "APPEARANCE_GESTURE_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		if (appearanceThemeCustomizationPath.has_value()
			&& (!diffWorkbenchProbe || !selectedFixture.has_value())) {
			QTextStream{ stdout }
				<< "APPEARANCE_THEME_CUSTOMIZATION_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
#endif

		// [[BPR-1602]]. A reset named on the command line, or chosen in the
		// recovery dialog, runs once before the profile's stores open.
		auto dataReset = std::optional<bpr::core::profile_data_reset_request>{ };
		if (const auto scope = launch.value("--reset-profile-data-scope")) {
			if (const auto named = bpr::core::profile_data_reset_selection_from_names(*scope)) {
				dataReset = bpr::core::profile_data_reset_request{ *named, true, launch.has("--reset-profile-data-copy") };
			}
		}
		if ((launch.has("--reset-profile-data-scope") && (!dataReset || bpr::core::admit_profile_data_reset(*dataReset) != bpr::core::release_maintenance_reason::none))
			|| (launch.has("--reset-profile-data-copy") && !launch.has("--reset-profile-data-scope"))) {
			QTextStream{ stdout } << "RESET_PROFILE_DATA_CONFIGURATION_FAILED\n";
			return EXIT_FAILURE;
		}
		const auto recoveryAnswer = launch.value("--profile-recovery-answer");
		const auto automatedRun   = selfTest || renderPath.has_value() || deviceProbe || launch.has("--public-preview-probe") || launch.has("--automated-run-budget-ms");
#if defined(BPR_BUILD_TESTING)
		// A developer build asks only where a course answers or a person looks.
		const auto offersRecovery = recoveryAnswer.has_value() || (launch.has("--attended-launch") && !automatedRun);
#else
		const auto offersRecovery = !automatedRun;
#endif
		if (launch.has("--reset-profile-data") && !dataReset) {
			if (!offersRecovery) {
				QTextStream{ stdout } << "RESET_PROFILE_DATA_CONFIGURATION_FAILED\n";
				return EXIT_FAILURE;
			}
			dataReset = ask_profile_recovery(profileLaunch->Profile, { }, recoveryAnswer);
			if (!dataReset) {
				return EXIT_SUCCESS;
			}
		}
		auto recoveryCause  = std::optional<QString>{ };
		auto recoveryOffers = 0;
		// [[BPR-2043]]. Told once the refused desktop has gone, as recovery is.
		auto updateRefused = false;

		bpr::app::github_application*              application = nullptr;
		std::unique_ptr<bpr::app::profile_desktop> desktop;
		auto                                       completed = [&](bpr::app::profile_desktop_startup_result aResult) {
			if (!aResult) {
				if (aResult.error() == bpr::app::github_application_startup_failure::activation_queued) {
					QTextStream{ stdout } << "PROFILE_ACTIVATION_QUEUED\n";
					return;
				}
				if (aResult.error() == bpr::app::github_application_startup_failure::activation_indeterminate) {
					QTextStream{ stdout } << "PROFILE_ACTIVATION_INDETERMINATE_NO_RETRY\n";
					desktop->quit(EXIT_FAILURE);
					return;
				}
				if (aResult.error() == bpr::app::github_application_startup_failure::activation_refused) {
					QTextStream{ stdout } << "PROFILE_ACTIVATION_REFUSED\n";
					desktop->quit(EXIT_FAILURE);
					return;
				}
#if defined(BPR_BUILD_TESTING)
				// [[BPR-0843]]. As for the exception below ([[BPR-0435]]): the
				// verdict on stdout stays the one word every reader matches, and
				// a developer build names the refusal on stderr. A tests-disabled
				// build compiles this away and says no more than before.
				if (aResult.error() != bpr::app::github_application_startup_failure::owner_busy) {
					bpr::app::detail::terminal_text_stream{ } << "STARTUP_FAILED_CAUSE: startup_failure=" << startup_failure_name(aResult.error()) << '\n';
					// [[BPR-0877]]. `registry` above is a catch-all arm, so the
					// profile refusal that actually fired follows on its own
					// line: the line above keeps the exact wording a contract
					// already matches.
					if (const auto refusal = bpr::app::profile_startup_refusal_name(); !refusal.empty()) {
						bpr::app::detail::terminal_text_stream{ } << "STARTUP_PROFILE_REFUSAL:" << QString::fromStdString(refusal) << '\n';
					}
					// [[BPR-0882]]. `unavailable` is what every step between
					// admission and the first window reports, so the arm that
					// refused, and what it caught, follow on their own line.
					if (const auto source = bpr::app::startup_failure_source(); !source.empty()) {
						bpr::app::detail::terminal_text_stream{ } << "STARTUP_FAILURE_SOURCE:" << QString::fromStdString(source) << '\n';
					}
				}
#endif
				QTextStream{ stdout } << (aResult.error() == bpr::app::github_application_startup_failure::owner_busy ? "PROFILE_ALREADY_OPEN\n" : "STARTUP_FAILED\n");
				// [[BPR-1602]]. Offered once the failed desktop has gone, so the
				// profile's lease and every store are released first. Two offers
				// at most: clearing caches, then resetting everything.
				updateRefused = offersRecovery && aResult.error() == bpr::app::github_application_startup_failure::update_lifetime;
				if (offersRecovery && recoverable_startup_failure(aResult.error()) && recoveryOffers < 2) {
					++recoveryOffers;
					recoveryCause = aResult.error() == bpr::app::github_application_startup_failure::root
						? QStringLiteral("This profile’s folder could not be opened or recovered.")
						: QStringLiteral("A local database in this profile could not be opened.");
				}
				desktop->quit(EXIT_FAILURE);
				return;
			}
			application = *aResult;
			if (automatedProfileRoot) {
				std::error_code error;
				const auto      rooted = std::filesystem::is_directory(*automatedProfileRoot, error) && !error;
				QTextStream{ stdout } << (rooted ? "AUTOMATED_PROFILE_PRIVATE_OK\n" : "AUTOMATED_PROFILE_PRIVATE_FAILED\n");
				if (!rooted) {
					desktop->quit(EXIT_FAILURE);
					return;
				}
			}
			try {
#if defined(BPR_BUILD_TESTING)
				if (!attendedUpdateRenderRoot.isEmpty()
					|| (fixtureName == "modified-missing-endpoint-v1" && !qEnvironmentVariableIsEmpty("BPR_ATTENDED_LATER_FILE_RENDER"))
					|| (launch.has("--attended-session-titles") && !qEnvironmentVariableIsEmpty("BPR_ATTENDED_SESSION_TITLES_RENDER"))) {
					application->window().setAttribute(Qt::WA_DontShowOnScreen);
				}
#endif
				application->show();

				auto       verifyNativePlatformVault = selfTest;
				auto       verifyCliEntry            = selfTest;
				const auto verifyDeviceAuthorization = selfTest && deviceProbe;
				const auto verifyPublicPreview       = selfTest
					&& (publicPreviewProbe || publicPreviewSelectionForced);
				const auto previewEnterprise = publicPreviewGhesCourse
					|| (publicPreviewProbe && enterpriseHostname.has_value());
#if defined(BPR_BUILD_TESTING)
				verifyNativePlatformVault = verifyNativePlatformVault && fixtureName.empty();
				verifyCliEntry            = verifyCliEntry && fixtureName.empty();
				// [[BPR-0797]]. The capability probe ends its run at the start
				// stage, so it never reaches the CLI entry course and must not
				// print that course's verdict as if it had.
				verifyCliEntry = verifyCliEntry && !capabilityProbe;
#endif
				// The person is the run. Everything else about the composition is
				// unchanged - same fixture-backed application, same window - so what
				// is inspected is what the automated courses drive.
				//
				// Guarded, not merely false, in a tests-disabled build: the flag does
				// not exist there and neither does the fixture it requires, so the
				// seam leaves no trace for the Release composition contract to find.
#if defined(BPR_BUILD_TESTING)
				const auto heldOpenForInspection         = attendedLaunch;
				const auto scheduleNativeNotificationRun = nativeNotificationCourse;
#else
				constexpr auto heldOpenForInspection         = false;
				constexpr auto scheduleNativeNotificationRun = false;
#endif
				const auto scheduleAutomatedRun = !heldOpenForInspection
					&& !scheduleNativeNotificationRun
					&& (selfTest || renderPath.has_value()
#if defined(BPR_BUILD_TESTING)
						|| !fixtureName.empty()
#endif
					);
#if defined(BPR_BUILD_TESTING)
				if (privateReviewCourse) {
					bpr::app::detail::schedule_private_review_course(*application, std::string{ *privateReviewCourse }, std::string{ privateReviewRepresentation });
				} else if (scheduleNativeNotificationRun) {
					schedule_native_notification_run(
						*application,
						std::make_shared<native_notification_run>(native_notification_run{
							.Budget        = automatedRunBudget,
							.Attended      = nativeNotificationAttended,
							.RequestCut    = nativeNotificationRequestCut,
							.ActivationCut = nativeNotificationActivationCut,
							.SignalObservationCut
							= nativeNotificationSignalObservationCut,
						}));
				} else
#endif
					if (scheduleAutomatedRun) {
					schedule_automated_run(
						*application,
						std::make_shared<automated_run>(
							automated_run{
								.Stage                     = automated_run::stage::start,
								.Attempts                  = 0U,
								.Budget                    = automatedRunBudget,
								.PresentationPassed        = false,
								.RenderSaved               = true,
								.VerifyNativePlatformVault = verifyNativePlatformVault,
								.CapabilityProbe           = capabilityProbe,
								.Cli                       = automated_run::cli_entry_probe_state{
									.Enabled            = verifyCliEntry,
									.EnterpriseHostname = std::move(enterpriseHostname),
								},
								.Device = automated_run::device_authorization_probe_state{
									.Enabled       = verifyDeviceAuthorization,
									.Registered    = registeredDeviceCourse || deviceRefreshCourse,
									.BrowserProbe  = verifyDeviceAuthorization && deviceBrowserProbe,
									.PanelCourse   = verifyDeviceAuthorization && devicePanelCourse,
									.GhesCourse    = verifyDeviceAuthorization && deviceGhesCourse,
									.RefreshCourse = verifyDeviceAuthorization && deviceRefreshCourse,
									.OrphanCourse  = verifyDeviceAuthorization && deviceOrphanCourse,
								},
								.PublicPreview = automated_run::public_preview_probe_state{
									.Enabled          = verifyPublicPreview,
									.Course           = verifyPublicPreview && publicPreviewEnabledCourse,
									.HistoricalCourse = verifyPublicPreview && publicPreviewHistoricalCourse,
#if defined(BPR_BUILD_TESTING)
									.EmptyTimeline         = fixtureOptions.EmptyHistoricalTimeline || fixtureOptions.TimelineCourse == "failed" || fixtureOptions.TimelineCourse == "refused" || fixtureOptions.TimelineCourse == "capped",
									.MissingHistoricalBase = fixtureOptions.TimelineCourse == "missing-base",
									.RewrittenBase         = fixtureOptions.TimelineCourse == "rewritten-base" && fixtureOptions.EpochPhase == bpr::app::detail::github_epoch_fixture_phase::reuse,
#endif
									.DragCourse      = verifyPublicPreview && publicPreviewDragCourse,
									.Enterprise      = verifyPublicPreview && previewEnterprise,
									.SelectionForced = publicPreviewSelectionForced,
									.LiveCandidate   = publicPreviewLiveCandidate,
									.DryRun          = publicPreviewLiveDryRun,
								},
#if defined(BPR_BUILD_TESTING)
								.Fixture                         = !fixtureName.empty(),
								.WorkbenchCompositionProbe       = workbenchCompositionProbe,
								.UIforEtwSelectedDiffProbe       = uiforetwSelectedDiffProbe,
								.UIforEtwSelectedDiffDirectory   = uiforetwSelectedDiffDirectory,
								.ReviewLedgerCompositionProbe    = reviewLedgerCompositionProbe,
								.ReviewRoundTripCompositionProbe = reviewRoundTripCompositionProbe,
								.ThreadedReplyProbe              = threadedReplyProbe,
								.LabelAuthoringProbe             = labelAuthoringProbe,
								.LabelAuthoringEvidenceDirectory = labelAuthoringEvidence.has_value() ? std::optional<std::string>{ std::string{ *labelAuthoringEvidence } } : std::nullopt,
								.PublishedFileSwitchProbe        = publishedFileSwitchProbe,
								.PublishedFileSwitchTiming       = publishedFileSwitchTiming == std::optional<std::string_view>{ "late" } ? bpr::app::detail::published_file_switch_timing::late : publishedFileSwitchTiming == std::optional<std::string_view>{ "draft" } ? bpr::app::detail::published_file_switch_timing::draft
																																																																		   : bpr::app::detail::published_file_switch_timing::settled,
								.StartReviewCourse               = startReviewCourse == std::optional<std::string_view>{ "pending" } ? std::optional{ bpr::app::detail::start_review_course::pending } : startReviewCourse == std::optional<std::string_view>{ "finish" } ? std::optional{ bpr::app::detail::start_review_course::finish }
									: startReviewCourse == std::optional<std::string_view>{ "refused" }                                                                                                                                                                   ? std::optional{ bpr::app::detail::start_review_course::refused }
									: startReviewCourse == std::optional<std::string_view>{ "uncertain" }                                                                                                                                                                 ? std::optional{ bpr::app::detail::start_review_course::uncertain }
									: startReviewCourse == std::optional<std::string_view>{ "again" }                                                                                                                                                                     ? std::optional{ bpr::app::detail::start_review_course::again }
									: startReviewCourse == std::optional<std::string_view>{ "kept" }                                                                                                                                                                      ? std::optional{ bpr::app::detail::start_review_course::kept }
									: startReviewCourse == std::optional<std::string_view>{ "restored" }                                                                                                                                                                  ? std::optional{ bpr::app::detail::start_review_course::restored }
																																																																		  : std::nullopt,
								.ReplyDraftCourse                = replyDraftCourse,
								.FeedbackResponseCourse          = feedbackResponseCourse,
								.RefreshPickCourse               = refreshPickCourse,
								.DraftDeleteCourse               = draftDeleteCourse,
								.ReviewProgressPushProbe         = reviewProgressPushProbe == std::optional<std::string_view>{ "before" } ? std::optional{ bpr::app::detail::review_progress_push_course::before } : reviewProgressPushProbe == std::optional<std::string_view>{ "after" } ? std::optional{ bpr::app::detail::review_progress_push_course::after }
																																																																						   : std::nullopt,
								.LineDraftCourse                 = lineDraftCourse,
								.CancelFirstBaseNumbering        = cancelFirstBaseNumbering,
								.StaleBaseNumbering              = staleBaseNumbering,
								.DefectCompositionProbe          = defectCompositionProbe,
								.OverviewSinceReviewRequested    = overviewSinceReview,
								.ReviewBehaviourRequested        = reviewBehaviour,
								.SavedServerRequested            = savedServerCourse,
								.DiffProbe                       = diffWorkbenchProbe,
								.DiffShutdownProbe               = diffWorkbenchShutdownProbe,
								.StallProbe                      = automatedStallProbe,
								.ThemeCustomizationPath          = appearanceThemeCustomizationPath.has_value() ? std::optional<std::string>{ std::string{ *appearanceThemeCustomizationPath } } : std::nullopt,
								.AppearanceGestureProbe          = appearanceGestureProbe,
								.FixtureName                     = fixtureName,
								.ExpectedActiveHostText          = std::move(expectedActiveHostText),
								.Expectations                    = std::move(fixtureExpectations),
								.EpochPhase                      = fixtureOptions.EpochPhase,
								.MaintenanceProbe                = selectedMaintenanceProbe,
								.Appearance                      = automated_run::native_appearance_probe_state{
									.Enabled       = nativeAppearanceProbe,
									.EvidencePaths = nativeAppearancePaths.value_or(native_appearance_evidence_paths{ }),
								},
								.DiffEvidenceDirectory  = diffEvidenceDirectory,
								.DiffEvidenceAppearance = *diffEvidenceAppearance,
#endif
								.RenderPath                 = renderPath,
								.RenderCollapsesFilesDrawer = renderCollapsesFilesDrawer,
							}));
				}
#if defined(BPR_BUILD_TESTING)
				if (heldOpenForInspection && (attendedOpenFile.has_value() || attendedOpenPullRequest)) {
					auto look = std::optional<std::string>{ };
					if (reviewSamples) {
						look = "checks";
						if (const auto width = qEnvironmentVariableIntValue("BPR_ATTENDED_HOME_WIDTH"); width == 900 || width == 1'000) {
							look = "compact-home";
						} else if (qEnvironmentVariableIntValue("BPR_ATTENDED_SUGGEST_CHANGE") == 1) {
							look = "suggest-change";
						}
					}
					if (attendedUpdateConflict) {
						look = "update-conflict";
					}
					if (attendedAuthorWorktree) {
						look = std::string{ "author-worktree" };
					}
					if (attendedWorkshopAgent.has_value()) {
						look = std::string{ "workshop" };
					}
					if (attendedAgentLook.has_value()) {
						look = std::string{ "agent" };
					}
	#if defined(BPR_AGENT_INTEGRATIONS)
					if (const auto program = launch.value("--attended-session-titles"); program && !program->empty()) {
						AttendedSessionTitlesAgent = std::string{ *program };
						look                       = std::string{ "session-titles" };
					}
	#endif
					if (attendedAgentHelpers.has_value()) {
						look = std::string{ "agent-helpers" };
					}
					if (attendedRepositoryLook) {
						look = std::string{ "repository" };
					}
					if (attendedPromptEditor) {
						look = std::string{ "prompt-editor" };
					}
					if (attendedShareLook) {
						look = std::string{ "share" };
					}
					if (launch.has("--attended-profiles-look")) {
						look = std::string{ "profiles" };
					}
					if (const auto agent = launch.value("--attended-launch-options-look"); agent.has_value() && !agent->empty()) {
						AttendedLaunchOptionsAgent = std::string{ *agent };
						look                       = std::string{ "launch-options" };
					}
					if (const auto folder = launch.value("--attended-launch-fix-look"); folder.has_value() && !folder->empty()) {
						AttendedLaunchFixAgents = std::string{ *folder };
						look                    = std::string{ "launch-fix" };
					}
					if (attendedUnknownReviewLook) {
						look = std::string{ "unknown-review" };
					}
					if (attendedFinishReviewLook) {
						look = std::string{ "finish-review" };
					}
					if (launch.has("--attended-local-comments-look")) {
						look = std::string{ "local-comments" };
					}
					if (attendedLocalDraft.has_value() && !attendedLocalDraft->empty()) {
						AttendedLocalDraftPath   = std::string{ *attendedLocalDraft };
						AttendedLocalDraftTour   = launch.has("--attended-local-draft-tour");
						AttendedLocalDraftAuthor = launch.has("--attended-local-draft-author");
						AttendedLocalDraftCheck  = launch.has("--attended-local-draft-check");
						if (const auto edit = launch.value("--attended-local-draft-edit"); edit.has_value()) {
							AttendedLocalDraftEdit = std::string{ *edit };
						}
						if (const auto workflow = launch.value("--attended-local-draft-workflow"); workflow.has_value()) {
							AttendedLocalDraftWorkflow = std::string{ *workflow };
						}
						if (const auto number = launch.value("--attended-local-draft-pull-request"); number.has_value()) {
							AttendedLocalDraftPullRequest = std::strtoull(std::string{ *number }.c_str(), nullptr, 10);
						}
						// One frozen look serves two: its launcher passes the
						// environment through, so the owner's command can name
						// the second generated worktree and its pull request.
						if (const auto other = qEnvironmentVariable("BPR_ATTENDED_LOCAL_DRAFT_PATH"); !other.isEmpty()) {
							AttendedLocalDraftPath = other.toStdString();
						}
						if (const auto number = qEnvironmentVariable("BPR_ATTENDED_LOCAL_DRAFT_PULL_REQUEST"); !number.isEmpty()) {
							AttendedLocalDraftPullRequest = number.toULongLong();
						}
						look = std::string{ "local-draft" };
						// [[BPR-2172]], [[BPR-2173]], [[BPR-2175]]. And others:
						// the owner's command can ask, by name, for the Local
						// comments look or Finish your review on the same
						// fixture file instead of the draft, so one frozen build
						// serves a round's looks.
						if (const auto instead = qEnvironmentVariable("BPR_ATTENDED_LOOK_INSTEAD");
							instead == QStringLiteral("local-comments") || (instead == QStringLiteral("finish-review") && attendedFinishReviewLook)) {
							AttendedLocalDraftPath.clear();
							look = instead.toStdString();
						}
					}
					if (attendedConversationLook) {
						look = std::string{ "conversation" };
					}
					if (attendedTourLook) {
						look = std::string{ attendedDrawerContextLook ? "drawer-context" : "tour" };
					}
					if (attendedTourFollowerLook) {
						look = std::string{ "tour-follower" };
					}
					if (attendedTourAuthoring) {
						look = std::string{ "tour-authoring" };
					}
					if (attendedPreflightLook.has_value()) {
						look = attendedPreflightLook;
						// [[BPR-1085]]. Two of the fixture's threads become the
						// fixture account's own blocking feedback, in the
						// fixture's responses only, before the first read.
						bpr::app::detail::github_application_fixture_access::stage_server_root(*application, "PRRT_cc_3", "issue (blocking): 1280 by 720 should be a named constant before this ships.", std::nullopt, std::pair{ std::string{ "U_fixture-author" }, std::string{ "fixture-author" } });
						bpr::app::detail::github_application_fixture_access::stage_server_root(*application, "PRRT_cc_4", "todo (blocking): Rename Handler to OnClick while you are here.", std::nullopt, std::pair{ std::string{ "U_fixture-author" }, std::string{ "fixture-author" } });
					}
					if (attendedTourStop) {
						// [[BPR-1086]]. The pull request's author published a tour
						// stop on that thread, pinned source and heading first, and
						// labelled its narrative; the fixture's responses only,
						// before the first read.
						const std::array navigation{ bpr::core::tour_markdown_link{ "Previous", "https://github.com/bpr-fixtures/nested-folders/pull/21#discussion_r1" },
													 bpr::core::tour_markdown_link{ "Tour overview", "https://github.com/bpr-fixtures/nested-folders/pull/21#pullrequestreview-9" },
													 bpr::core::tour_markdown_link{ "Next", "https://github.com/bpr-fixtures/nested-folders/pull/21#discussion_r3" } };
						const auto       stop = bpr::core::render_tour_stop(
							"Why the width is clamped", 2,
							"issue (blocking): A zero-width view divides by zero in the aspect ratio below.\n\nThe clamp keeps the renderer safe until the caller checks the size itself.",
							navigation, "https://github.com/bpr-fixtures/nested-folders/blob/b20cb443428212543f5911e091a0ffeb407d23cf/src/engine/renderer.cpp#L10-L14");
						if (stop) {
							bpr::app::detail::github_application_fixture_access::stage_server_root(*application, "PRRT_cc_2", stop, std::nullopt, std::pair{ std::string{ "U_fixture-author" }, std::string{ "fixture-author" } });
						}
						QTextStream{ stdout } << (stop ? "ATTENDED_TOUR_STOP_STAGED\n" : "ATTENDED_TOUR_STOP_FAILED\n");
					}
					if (attendedAccountSetupLook) {
						schedule_attended_account_setup_look(*application, accountSetupApproval);
					} else if (launch.has("--attended-babysat-update")) {
						schedule_attended_babysat_update(*application, QStringLiteral("bpr-fixtures/babysat-update#%1").arg(fixtureName == "babysat-quiet-update-v1" ? 32 : 31),
														 launch.value("--epoch-fixture-phase") == std::optional<std::string_view>{ "reuse" });
					} else if (attendedHomeLook) {
						schedule_attended_home_look(*application, attendedPullRequest, readDelayFixture ? readDelayFixture : std::make_shared<bpr::app::detail::github_read_delay_fixture>(), readDelay.value_or(0U), attendedHomeBabysitting);
					} else {
						schedule_attended_reveal(*application, std::string{ attendedOpenFile.value_or(std::string_view{ }) }, attendedPullRequest, std::move(look),
												 attendedReadState ? std::optional<std::string>{ fixtureName } : std::nullopt, attendedOpenOnGithub);
						if (attendedTourMovedLook || attendedTourLeftoverLook) {
							// Once the reveal shows the file, the tour is written on it.
							schedule_attended_tour_moved_look(*application, fixtureOptions.ReviewSubmissionServer, attendedTourLeftoverLook);
						}
					}
				}
				if (heldOpenForInspection && attendedOpenSettings) {
					schedule_attended_settings(*application);
				}
#endif

			} catch (...) {
#if defined(BPR_BUILD_TESTING)
				// [[BPR-0882]]. The runtime and its window exist by now, so what
				// threw is this entry point's own show or run setup. The outer
				// handler's cause line never sees it, so it is named here, the
				// way the composition's own arms are.
				bpr::app::detail::note_startup_failure("entry-point-run-setup", std::current_exception());
				bpr::app::detail::terminal_text_stream{ } << "STARTUP_FAILURE_SOURCE:" << QString::fromStdString(bpr::app::startup_failure_source()) << '\n';
#endif
				QTextStream{ stdout } << "STARTUP_FAILED\n";
				desktop->quit(EXIT_FAILURE);
			}
		};
		// [[BPR-0820]]. The gate behind the private-profile seam above. Every
		// composition below that is not a fixture resolves an absent root to
		// the default application data root, which is a person's profile, so
		// an automated run reaching one without a root is refused here, before
		// a lease is taken or a store opened. A future flag or start path that
		// skipped the seam fails its course on every host rather than only on
		// one where a person's application happens to be open.
		if ((selfTest || renderPath.has_value())
			&& !config.ApplicationDataRoot.has_value()
#if defined(BPR_BUILD_TESTING)
			&& !selectedFixture.has_value()
#endif
		) {
			QTextStream{ stdout } << "AUTOMATED_PROFILE_PRIVATE_FAILED\n";
			return EXIT_FAILURE;
		}
		const auto startDesktop = [&](const std::optional<bpr::core::profile_data_reset_request>& aReset) {
			auto attempt      = config;
			attempt.DataReset = aReset;
#if defined(BPR_BUILD_TESTING)
			auto fixture      = fixtureOptions;
			fixture.DataReset = aReset;
#endif
			desktop =
#if defined(BPR_BUILD_TESTING)
				selectedFixture                ? bpr::app::detail::github_application_fixture_access::start_desktop(*selectedFixture, std::move(fixture), completed)
				: publicPreviewSelectionForced ? bpr::app::detail::github_application_fixture_access::start_desktop_public_preview_selection_available(std::move(attempt), completed)
											   :
#endif
											   bpr::app::profile_desktop::start(std::move(attempt), completed);
		};
		startDesktop(dataReset);

		QTimer desktopPoll;
		QObject::connect(&desktopPoll, &QTimer::timeout, &qtApplication, [&desktop] { if (desktop && desktop->is_quiescent()) { QCoreApplication::exit(desktop->exit_code()); } });
		desktopPoll.start(10);
		auto exitCode = QApplication::exec();
		if (const auto refusal = updateRefused && desktop ? desktop->update_refusal() : std::nullopt) {
			tell_update_lifetime_refusal(*refusal, recoveryAnswer.has_value());
		}
		// [[BPR-1602]]. A profile that could not open is offered the recovery
		// dialog after its desktop has gone; a confirmed reset starts it again
		// in this process, with the reset run before its stores open.
		while (recoveryCause) {
			const auto cause   = *std::exchange(recoveryCause, std::nullopt);
			const auto request = ask_profile_recovery(profileLaunch->Profile, cause, recoveryAnswer);
			if (!request) {
				break;
			}
			desktop.reset();
			application = nullptr;
			startDesktop(request);
			exitCode = QApplication::exec();
		}
		return exitCode;
	} catch (const std::exception& error) {
#if defined(BPR_BUILD_TESTING)
		// The verdict on stdout stays one word. A developer build says on
		// stderr what threw, because the first Windows Qt-graph run spent
		// thirty-five tests on a startup failure nothing could name
		// (BPR-0435). A tests-disabled build says nothing more, as before.
		bpr::app::detail::terminal_text_stream{ } << "STARTUP_FAILED_CAUSE: "
												  << QString::fromStdString(bpr::app::detail::bounded_startup_diagnostic(error.what())) << '\n';
#else
		static_cast<void>(error);
#endif
		QTextStream{ stdout } << "STARTUP_FAILED\n";
		return EXIT_FAILURE;
	} catch (...) {
		QTextStream{ stdout } << "STARTUP_FAILED\n";
		return EXIT_FAILURE;
	}
}
