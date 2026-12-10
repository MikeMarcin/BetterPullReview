#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_AGENT_ENTRY_DIALOG_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_AGENT_ENTRY_DIALOG_HPP

#include "bpr/application/launch_options.hpp"
#include "bpr/core/agent_entry.hpp"
#include "bpr/core/agent_program_bundle.hpp"
#include "bpr/qt/argument_list_editor.hpp"

#include <QDialog>
#include <QString>

#include <expected>
#include <functional>
#include <optional>
#include <string>
#include <vector>

class QAbstractButton;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QDialogButtonBox;
class QEvent;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QResizeEvent;
class QTableWidget;
class QToolButton;
class QTreeWidget;
class QWidget;

namespace bpr::qt {
	/// \brief [[BPR-2483]]. A choice among two or three named values, drawn
	/// as the Settings pages draw one: Overview's segmented chips
	/// (`counts_mode_button`), one checked at a time. Each option carries an
	/// integer value.
	class segmented_choice final : public QWidget
	{
	public:
		explicit segmented_choice(QWidget* aParent = nullptr);
		/// Adds an option named \p aText for \p aValue, its object name
		/// `objectName()` + \p aSuffix.
		void add_option(const QString& aText, int aValue, const QString& aSuffix);
		void clear();
		/// Checks the option for \p aValue; the first when there is none.
		void               set_value(int aValue);
		[[nodiscard]] auto value() const -> int;
		[[nodiscard]] auto count() const -> int;
		/// The option for \p aValue, or null.
		[[nodiscard]] auto option(int aValue) const -> QAbstractButton*;
		void               set_change(std::function<void()> aChange);

	private:
		QButtonGroup*         Group = nullptr;
		std::function<void()> Change;
	};

	/// \brief [[BPR-2303]]. What the program field's Choose… asks of the host.
	struct agent_program_host
	{
		/// Shows a chooser over `aParent` starting at `aStart` and answers the
		/// path chosen, or empty. Empty: the platform's own chooser, which on
		/// macOS lets an app bundle be chosen or browsed into.
		std::function<QString(QWidget* aParent, const QString& aTitle, const QString& aStart)> Choose;
		/// Reads the app bundle at a path that `core::names_app_bundle`
		/// accepts, or none when it is not a folder. Empty: a `.app` path is
		/// kept as written, as on Windows and Linux.
		std::function<std::optional<core::app_bundle_listing>(const std::string& aBundle)> ReadBundle;
		/// RFC-BPR-0134 ([[BPR-2484]]). Runs Test this agent for the entry
		/// as Edit agent shows it and answers on the window's thread. Empty:
		/// the tab offers no test.
		std::function<void(const core::agent_entry& aEntry, std::function<void(application::launch_test_outcome)> aDone)> Test;
		/// Stops a test that runs.
		std::function<void()> StopTest;
		/// RFC-BPR-0134 ([[BPR-2485]]). Find a command line that works after
		/// a failed test that showed the observation; answers with the rows
		/// tried. Empty: the test window offers no search.
		std::function<void(const core::agent_entry& aEntry, const core::launch_test_observation& aFirst, std::function<void(std::vector<application::launch_find_row>)> aDone)> Find;
	};

	/// \brief [[BPR-1753]], owner amendment 2026-10-23; RFC-BPR-0134
	/// ([[BPR-2483]]). Adds or edits one agent on two tabs. **Agent** says
	/// which agent this is and what a review grants it: Name, Speaks,
	/// Program with its arguments and launch profile read-only under it,
	/// Model, Effort, Scratch folder starts and Build and run tests.
	/// **Launch Options** says how its program is started: its arguments,
	/// the order and spelling of its command line, what is sent, the agent's
	/// own tools and the launcher's settings, beside the live argument list
	/// for each kind of run and Test this agent.
	///
	/// \details Presentation only: `core::inspect_agent_entry` and
	/// `application::inspect_entry_launches` say whether the entry may be
	/// kept, and OK waits until it may; a refused command line names its rule
	/// beside the argument. The arguments are taken as written, one per row,
	/// and are never split or quoted further; nothing runs them through a
	/// shell. A test runs only through the host, only when pressed.
	class agent_entry_dialog final : public QDialog
	{
	public:
		explicit agent_entry_dialog(const core::agent_entry& aEntry, QWidget* aParent = nullptr, agent_program_host aHost = { });

		[[nodiscard]] auto entry() const -> core::agent_entry;
		[[nodiscard]] auto name() const noexcept -> QLineEdit* { return Name; }
		[[nodiscard]] auto protocol() const noexcept -> QComboBox* { return Protocol; }
		[[nodiscard]] auto program() const noexcept -> QLineEdit* { return Program; }
		/// [[BPR-2483]]. The line under Program: the entry's arguments and
		/// its launch profile's name, read-only.
		[[nodiscard]] auto program_line() const noexcept -> QLabel* { return ProgramLine; }
		/// [[BPR-2318]]. The arguments, one per row (Launch Options).
		[[nodiscard]] auto arguments() const noexcept -> argument_list_editor* { return Arguments; }
		[[nodiscard]] auto model() const noexcept -> QLineEdit* { return Model; }
		[[nodiscard]] auto check() const noexcept -> QPlainTextEdit* { return Check; }
		[[nodiscard]] auto effort() const noexcept -> QComboBox* { return Effort; }
		/// [[BPR-1918]]. Strict run checks; none for a popular agent.
		[[nodiscard]] auto strict_checks() const noexcept -> QCheckBox* { return StrictChecks; }
		/// [[BPR-2307]]. Rely on the launcher's sandbox; none for a popular
		/// agent, hidden unless the protocol is a Codex one.
		[[nodiscard]] auto launcher_sandbox() const noexcept -> QCheckBox* { return LauncherSandbox; }
		/// [[BPR-2007]], [[BPR-2008]]. Scratch folder starts and Build and
		/// run tests: the Settings pages' switches.
		[[nodiscard]] auto scratch_starts() const noexcept -> QCheckBox* { return ScratchStarts; }
		[[nodiscard]] auto mcp_servers() const noexcept -> segmented_choice* { return McpServers; }
		/// [[BPR-2438]], RFC-BPR-0132. Per-agent web search setting.
		[[nodiscard]] auto web_search() const noexcept -> segmented_choice* { return WebSearch; }
		/// RFC-BPR-0143 ([[BPR-2565]]). Check tools: the names, hidden on an
		/// agent whose protocol cannot limit a launch to them, and the line
		/// under them that warns what naming one means, or says why there is
		/// no setting.
		[[nodiscard]] auto check_tools() const noexcept -> QLineEdit* { return CheckTools; }
		[[nodiscard]] auto check_tools_meaning() const noexcept -> QLabel* { return CheckToolsMeaning; }
		/// [[BPR-2565]]. The caution mark beside the warning, hidden with it.
		[[nodiscard]] auto check_tools_caution() const noexcept -> QWidget* { return CheckToolsCaution; }
		[[nodiscard]] auto instructions() const noexcept -> QComboBox* { return Instructions; }
		/// [[BPR-2463]]. How a skill a prompt names reaches this agent, and
		/// the line under it that says what this kind of agent does.
		[[nodiscard]] auto skills() const noexcept -> QComboBox* { return Skills; }
		[[nodiscard]] auto skills_meaning() const noexcept -> QLabel* { return SkillsMeaning; }
		[[nodiscard]] auto builds() const noexcept -> QCheckBox* { return Builds; }
		[[nodiscard]] auto problem() const noexcept -> QLabel* { return Problem; }
		[[nodiscard]] auto buttons() const noexcept -> QDialogButtonBox* { return Buttons; }
		[[nodiscard]] auto choose_button() const noexcept -> QPushButton* { return ChooseButton; }

		/// RFC-BPR-0134 ([[BPR-2483]]). The two tabs.
		[[nodiscard]] auto agent_tab() const noexcept -> QAbstractButton* { return AgentTab; }
		[[nodiscard]] auto launch_tab() const noexcept -> QAbstractButton* { return LaunchTab; }
		/// Shows the Launch Options tab (true) or the Agent tab.
		void show_launch_options(bool aLaunch);
		/// The parts in their order, the reviewer's groups among them.
		[[nodiscard]] auto order() const noexcept -> QListWidget* { return Order; }
		/// Moves the order's row \p aRow by \p aDelta, as a drag does; false
		/// when it cannot land, and the note says why.
		auto move_order_row(int aRow, int aDelta) -> bool;
		/// Adds a group of the reviewer's arguments after the selected part.
		[[nodiscard]] auto add_between_button() const noexcept -> QPushButton* { return AddBetween; }
		/// The selected group's arguments.
		[[nodiscard]] auto yours_editor() const noexcept -> argument_list_editor* { return YoursEditor; }
		[[nodiscard]] auto order_note() const noexcept -> QLabel* { return OrderNote; }
		/// How options are written; each null where the protocol has none.
		[[nodiscard]] auto folders() const noexcept -> segmented_choice* { return Folders; }
		[[nodiscard]] auto rules() const noexcept -> segmented_choice* { return Rules; }
		[[nodiscard]] auto print_spelling() const noexcept -> segmented_choice* { return PrintSpelling; }
		[[nodiscard]] auto work_folder() const noexcept -> segmented_choice* { return WorkFolder; }
		/// A custom Claude agent's writing settings, Sent or Not sent.
		[[nodiscard]] auto writing_settings() const noexcept -> QComboBox* { return WritingSettings; }
		[[nodiscard]] auto writing_settings_meaning() const noexcept -> QLabel* { return WritingSettingsMeaning; }
		[[nodiscard]] auto standard_label() const noexcept -> QLabel* { return StandardLabel; }
		[[nodiscard]] auto reset_button() const noexcept -> QPushButton* { return ResetButton; }
		/// Shown for: the kind of run the argument list is for.
		[[nodiscard]] auto shown_for() const noexcept -> QComboBox* { return ShownFor; }
		/// The live argument list: line, argument, the part it is.
		[[nodiscard]] auto argument_list() const noexcept -> QTreeWidget* { return ArgumentList; }
		/// Passes the checks, or the rule it breaks.
		[[nodiscard]] auto verdict() const noexcept -> QLabel* { return Verdict; }
		/// Antigravity's standing; hidden for another protocol.
		[[nodiscard]] auto standing() const noexcept -> QLabel* { return Standing; }
		/// The kept test result.
		[[nodiscard]] auto tested() const noexcept -> QLabel* { return Tested; }
		[[nodiscard]] auto test_button() const noexcept -> QPushButton* { return TestButton; }
		/// What a test costs, said before it is pressed.
		[[nodiscard]] auto test_cost() const noexcept -> QLabel* { return TestCost; }
		/// The last test's table, while its window is open.
		[[nodiscard]] auto test_table() const noexcept -> QTableWidget* { return TestTable; }
		/// The window that shows a test's result, while open.
		[[nodiscard]] auto test_window() const noexcept -> QDialog* { return TestWindow; }
		/// Takes \p aOutcome as a test's answer, as the host gives it.
		void take_test(const application::launch_test_outcome& aOutcome, const core::agent_entry& aTested);
		/// [[BPR-2485]]. Find a command line that works, in the test window,
		/// while its last test failed with an edit to try.
		[[nodiscard]] auto find_button() const noexcept -> QPushButton* { return FindButton; }
		/// Takes \p aRows as Find's answer, as the host gives it.
		void take_find(const std::vector<application::launch_find_row>& aRows);
		/// [[BPR-2485]]. Shows \p aEntry's launch profile and delivery on
		/// Launch Options, as Use this and Keep this fix do; saved with OK.
		void use_launch(const core::agent_entry& aEntry);

	protected:
		auto event(QEvent* aEvent) -> bool override;
		void resizeEvent(QResizeEvent* aEvent) override;

	private:
		/// Owner, 0.5.0 build 75: Add argument drew over the second argument
		/// row. The dialog is kept at least as tall as its contents need at
		/// its width, within the screen.
		void fit_height();
		void settle();
		void offer_efforts();
		/// [[BPR-2463]]. Says what the Skills choice does for the protocol
		/// shown, from `core::decide_skill_delivery`.
		void explain_skills();
		/// [[BPR-2303]]. Reads the program field as an app bundle when it
		/// names one, through the host.
		void read_bundle();
		/// Puts the bundle's program in the field once it is known.
		void show_bundle_program();
		/// Builds the Agent tab.
		auto build_agent_page(const core::agent_entry& aEntry) -> QWidget*;
		/// Builds the Launch Options tab.
		auto build_launch_page(const core::agent_entry& aEntry) -> QWidget*;
		/// Shows \p aProfile's order, forms and groups for the protocol shown.
		void load_profile(const core::launch_profile& aProfile);
		/// The profile the tab shows, Delivery aside.
		[[nodiscard]] auto shown_profile() const -> core::launch_profile;
		/// Refills the order list from \p aOrder and \p aYours.
		void fill_order(const std::vector<core::launch_part>& aOrder, const std::vector<core::launch_yours>& aYours);
		/// The argument list for the kind shown, its verdict and standing.
		void show_preview(const core::agent_entry& aEntry, const std::optional<application::launch_check_refusal>& aRefusal);
		void show_tested(const core::agent_entry& aEntry);
		void show_group_editor();
		void start_test();

		agent_program_host Host;
		/// The program a `.app` in the field runs, or why it runs none; none
		/// while the field names no bundle the host could read.
		std::optional<std::expected<std::string, core::app_bundle_refusal>> Bundle;

		core::agent_entry Base;
		/// The protocol the Launch Options tab was built for.
		core::agent_protocol LoadedProtocol = core::agent_protocol::claude_stream_json;
		/// The profile the tab last showed that could stand: a drag that
		/// cannot land goes back to it.
		core::launch_profile ShownProfile;
		/// The refusal last shown, so a new one brings its kind into view.
		std::optional<application::launch_check_refusal> ShownRefusal;
		/// The groups of the reviewer's own arguments, by index.
		std::vector<std::vector<std::string>> Groups;
		/// The kept test, as the last test left it.
		std::optional<core::launch_test_record> LastTest;
		bool                                    Loading = false;

		QWidget*              Pages                  = nullptr;
		QWidget*              AgentPage              = nullptr;
		QWidget*              LaunchPage             = nullptr;
		QAbstractButton*      AgentTab               = nullptr;
		QAbstractButton*      LaunchTab              = nullptr;
		QLineEdit*            Name                   = nullptr;
		QComboBox*            Protocol               = nullptr;
		QLineEdit*            Program                = nullptr;
		QLabel*               ProgramLine            = nullptr;
		argument_list_editor* Arguments              = nullptr;
		QPlainTextEdit*       Check                  = nullptr;
		QWidget*              CheckRow               = nullptr;
		QLineEdit*            Model                  = nullptr;
		QComboBox*            Effort                 = nullptr;
		QCheckBox*            StrictChecks           = nullptr;
		QCheckBox*            LauncherSandbox        = nullptr;
		QWidget*              LauncherSandboxRow     = nullptr;
		QLabel*               LauncherSandboxMeaning = nullptr;
		QWidget*              LauncherCard           = nullptr;
		QCheckBox*            ScratchStarts          = nullptr;
		segmented_choice*     McpServers             = nullptr;
		segmented_choice*     WebSearch              = nullptr;
		QLineEdit*            CheckTools             = nullptr;
		QLabel*               CheckToolsMeaning      = nullptr;
		QWidget*              CheckToolsCaution      = nullptr;
		QComboBox*            Instructions           = nullptr;
		QComboBox*            Skills                 = nullptr;
		QLabel*               SkillsMeaning          = nullptr;
		QComboBox*            WritingSettings        = nullptr;
		QWidget*              WritingSettingsRow     = nullptr;
		QLabel*               WritingSettingsMeaning = nullptr;
		QCheckBox*            Builds                 = nullptr;
		QLabel*               BuildsMeaning          = nullptr;
		QLabel*               StandardLabel          = nullptr;
		QLabel*               ChangesLabel           = nullptr;
		QPushButton*          ResetButton            = nullptr;
		QListWidget*          Order                  = nullptr;
		QPushButton*          AddBetween             = nullptr;
		QPushButton*          RemoveGroup            = nullptr;
		argument_list_editor* YoursEditor            = nullptr;
		QLabel*               OrderNote              = nullptr;
		QWidget*              FormsCard              = nullptr;
		QLabel*               FormsNone              = nullptr;
		segmented_choice*     Folders                = nullptr;
		segmented_choice*     Rules                  = nullptr;
		segmented_choice*     PrintSpelling          = nullptr;
		segmented_choice*     WorkFolder             = nullptr;
		QWidget*              FoldersRow             = nullptr;
		QWidget*              RulesRow               = nullptr;
		QWidget*              PrintRow               = nullptr;
		QWidget*              WorkFolderRow          = nullptr;
		QComboBox*            ShownFor               = nullptr;
		QTreeWidget*          ArgumentList           = nullptr;
		QLabel*               Verdict                = nullptr;
		QLabel*               Standing               = nullptr;
		QLabel*               Tested                 = nullptr;
		QPushButton*          TestButton             = nullptr;
		QLabel*               TestCost               = nullptr;
		QDialog*              TestWindow             = nullptr;
		QTableWidget*         TestTable              = nullptr;
		QPushButton*          FindButton             = nullptr;
		/// The last test's answer and the agent it tested, for Find.
		std::optional<application::launch_test_outcome> LastOutcome;
		core::agent_entry                               LastTested;
		QLabel*                                         Problem      = nullptr;
		QDialogButtonBox*                               Buttons      = nullptr;
		QPushButton*                                    ChooseButton = nullptr;
	};

	/// \brief How a view asks for an entry to be added or edited: the entry
	/// to start from, and the one the reviewer accepted, or none. The default
	/// opens `agent_entry_dialog`; a test answers without a window.
	using agent_entry_editor = std::function<std::optional<core::agent_entry>(const core::agent_entry& aStart, QWidget* aParent)>;
	[[nodiscard]] auto default_agent_entry_editor(agent_program_host aHost = { }) -> agent_entry_editor;
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_AGENT_ENTRY_DIALOG_HPP
