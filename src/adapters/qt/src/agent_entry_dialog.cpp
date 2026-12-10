#include "bpr/qt/agent_entry_dialog.hpp"
#include "bpr/qt/launch_remedy_words.hpp"

#include "bpr/core/antigravity_review_scope.hpp"
#include "bpr/core/check_tools.hpp"
#include "bpr/qt/info_glyph.hpp"
#include "bpr/qt/quiet_push_button.hpp"

#include "conversation_glyphs.hpp"
#include "profile_settings_parts.hpp"
#include "pull_request_overview_support.hpp"
#include "settings_card.hpp"

#if defined(Q_OS_MACOS)
	#include "program_chooser_mac.hpp"
#endif

#include <QAbstractItemModel>
#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QDir>
#include <QEvent>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontDatabase>
#include <QFormLayout>
#include <QFrame>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPaintEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QStyle>
#include <QTableWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <string>
#include <utility>

namespace bpr::qt {
	namespace {
		[[nodiscard]] auto text_of(const std::string_view aText) -> QString { return QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size())); }

		/// The Settings pages' row height and the space between a name and
		/// its glyph.
		constexpr auto row_height = 32;
		constexpr auto glyph_gap  = 4;

		enum order_role : int {
			/// 0: a part; 1: a group of the reviewer's arguments.
			order_kind = Qt::UserRole,
			/// The part's id, or the group's index.
			order_value,
		};

		[[nodiscard]] auto protocol_words(const core::agent_protocol aProtocol) -> QString
		{
			switch (aProtocol) {
			case core::agent_protocol::claude_stream_json: return QObject::tr("Claude Code (stream JSON)");
			case core::agent_protocol::codex_app_server:   return QObject::tr("Codex (App Server)");
			case core::agent_protocol::codex_jsonl_exec:   return QObject::tr("Codex (JSONL)");
			case core::agent_protocol::external_terminal:  return QObject::tr("Plain text");
			case core::agent_protocol::antigravity_acp:    return QObject::tr("Antigravity (ACP)");
			}
			return { };
		}

		[[nodiscard]] auto standard_words(const core::launch_standard aStandard) -> QString
		{
			switch (aStandard) {
			case core::launch_standard::claude_code:      return QObject::tr("Standard (Claude Code)");
			case core::launch_standard::claude_launcher:  return QObject::tr("Standard for a launcher");
			case core::launch_standard::codex_jsonl:      return QObject::tr("Standard (Codex JSONL)");
			case core::launch_standard::codex_app_server: return QObject::tr("Standard (Codex App Server)");
			case core::launch_standard::antigravity_acp:  return QObject::tr("Standard (Antigravity ACP)");
			}
			return { };
		}

		[[nodiscard]] auto part_words(const core::launch_part aPart) -> QString
		{
			switch (aPart) {
			case core::launch_part::print:             return QObject::tr("Print mode");
			case core::launch_part::skills_folder:     return QObject::tr("Skills folder");
			case core::launch_part::restrictions:      return QObject::tr("Restrictions");
			case core::launch_part::writing_settings:  return QObject::tr("Writing settings");
			case core::launch_part::scratch_folder:    return QObject::tr("Scratch folder");
			case core::launch_part::tool_rules:        return QObject::tr("Tool rules");
			case core::launch_part::mcp_off:           return QObject::tr("MCP servers off");
			case core::launch_part::session:           return QObject::tr("Session");
			case core::launch_part::instructions:      return QObject::tr("Instructions");
			case core::launch_part::format:            return QObject::tr("Stream format");
			case core::launch_part::model:             return QObject::tr("Model and effort");
			case core::launch_part::settings_read:     return QObject::tr("Settings read");
			case core::launch_part::subcommand:        return QObject::tr("Subcommand");
			case core::launch_part::work_folder:       return QObject::tr("Work folder");
			case core::launch_part::untrusted_project: return QObject::tr("Checkout untrusted");
			case core::launch_part::web_search:        return QObject::tr("Web search off");
			case core::launch_part::sandbox:           return QObject::tr("Sandbox");
			case core::launch_part::stdin_marker:      return QObject::tr("Question on standard input");
			case core::launch_part::settings_folder:   return QObject::tr("Settings folder");
			case core::launch_part::review_agent:      return QObject::tr("Review agent");
			case core::launch_part::resume:            return QObject::tr("Resume");
			}
			return { };
		}

		[[nodiscard]] auto kind_words(const application::launch_run_kind aKind) -> QString
		{
			switch (aKind) {
			case application::launch_run_kind::review:   return QObject::tr("A review with a scratch folder and skills");
			case application::launch_run_kind::question: return QObject::tr("An Agent tab question");
			case application::launch_run_kind::writing:  return QObject::tr("A tool-free writing run (Enhance)");
			case application::launch_run_kind::drafting: return QObject::tr("A read-only drafting run");
			}
			return { };
		}

		[[nodiscard]] auto web_search_words(const core::agent_web_search aValue) -> QString
		{
			switch (aValue) {
			case core::agent_web_search::off:         return QObject::tr("Off");
			case core::agent_web_search::search_only: return QObject::tr("Search only");
			case core::agent_web_search::own:         return QObject::tr("Agent's own");
			}
			return { };
		}

		[[nodiscard]] auto check_words(const core::launch_test_check aCheck) -> QString
		{
			switch (aCheck) {
			case core::launch_test_check::starts:       return QObject::tr("Starts");
			case core::launch_test_check::signed_in:    return QObject::tr("Signed in");
			case core::launch_test_check::folder:       return QObject::tr("Folder");
			case core::launch_test_check::skills:       return QObject::tr("Skills");
			case core::launch_test_check::restrictions: return QObject::tr("Restrictions");
			case core::launch_test_check::instructions: return QObject::tr("Instructions");
			case core::launch_test_check::question:     return QObject::tr("Question");
			}
			return { };
		}

		/// What the first failure in a test's row means.
		[[nodiscard]] auto failure_words(const core::launch_test_check aCheck, const QString& aName) -> QString
		{
			switch (aCheck) {
			case core::launch_test_check::starts:       return QObject::tr("%1 did not start, or did not answer in its protocol.").arg(aName);
			case core::launch_test_check::signed_in:    return QObject::tr("%1 started and said it isn't signed in.").arg(aName);
			case core::launch_test_check::folder:       return QObject::tr("%1 started in another folder than the one it was given.").arg(aName);
			case core::launch_test_check::skills:       return QObject::tr("%1 did not load the skills folder it was given.").arg(aName);
			case core::launch_test_check::restrictions: return QObject::tr("%1 started and was stopped by the check made at every start.").arg(aName);
			case core::launch_test_check::instructions: return QObject::tr("%1 answered without following the instructions as they were sent.").arg(aName);
			case core::launch_test_check::question:     return QObject::tr("%1's answer did not hold the whole question.").arg(aName);
			}
			return { };
		}

		/// RFC-BPR-0134 ([[BPR-2495]]). The Restrictions check fact by fact,
		/// in the order the check at start reads them: each before the one
		/// that refused passed, that one failed, the rest not reached.
		[[nodiscard]] auto restriction_facts(const core::launch_test_row& aRow, const core::launch_test_observation& aObserved) -> QStringList
		{
			constexpr auto facts = std::array{ core::antigravity_start_refusal::folder_not_used, core::antigravity_start_refusal::settings_not_loaded,
											   core::antigravity_start_refusal::agent_not_loaded, core::antigravity_start_refusal::auto_mode };
			const auto     mark  = aRow.Marks.at(static_cast<std::size_t>(core::launch_test_check::restrictions));
			auto           lines = QStringList{ };
			auto           after = false;
			for (const auto fact : facts) {
				const auto words  = fact == core::antigravity_start_refusal::folder_not_used ? QObject::tr("Used BetterPullReview's settings folder")
					: fact == core::antigravity_start_refusal::settings_not_loaded           ? QObject::tr("Loaded BetterPullReview's settings")
					: fact == core::antigravity_start_refusal::agent_not_loaded              ? QObject::tr("Loaded BetterPullReview's review agent")
																							 : QObject::tr("Started in a mode that asks before it acts");
				const auto failed = mark == core::launch_test_mark::failed && aObserved.StartRefusal == fact;
				const auto glyph  = mark == core::launch_test_mark::passed ? QStringLiteral("✓")
					: failed                                               ? QStringLiteral("✕")
					: mark == core::launch_test_mark::failed && !after     ? QStringLiteral("✓")
																		   : QStringLiteral("–");
				after             = after || failed;
				lines << glyph + QLatin1Char{ ' ' } + words;
			}
			return lines;
		}

		/// [[BPR-2303]]. Why a chosen or typed app runs nothing, and what to do.
		[[nodiscard]] auto bundle_words(const core::app_bundle_refusal aRefusal, const QString& aBundle) -> QString
		{
			const auto bundle = aBundle.endsWith(QLatin1Char{ '/' }) ? aBundle.chopped(1) : aBundle;
			const auto name   = QFileInfo{ bundle }.fileName();
			switch (aRefusal) {
			case core::app_bundle_refusal::no_programs_folder:    return QObject::tr("%1 has no Contents/MacOS folder, so it has no program to run. Choose the program itself.").arg(name);
			case core::app_bundle_refusal::named_program_missing: return QObject::tr("%1 names a main program that isn't in its Contents/MacOS folder. Choose the program inside the app instead.").arg(name);
			case core::app_bundle_refusal::no_program:            return QObject::tr("%1 has no program in its Contents/MacOS folder. Choose the program inside the app instead.").arg(name);
			case core::app_bundle_refusal::several_programs:      return QObject::tr("%1 has more than one program in its Contents/MacOS folder and doesn't name its main one. Choose the one to run inside the app.").arg(name);
			}
			return { };
		}

		[[nodiscard]] auto platform_choose(QWidget* aParent, const QString& aTitle, const QString& aStart) -> QString
		{
#if defined(Q_OS_MACOS)
			return detail::choose_program_mac(aParent, aTitle, aStart);
#else
			return QFileDialog::getOpenFileName(aParent, aTitle, aStart);
#endif
		}

		/// [[BPR-2565]] (owner, 2026-12-10). The caution beside Check tools'
		/// warning: the platforms' warning triangle in the attention amber,
		/// one text line tall, so the words read as a warning about the field
		/// and not as one more line of explanation. The words carry it for a
		/// screen reader; the mark is not a stop.
		class caution_mark final : public QWidget
		{
		public:
			explicit caution_mark(QWidget* const aParent)
				: QWidget{ aParent }
			{
				const auto side = QFontMetrics{ font() }.height();
				setFixedSize(side, side);
				setFocusPolicy(Qt::NoFocus);
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto       painter = QPainter{ this };
				const auto ground  = palette().color(QPalette::Window);
				const auto inset   = static_cast<qreal>(height()) / 8.0;
				painter.setRenderHint(QPainter::Antialiasing);
				paint_conversation_glyph(painter, QRectF{ rect() }.adjusted(inset, inset, -inset, -inset), conversation_glyph::warning, detail::tag_ink(palette(), detail::tag_tone::caution, ground));
			}
		};

		/// A quieter line under a row: what a setting then means.
		/// What a mark on Launch Options and in the test says, in the tones
		/// the chosen mockups drew it in: passed green, failed red, and a
		/// value the host makes at launch in violet. Each reads at 4.5:1 or
		/// better on its variant's window.
		enum class mark_tone : std::uint8_t {
			passed,
			failed,
			host_value,
		};

		[[nodiscard]] auto is_dark(const QWidget& aWidget) -> bool { return aWidget.palette().color(QPalette::Window).lightness() < 128; }

		[[nodiscard]] auto tone_color(const QWidget& aWidget, const mark_tone aTone) -> QColor
		{
			const auto dark = is_dark(aWidget);
			switch (aTone) {
			case mark_tone::passed:     return dark ? QColor{ 0x30, 0xD1, 0x58 } : QColor{ 0x1A, 0x7F, 0x37 };
			case mark_tone::failed:     return dark ? QColor{ 0xFF, 0x6B, 0x61 } : QColor{ 0xC4, 0x16, 0x1C };
			case mark_tone::host_value: return dark ? QColor{ 0xB8, 0xA2, 0xFF } : QColor{ 0x6E, 0x3F, 0xC9 };
			}
			return aWidget.palette().color(QPalette::WindowText);
		}

		/// \p aColor laid over the window at a strength that tints a row.
		[[nodiscard]] auto wash(const QWidget& aWidget, QColor aColor) -> QColor
		{
			aColor.setAlphaF(is_dark(aWidget) ? 0.16F : 0.10F);
			return aColor;
		}

		void set_text_color(QLabel& aLabel, const QColor& aColor)
		{
			auto palette = aLabel.palette();
			palette.setColor(QPalette::WindowText, aColor);
			aLabel.setPalette(palette);
			aLabel.setForegroundRole(QPalette::WindowText);
		}

		[[nodiscard]] auto meaning_label(const QString& aText, const QString& aObjectName, QWidget* aParent) -> QLabel*
		{
			auto* const label = new QLabel{ aText, aParent };
			label->setObjectName(aObjectName);
			label->setWordWrap(true);
			label->setForegroundRole(QPalette::PlaceholderText);
			return label;
		}

		/// \brief One row of the Settings pages' language: the setting's name,
		/// an info glyph carrying its consequence, and the control at the
		/// trailing edge, under a hairline when it follows another row.
		auto add_row(QVBoxLayout& aRows, QWidget* aParent, const QString& aObjectName, const QString& aLabel, const QString& aConsequence, QWidget* aControl) -> QWidget*
		{
			auto* const frame = new QWidget{ aParent };
			frame->setObjectName(aObjectName);
			frame->setMinimumHeight(row_height);
			auto* const line = new QHBoxLayout{ frame };
			line->setContentsMargins(0, 0, 0, 0);
			line->setSpacing(glyph_gap);
			auto* const label = new QLabel{ aLabel, frame };
			label->setObjectName(aObjectName + QStringLiteral("Name"));
			auto* const glyph = new info_glyph{ aConsequence, frame };
			glyph->setObjectName(aObjectName + QStringLiteral("Glyph"));
			glyph->setAccessibleName(QObject::tr("About %1").arg(aLabel.toLower()));
			line->addWidget(label, 0, Qt::AlignVCenter);
			line->addWidget(glyph, 0, Qt::AlignVCenter);
			line->addStretch(1);
			if (aControl != nullptr) {
				aControl->setParent(frame);
				if (aControl->accessibleName().isEmpty()) {
					aControl->setAccessibleName(aLabel);
				}
				aControl->setAccessibleDescription(aConsequence);
				aControl->setToolTip(aConsequence);
				line->addWidget(aControl, 0, Qt::AlignVCenter);
			}
			if (aRows.count() > 0) {
				aRows.addWidget(detail::make_settings_hairline(aParent));
			}
			aRows.addWidget(frame);
			return frame;
		}

		/// A switch: the Settings pages' captionless check box.
		[[nodiscard]] auto make_switch(const QString& aObjectName, QWidget* aParent) -> QCheckBox*
		{
			auto* const box = new QCheckBox{ aParent };
			box->setObjectName(aObjectName);
			return box;
		}

		/// A small heading over a column's group of settings.
		[[nodiscard]] auto column_heading(const QString& aText, QWidget* aParent) -> QLabel*
		{
			auto* const label = new QLabel{ aText, aParent };
			auto        bold  = label->font();
			bold.setWeight(QFont::DemiBold);
			label->setFont(bold);
			return label;
		}

		/// How many things \p aEntry's command line says that its Standard
		/// does not.
		[[nodiscard]] auto change_count(const core::agent_entry& aEntry) -> int
		{
			auto count = 0;
			if (aEntry.Launch) {
				const auto& launch = *aEntry.Launch;
				count += launch.Order.empty() ? 0 : 1;
				for (const bool set : { launch.Folders.has_value(), launch.WorkFolder.has_value(), launch.Rules.has_value(), launch.LongPrint.has_value(), launch.WritingSettings.has_value() }) {
					count += set ? 1 : 0;
				}
				count += static_cast<int>(launch.Yours.size());
			}
			count += aEntry.Instructions == core::agent_instruction_delivery::message ? 1 : 0;
			count += aEntry.Skills == core::skill_delivery::copy ? 1 : 0;
			return count;
		}

		[[nodiscard]] auto changes_words(const int aCount) -> QString
		{
			return aCount == 0 ? QString{ } : aCount == 1 ? QObject::tr("1 change")
														  : QObject::tr("%1 changes").arg(aCount);
		}
	} // namespace

	segmented_choice::segmented_choice(QWidget* aParent)
		: QWidget{ aParent }
		, Group{ new QButtonGroup{ this } }
	{
		auto* const row = new QHBoxLayout{ this };
		row->setContentsMargins(0, 0, 0, 0);
		row->setSpacing(0);
		Group->setExclusive(true);
		connect(Group, &QButtonGroup::idToggled, this, [this](int, const bool aOn) {
			if (aOn && Change) {
				Change();
			}
		});
	}

	void segmented_choice::add_option(const QString& aText, const int aValue, const QString& aSuffix)
	{
		auto* const option = new counts_mode_button{ this };
		option->setText(aText);
		option->setObjectName(objectName() + aSuffix);
		option->setCheckable(true);
		option->setAutoRaise(true);
		option->setFocusPolicy(Qt::StrongFocus);
		option->setAccessibleName(aText);
		Group->addButton(option, aValue);
		layout()->addWidget(option);
		if (Group->checkedButton() == nullptr) {
			const QSignalBlocker quiet{ Group };
			option->setChecked(true);
		}
	}

	void segmented_choice::clear()
	{
		for (auto* const option : Group->buttons()) {
			Group->removeButton(option);
			delete option;
		}
	}

	void segmented_choice::set_value(const int aValue)
	{
		auto* option = Group->button(aValue);
		if (option == nullptr && !Group->buttons().isEmpty()) {
			option = Group->buttons().front();
		}
		if (option != nullptr && !option->isChecked()) {
			option->setChecked(true);
		}
	}

	auto segmented_choice::value() const -> int { return Group->checkedId(); }

	auto segmented_choice::count() const -> int { return static_cast<int>(Group->buttons().size()); }

	auto segmented_choice::option(const int aValue) const -> QAbstractButton* { return Group->button(aValue); }

	void segmented_choice::set_change(std::function<void()> aChange) { Change = std::move(aChange); }

	agent_entry_dialog::agent_entry_dialog(const core::agent_entry& aEntry, QWidget* aParent, agent_program_host aHost)
		: QDialog{ aParent }
		, Host{ std::move(aHost) }
		, Base{ aEntry }
		, LoadedProtocol{ aEntry.Protocol }
		, LastTest{ aEntry.LastTest }
	{
		setObjectName(QStringLiteral("agentEntryDialog"));
		setWindowTitle(aEntry.Id == 0U ? tr("Add agent") : tr("Edit agent"));
		auto* const column = new QVBoxLayout{ this };
		// The two tabs, as the Settings pages draw a choice between two.
		{
			auto* const tabs = new segmented_choice{ this };
			tabs->setObjectName(QStringLiteral("agentEntryTabs"));
			tabs->setAccessibleName(tr("Edit agent's tabs"));
			tabs->add_option(tr("Agent"), 0, QStringLiteral("Agent"));
			tabs->add_option(tr("Launch Options"), 1, QStringLiteral("Launch"));
			AgentTab  = tabs->option(0);
			LaunchTab = tabs->option(1);
			tabs->set_change([this, tabs] { show_launch_options(tabs->value() == 1); });
			auto* const centre = new QHBoxLayout{ };
			centre->addStretch(1);
			centre->addWidget(tabs);
			centre->addStretch(1);
			column->addLayout(centre);
		}
		// The tab not shown is hidden, so the dialog takes the size of the
		// one that is: a stacked widget sizes to the larger and keeps the
		// Agent tab as tall as Launch Options.
		Pages = new QWidget{ this };
		Pages->setObjectName(QStringLiteral("agentEntryPages"));
		auto* const pages = new QVBoxLayout{ Pages };
		pages->setContentsMargins(0, 0, 0, 0);
		// The arguments editor lives on Launch Options and is read by the
		// Agent tab's line, so it is made first.
		Arguments = new argument_list_editor{ this };
		Arguments->set_arguments(aEntry.Arguments);
		AgentPage = build_agent_page(aEntry);
		AgentPage->setObjectName(QStringLiteral("agentEntryAgentPage"));
		LaunchPage = build_launch_page(aEntry);
		LaunchPage->setObjectName(QStringLiteral("agentEntryLaunchPage"));
		pages->addWidget(AgentPage);
		pages->addWidget(LaunchPage);
		column->addWidget(Pages, 1);
		Problem = new QLabel{ this };
		Problem->setObjectName(QStringLiteral("agentEntryProblem"));
		Problem->setWordWrap(true);
		column->addWidget(Problem);
		Buttons = new QDialogButtonBox{ QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this };
		connect(Buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
		connect(Buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
		column->addWidget(Buttons);
		offer_efforts();
		// [[BPR-2422]]. An effort the agent reported itself (Antigravity's
		// thinking levels come only from its session) is kept as it is.
		if (!aEntry.Effort.empty() && Effort->findData(text_of(aEntry.Effort)) < 0) {
			Effort->addItem(text_of(aEntry.Effort), text_of(aEntry.Effort));
		}
		Effort->setCurrentIndex(std::max(0, Effort->findData(text_of(aEntry.Effort))));
		load_profile(core::entry_launch_profile(aEntry).value_or(core::launch_profile{ }));
		connect(Name, &QLineEdit::textChanged, this, [this] { settle(); });
		connect(Program, &QLineEdit::textChanged, this, [this] {
			read_bundle();
			settle();
		});
		// A typed or pasted app shows its program once the field is left; OK
		// takes the program either way.
		connect(Program, &QLineEdit::editingFinished, this, [this] { show_bundle_program(); });
		Arguments->set_change([this] { settle(); });
		connect(Check, &QPlainTextEdit::textChanged, this, [this] { settle(); });
		connect(Model, &QLineEdit::textChanged, this, [this] { settle(); });
		if (StrictChecks != nullptr) {
			connect(StrictChecks, &QCheckBox::toggled, this, [this] { settle(); });
		}
		if (LauncherSandbox != nullptr) {
			connect(LauncherSandbox, &QCheckBox::toggled, this, [this] { settle(); });
		}
		connect(Effort, &QComboBox::currentIndexChanged, this, [this] { settle(); });
		connect(ScratchStarts, &QCheckBox::toggled, this, [this] { settle(); });
		McpServers->set_change([this] { settle(); });
		WebSearch->set_change([this] { settle(); });
		connect(Instructions, &QComboBox::currentIndexChanged, this, [this] { settle(); });
		connect(Skills, &QComboBox::currentIndexChanged, this, [this] {
			explain_skills();
			settle();
		});
		connect(Builds, &QCheckBox::toggled, this, [this] { settle(); });
		connect(Protocol, &QComboBox::currentIndexChanged, this, [this] {
			offer_efforts();
			// RFC-BPR-0134 ([[BPR-2481]]). The profile follows the protocol
			// as the core says it may.
			auto fitted    = core::fit_entry_launch(entry());
			LoadedProtocol = fitted.Protocol;
			load_profile(core::entry_launch_profile(fitted).value_or(core::launch_profile{ }));
			settle();
		});
		read_bundle();
		show_launch_options(false);
		settle();
	}

	auto agent_entry_dialog::build_agent_page(const core::agent_entry& aEntry) -> QWidget*
	{
		auto* const page   = new QWidget{ this };
		auto* const column = new QVBoxLayout{ page };
		column->setContentsMargins(0, 0, 0, 0);
		auto* const form = new QFormLayout{ };
		Name             = new QLineEdit{ text_of(aEntry.Name), page };
		Name->setObjectName(QStringLiteral("agentEntryName"));
		Name->setPlaceholderText(tr("Work Claude"));
		form->addRow(tr("Name"), Name);
		Protocol = new QComboBox{ page };
		Protocol->setObjectName(QStringLiteral("agentEntryProtocol"));
		// RFC-BPR-0134 AC19 ([[BPR-2488]]): a custom agent may speak
		// Antigravity's ACP, held to its record and checked at each start.
		for (const auto protocol : { core::agent_protocol::claude_stream_json, core::agent_protocol::codex_app_server, core::agent_protocol::codex_jsonl_exec, core::agent_protocol::antigravity_acp,
									 core::agent_protocol::external_terminal }) {
			Protocol->addItem(protocol_words(protocol), static_cast<int>(protocol));
		}
		// [[BPR-2422]]. An entry of a protocol not yet offered for a new agent
		// (Antigravity's, from an import) keeps it when edited.
		if (Protocol->findData(static_cast<int>(aEntry.Protocol)) < 0) {
			Protocol->addItem(protocol_words(aEntry.Protocol), static_cast<int>(aEntry.Protocol));
		}
		Protocol->setCurrentIndex(Protocol->findData(static_cast<int>(aEntry.Protocol)));
		Protocol->setToolTip(tr("What the program speaks: Claude Code's stream JSON, one of Codex's two protocols, Antigravity's ACP, or plain text in and out"));
		form->addRow(tr("Speaks"), Protocol);
		auto* const programColumn = new QVBoxLayout{ };
		auto* const programRow    = new QHBoxLayout{ };
		Program                   = new QLineEdit{ text_of(aEntry.Program), page };
		Program->setObjectName(QStringLiteral("agentEntryProgram"));
		Program->setPlaceholderText(aEntry.Preset ? tr("Empty: the one found on this computer") : tr("/usr/local/bin/my-agent"));
		programRow->addWidget(Program, 1);
		auto* const browse = new quiet_push_button{ tr("Choose…"), page };
		browse->setObjectName(QStringLiteral("agentEntryChoose"));
		ChooseButton = browse;
		connect(browse, &QPushButton::clicked, this, [this] {
			const auto title  = tr("Choose the program");
			const auto chosen = Host.Choose ? Host.Choose(this, title, Program->text()) : platform_choose(this, title, Program->text());
			if (!chosen.isEmpty()) {
				Program->setText(QDir::toNativeSeparators(chosen));
				show_bundle_program();
			}
		});
		programRow->addWidget(browse);
		programColumn->addLayout(programRow);
		// RFC-BPR-0134 AC17. The entry's arguments and its launch profile's
		// name, read-only, so two agents on one launcher tell themselves
		// apart here.
		ProgramLine = meaning_label({ }, QStringLiteral("agentEntryProgramLine"), page);
		ProgramLine->setTextFormat(Qt::PlainText);
		programColumn->addWidget(ProgramLine);
		form->addRow(tr("Program"), programColumn);
		Model = new QLineEdit{ text_of(aEntry.Model), page };
		Model->setObjectName(QStringLiteral("agentEntryModel"));
		Model->setPlaceholderText(tr("Empty: the agent's own default"));
		form->addRow(tr("Model"), Model);
		Effort = new QComboBox{ page };
		Effort->setObjectName(QStringLiteral("agentEntryEffort"));
		form->addRow(tr("Effort"), Effort);
		column->addLayout(form);
		column->addSpacing(detail::settings_card_gap);
		// "In a review": what a review grants it, as Settings rows.
		auto review = detail::make_settings_card(page, tr("In a review"), QStringLiteral("agentEntryReviewCard"));
		auto rows   = new QVBoxLayout{ };
		rows->setSpacing(0);
		// [[BPR-2007]], RFC-BPR-0104 (owner, 2026-11-10: "Should start on, can
		// have that initial state be a setting in the agent settings").
		ScratchStarts = make_switch(QStringLiteral("agentEntryScratchStarts"), page);
		ScratchStarts->setChecked(aEntry.ScratchStarts);
		add_row(*rows, review.Frame, QStringLiteral("agentEntryScratchStartsRow"), tr("Scratch folder starts"),
				tr("Whether a pull request starts with the agent's scratch folder: a folder of its own, outside your repository, where it may write and run scripts. Each pull request remembers a change you make in the agent picker."),
				ScratchStarts);
		// [[BPR-2008]]. Off until turned on; what it means right under it.
		Builds = make_switch(QStringLiteral("agentEntryBuilds"), page);
		Builds->setChecked(aEntry.BuildsAndTests);
		BuildsMeaning = meaning_label(tr("In a disposable checkout of the pull request only, never in your own checkout. Each pull request asks before the first build, because building runs its code with your account's rights."),
									  QStringLiteral("agentEntryBuildsMeaning"), review.Frame);
		add_row(*rows, review.Frame, QStringLiteral("agentEntryBuildsRow"), tr("Build and run tests"), BuildsMeaning->text(), Builds);
		rows->addWidget(BuildsMeaning);
		review.Body->addLayout(rows);
		column->addWidget(review.Frame);
		column->addStretch(1);
		return page;
	}

	auto agent_entry_dialog::build_launch_page(const core::agent_entry& aEntry) -> QWidget*
	{
		auto* const page   = new QWidget{ this };
		auto* const column = new QVBoxLayout{ page };
		column->setContentsMargins(0, 0, 0, 0);
		// Command line starts from: the Standard, its count of changes and
		// the way back to it.
		{
			auto* const top = new QHBoxLayout{ };
			top->addWidget(new QLabel{ tr("Command line starts from"), page });
			StandardLabel = new QLabel{ page };
			StandardLabel->setObjectName(QStringLiteral("agentEntryStandard"));
			auto bold = StandardLabel->font();
			bold.setWeight(QFont::DemiBold);
			StandardLabel->setFont(bold);
			top->addWidget(StandardLabel);
			ChangesLabel = meaning_label({ }, QStringLiteral("agentEntryChanges"), page);
			ChangesLabel->setWordWrap(false);
			top->addWidget(ChangesLabel);
			top->addStretch(1);
			ResetButton = new quiet_push_button{ tr("Reset to Standard"), page };
			ResetButton->setObjectName(QStringLiteral("agentEntryResetLaunch"));
			ResetButton->setToolTip(tr("Puts the order, the spellings, what is sent and your arguments between parts back to the Standard. Your arguments always first, the agent's own tools and the launcher's settings stay."));
			connect(ResetButton, &QPushButton::clicked, this, [this] {
				Instructions->setCurrentIndex(0);
				Skills->setCurrentIndex(0);
				load_profile(core::launch_profile{ .Base = ShownProfile.Base });
				settle();
			});
			top->addWidget(ResetButton);
			column->addLayout(top);
		}
		auto* const columns = new QHBoxLayout{ };
		columns->setSpacing(detail::settings_card_gap * 2);
		column->addLayout(columns, 1);

		// ── Left: your arguments, then the parts in order.
		auto* const left = new QVBoxLayout{ };
		left->addWidget(column_heading(tr("Your arguments, always first"), page));
		Arguments->setParent(page);
		Arguments->setMinimumWidth(230);
		left->addWidget(Arguments);
		left->addSpacing(detail::settings_row_inset);
		left->addWidget(column_heading(tr("Then, in this order"), page));
		Order = new QListWidget{ page };
		Order->setObjectName(QStringLiteral("agentEntryOrder"));
		Order->setAccessibleName(tr("The command line's parts, in order"));
		Order->setDragDropMode(QAbstractItemView::InternalMove);
		Order->setDefaultDropAction(Qt::MoveAction);
		Order->setSelectionMode(QAbstractItemView::SingleSelection);
		Order->setToolTip(tr("Drag a part to change where it is written. Alt+Up and Alt+Down move the selected one."));
		left->addWidget(Order, 1);
		connect(Order->model(), &QAbstractItemModel::rowsMoved, this, [this] {
			if (Loading) {
				return;
			}
			// A drop that cannot be honoured does not land; the note says why.
			const auto moved = shown_profile();
			if (Order->count() > 0 && Order->item(0)->data(order_kind).toInt() == 1) {
				OrderNote->setText(tr("Your arguments between parts go after a part: Your arguments, always first, are above."));
				load_profile(ShownProfile);
			} else if (core::inspect_launch_profile(moved) == core::launch_profile_problem::pinned_part) {
				OrderNote->setText(tr("The subcommand stays first and Codex's - stays last."));
				load_profile(ShownProfile);
			} else {
				OrderNote->clear();
				ShownProfile = moved;
			}
			settle();
		});
		connect(Order, &QListWidget::currentRowChanged, this, [this] {
			show_group_editor();
			settle();
		});
		AddBetween = new quiet_push_button{ tr("Add arguments between…"), page };
		AddBetween->setObjectName(QStringLiteral("agentEntryAddBetween"));
		AddBetween->setToolTip(tr("Adds a group of your own arguments after the selected part. {workspace} and {scratch} at the end of one are the folders this run is given."));
		connect(AddBetween, &QPushButton::clicked, this, [this] {
			if (Groups.size() >= core::maximum_launch_yours_groups) {
				OrderNote->setText(tr("At most %1 groups of your arguments.").arg(core::maximum_launch_yours_groups));
				return;
			}
			auto row = std::max(Order->currentRow(), 0);
			if (Order->count() > 0 && core::launch_part_pinned(LoadedProtocol, static_cast<core::launch_part>(Order->item(row)->data(order_value).toInt())) == core::launch_pin::last) {
				row = std::max(row - 1, 0);
			}
			Groups.emplace_back();
			auto* const item = new QListWidgetItem{ tr("Your arguments: (none yet)") };
			item->setData(order_kind, 1);
			item->setData(order_value, static_cast<int>(Groups.size() - 1U));
			{
				const auto loading = std::exchange(Loading, true);
				Order->insertItem(row + 1, item);
				Loading = loading;
			}
			Order->setCurrentItem(item);
			YoursEditor->add_row();
		});
		left->addWidget(AddBetween);
		YoursEditor = new argument_list_editor{ page };
		YoursEditor->setObjectName(QStringLiteral("agentEntryYours"));
		YoursEditor->set_change([this] {
			const auto* const item = Order->currentItem();
			if (Loading || item == nullptr || item->data(order_kind).toInt() != 1) {
				return;
			}
			const auto index = static_cast<std::size_t>(item->data(order_value).toInt());
			if (index < Groups.size()) {
				Groups[index] = YoursEditor->arguments();
				auto words    = QStringList{ };
				for (const auto& argument : Groups[index]) {
					words << text_of(argument);
				}
				Order->currentItem()->setText(tr("Your arguments: %1").arg(words.isEmpty() ? tr("(none yet)") : words.join(QLatin1Char{ ' ' })));
			}
			settle();
		});
		left->addWidget(YoursEditor);
		RemoveGroup = new quiet_push_button{ tr("Remove these arguments"), page };
		RemoveGroup->setObjectName(QStringLiteral("agentEntryRemoveGroup"));
		connect(RemoveGroup, &QPushButton::clicked, this, [this] {
			auto* const item = Order->currentItem();
			if (item == nullptr || item->data(order_kind).toInt() != 1) {
				return;
			}
			Groups[static_cast<std::size_t>(item->data(order_value).toInt())].clear();
			{
				const auto loading = std::exchange(Loading, true);
				delete Order->takeItem(Order->row(item));
				Loading = loading;
			}
			show_group_editor();
			settle();
		});
		left->addWidget(RemoveGroup);
		OrderNote = meaning_label({ }, QStringLiteral("agentEntryOrderNote"), page);
		left->addWidget(OrderNote);
		columns->addLayout(left, 3);

		// ── Middle: how options are written, what is sent, then the
		// settings that are on this tab and not in a launch file.
		auto* const middleHost = new QWidget{ page };
		auto* const middle     = new QVBoxLayout{ middleHost };
		middle->setContentsMargins(0, 0, 0, 0);
		middle->setSpacing(detail::settings_card_gap);
		{
			auto forms = detail::make_settings_card(page, tr("How options are written"), QStringLiteral("agentEntryFormsCard"));
			FormsCard  = forms.Frame;
			auto rows  = new QVBoxLayout{ };
			rows->setSpacing(0);
			Folders = new segmented_choice{ page };
			Folders->setObjectName(QStringLiteral("agentEntryFolders"));
			Folders->add_option(QStringLiteral("--add-dir=PATH"), static_cast<int>(core::launch_value_form::joined), QStringLiteral("Joined"));
			Folders->add_option(QStringLiteral("--add-dir PATH"), static_cast<int>(core::launch_value_form::separate), QStringLiteral("Separate"));
			FoldersRow = add_row(*rows, forms.Frame, QStringLiteral("agentEntryFoldersRow"), tr("Folders"),
								 tr("How the scratch and skills folders are written. A launcher was seen to start Claude in a folder written as two arguments ([BPR-2467])."), Folders);
			Rules      = new segmented_choice{ page };
			Rules->setObjectName(QStringLiteral("agentEntryRules"));
			Rules->add_option(tr("One per argument"), static_cast<int>(core::launch_list_form::one_per_argument), QStringLiteral("Each"));
			Rules->add_option(tr("Joined by commas"), static_cast<int>(core::launch_list_form::commas), QStringLiteral("Commas"));
			RulesRow      = add_row(*rows, forms.Frame, QStringLiteral("agentEntryRulesRow"), tr("Lists of rules"),
									tr("How the allow and deny lists are written after their option. What they say is the grant's and Web search's, never this setting's."), Rules);
			PrintSpelling = new segmented_choice{ page };
			PrintSpelling->setObjectName(QStringLiteral("agentEntryPrint"));
			PrintSpelling->add_option(QStringLiteral("-p"), 0, QStringLiteral("Short"));
			PrintSpelling->add_option(QStringLiteral("--print"), 1, QStringLiteral("Long"));
			PrintRow   = add_row(*rows, forms.Frame, QStringLiteral("agentEntryPrintRow"), tr("Print mode"), tr("How print mode is written. It is always written."), PrintSpelling);
			WorkFolder = new segmented_choice{ page };
			WorkFolder->setObjectName(QStringLiteral("agentEntryWorkFolder"));
			WorkFolder->add_option(QStringLiteral("--cd PATH"), static_cast<int>(core::launch_value_form::separate), QStringLiteral("Separate"));
			WorkFolder->add_option(QStringLiteral("--cd=PATH"), static_cast<int>(core::launch_value_form::joined), QStringLiteral("Joined"));
			WorkFolderRow = add_row(*rows, forms.Frame, QStringLiteral("agentEntryWorkFolderRow"), tr("Work folder"), tr("How Codex is told the folder it works in, which a launcher must pass on ([BPR-2441])."), WorkFolder);
			FormsNone     = meaning_label(tr("This agent's options have one spelling each."), QStringLiteral("agentEntryFormsNone"), forms.Frame);
			rows->addWidget(FormsNone);
			for (auto* const choice : { Folders, Rules, PrintSpelling, WorkFolder }) {
				choice->set_change([this] {
					if (!Loading) {
						ShownProfile = shown_profile();
						settle();
					}
				});
			}
			forms.Body->addLayout(rows);
			middle->addWidget(forms.Frame);
		}
		{
			auto sent = detail::make_settings_card(page, tr("What is sent"), QStringLiteral("agentEntrySentCard"));
			auto rows = new QVBoxLayout{ };
			rows->setSpacing(0);
			// [[BPR-2140]], RFC-BPR-0107. The fallback for a wrapper that drops
			// the system prompt.
			Instructions = new QComboBox{ page };
			Instructions->setObjectName(QStringLiteral("agentEntryInstructions"));
			Instructions->addItem(tr("System prompt"), static_cast<int>(core::agent_instruction_delivery::system_prompt));
			Instructions->addItem(tr("In the message"), static_cast<int>(core::agent_instruction_delivery::message));
			Instructions->setCurrentIndex(aEntry.Instructions == core::agent_instruction_delivery::message ? 1 : 0);
			add_row(*rows, sent.Frame, QStringLiteral("agentEntryInstructionsRow"), tr("Instructions"), tr("Where a built-in prompt's instructions go. Choose In the message if this agent's launcher ignores the system prompt."),
					Instructions);
			// [[BPR-2463]] (owner, 2026-12-01). Load natively by default; copying
			// is the fallback for a launcher that drops the skills folder.
			Skills = new QComboBox{ page };
			Skills->setObjectName(QStringLiteral("agentEntrySkills"));
			Skills->addItem(tr("Load natively"), static_cast<int>(core::skill_delivery::native));
			Skills->addItem(tr("Copy into the request (deprecated)"), static_cast<int>(core::skill_delivery::copy));
			Skills->setCurrentIndex(aEntry.Skills == core::skill_delivery::copy ? 1 : 0);
			add_row(*rows, sent.Frame, QStringLiteral("agentEntrySkillsRow"), tr("Skills"), tr("How a skill a prompt names reaches this agent."), Skills);
			SkillsMeaning = meaning_label({ }, QStringLiteral("agentEntrySkillsMeaning"), sent.Frame);
			rows->addWidget(SkillsMeaning);
			// RFC-BPR-0134 AC05. The one hardening part, a custom Claude
			// agent's to leave out.
			WritingSettings = new QComboBox{ page };
			WritingSettings->setObjectName(QStringLiteral("agentEntryWritingSettings"));
			WritingSettings->addItem(tr("Sent"), true);
			WritingSettings->addItem(tr("Not sent"), false);
			WritingSettingsRow     = add_row(*rows, sent.Frame, QStringLiteral("agentEntryWritingSettingsRow"), tr("Writing settings"),
											 tr("BetterPullReview's own settings on a writing or drafting run: hooks, auto-memory and Claude's built-in plugins off. A launcher's own settings, which can carry its sign-in, are replaced by them ([BPR-2259])."),
											 WritingSettings);
			WritingSettingsMeaning = meaning_label(tr("Hooks, auto-memory and Claude's built-in plugins are then whatever the launcher sets."), QStringLiteral("agentEntryWritingSettingsMeaning"), sent.Frame);
			rows->addWidget(WritingSettingsMeaning);
			connect(WritingSettings, &QComboBox::currentIndexChanged, this, [this] {
				if (!Loading) {
					ShownProfile = shown_profile();
					settle();
				}
			});
			sent.Body->addLayout(rows);
			middle->addWidget(sent.Frame);
		}
		{
			// The rule: what is under it is on this tab and not in the profile.
			auto* const rule = new QHBoxLayout{ };
			rule->addWidget(detail::make_settings_hairline(page), 1);
			auto* const words = meaning_label(tr("Not in a shared launch file"), QStringLiteral("agentEntryNotShared"), page);
			words->setWordWrap(false);
			rule->addWidget(words);
			auto* const glyph = new info_glyph{ tr("Importing or applying a launch file never changes these."), page };
			glyph->setObjectName(QStringLiteral("agentEntryNotSharedGlyph"));
			glyph->setAccessibleName(tr("About settings not in a shared launch file"));
			rule->addWidget(glyph);
			rule->addWidget(detail::make_settings_hairline(page), 1);
			middle->addLayout(rule);
		}
		{
			auto tools = detail::make_settings_card(page, tr("The agent's own tools"), QStringLiteral("agentEntryToolsCard"));
			auto rows  = new QVBoxLayout{ };
			rows->setSpacing(0);
			// [[BPR-2139]], RFC-BPR-0104 (owner, 2026-11-12: "default MCPs to off").
			McpServers = new segmented_choice{ page };
			McpServers->setObjectName(QStringLiteral("agentEntryMcpServers"));
			McpServers->add_option(tr("Off"), static_cast<int>(core::agent_mcp_servers::off), QStringLiteral("Off"));
			McpServers->add_option(tr("Agent's own"), static_cast<int>(core::agent_mcp_servers::own), QStringLiteral("Own"));
			McpServers->set_value(static_cast<int>(aEntry.McpServers));
			add_row(*rows, tools.Frame, QStringLiteral("agentEntryMcpServersRow"), tr("MCP servers"),
					tr("Off: the agent starts with no MCP servers. Agent's own: the servers its own configuration names load in conversations; a pull request's servers never do, and one-off runs such as Enhance keep them off."),
					McpServers);
			// [[BPR-2438]], RFC-BPR-0132. Only the values the protocol offers.
			WebSearch = new segmented_choice{ page };
			WebSearch->setObjectName(QStringLiteral("agentEntryWebSearch"));
			add_row(*rows, tools.Frame, QStringLiteral("agentEntryWebSearchRow"), tr("Web search"),
					tr("Off: no web search or page fetch. Search only: web search is on while page fetch stays off (Antigravity CLI requires a search qualification record). Agent's own: the agent's own settings decide. Read-only, Enhance and one-off runs keep web search off under every setting."),
					WebSearch);
			// RFC-BPR-0143 ([[BPR-2565]]). Names from the agent's own MCP
			// configuration, and only names; the line under them says what
			// naming one means, or why this agent has no such setting.
			CheckTools = new QLineEdit{ page };
			CheckTools->setObjectName(QStringLiteral("agentEntryCheckTools"));
			CheckTools->setPlaceholderText(tr("None, such as teamcity/get_build_log"));
			CheckTools->setMinimumWidth(260);
			CheckTools->setClearButtonEnabled(true);
			auto named = QStringList{ };
			for (const auto& name : aEntry.CheckTools) {
				named << text_of(name);
			}
			CheckTools->setText(named.join(QStringLiteral(", ")));
			add_row(*rows, tools.Frame, QStringLiteral("agentEntryCheckToolsRow"), tr("Check tools"),
					tr("Servers, or server/tool for a single tool, from the agent's own MCP configuration. Ask why it failed runs with exactly these, and with none when this is empty. "
					   "BetterPullReview stores only the names. MCP servers above doesn't change them."),
					CheckTools);
			// [[BPR-2565]] (owner, 2026-12-10: "reads like slop"). Two short
			// sentences behind a caution mark, in the body's ink: what a named
			// tool can do, and that what it returns is not trusted.
			auto* const note = new QHBoxLayout{ };
			note->setContentsMargins(0, 2, 0, 8);
			note->setSpacing(6);
			CheckToolsCaution = new caution_mark{ tools.Frame };
			CheckToolsCaution->setObjectName(QStringLiteral("agentEntryCheckToolsCaution"));
			note->addWidget(CheckToolsCaution, 0, Qt::AlignTop);
			CheckToolsMeaning = meaning_label(QString{ }, QStringLiteral("agentEntryCheckToolsMeaning"), tools.Frame);
			note->addWidget(CheckToolsMeaning, 1);
			rows->addLayout(note);
			connect(CheckTools, &QLineEdit::textChanged, this, [this] {
				if (!Loading) {
					settle();
				}
			});
			tools.Body->addLayout(rows);
			middle->addWidget(tools.Frame);
		}
		{
			auto launcher = detail::make_settings_card(page, tr("The launcher itself"), QStringLiteral("agentEntryLauncherCard"));
			LauncherCard  = launcher.Frame;
			auto rows     = new QVBoxLayout{ };
			rows->setSpacing(0);
			// Owner decision 2026-10-23: a custom agent's own check, optional.
			Check = new QPlainTextEdit{ page };
			Check->setObjectName(QStringLiteral("agentEntryCheck"));
			Check->setPlaceholderText(tr("Optional, one per line, such as --version"));
			Check->setMaximumHeight(52);
			Check->setMinimumWidth(180);
			Check->setTabChangesFocus(true);
			auto check = QStringList{ };
			for (const auto& argument : aEntry.CheckArguments) {
				check << text_of(argument);
			}
			Check->setPlainText(check.join(QLatin1Char{ '\n' }));
			Check->setEnabled(!aEntry.Preset);
			CheckRow = add_row(*rows, launcher.Frame, QStringLiteral("agentEntryCheckRow"), tr("Setup check"),
							   tr("Setup runs the program with these arguments, and it must exit 0. Empty: setup checks only that the program can start."), Check);
			// [[BPR-1918]]. A custom agent's opt-out, with what it means right
			// under it; a popular agent keeps strict checks and shows none.
			if (!aEntry.Preset) {
				StrictChecks = make_switch(QStringLiteral("agentEntryStrictChecks"), page);
				StrictChecks->setChecked(aEntry.StrictRunChecks);
				auto* const meaning = meaning_label(tr("Stops a tour run when the agent loads or uses a tool it wasn't given. Turn off only for repositories you trust: the app then reports what the agent did instead of stopping it."),
													QStringLiteral("agentEntryStrictChecksMeaning"), launcher.Frame);
				add_row(*rows, launcher.Frame, QStringLiteral("agentEntryStrictChecksRow"), tr("Strict run checks"), meaning->text(), StrictChecks);
				rows->addWidget(meaning);
				// [[BPR-2307]] (owner, 2026-11-19). A custom Codex agent may
				// turn Codex's own sandbox off and rely on its launcher's.
				LauncherSandbox = make_switch(QStringLiteral("agentEntryLauncherSandbox"), page);
				LauncherSandbox->setChecked(aEntry.RelyOnLauncherSandbox);
				LauncherSandboxMeaning = meaning_label(tr("For a launcher that runs Codex in its own sandbox, where Codex's sandbox makes every write fail. Codex's sandbox is then off whenever the agent may write, "
														  "so the scratch folder and build limits are enforced only by the launcher. Read-only runs stay read-only."),
													   QStringLiteral("agentEntryLauncherSandboxMeaning"), launcher.Frame);
				LauncherSandboxRow     = add_row(*rows, launcher.Frame, QStringLiteral("agentEntryLauncherSandboxRow"), tr("Rely on the launcher's sandbox"), LauncherSandboxMeaning->text(), LauncherSandbox);
				rows->addWidget(LauncherSandboxMeaning);
			}
			launcher.Body->addLayout(rows);
			middle->addWidget(launcher.Frame);
			LauncherCard->setVisible(!aEntry.Preset);
		}
		middle->addStretch(1);
		// The cards scroll rather than crowd when the window is short.
		auto* const scroll = new QScrollArea{ page };
		scroll->setObjectName(QStringLiteral("agentEntryLaunchSettings"));
		scroll->setFrameShape(QFrame::NoFrame);
		scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		scroll->setWidgetResizable(true);
		scroll->setWidget(middleHost);
		scroll->setMinimumWidth(middleHost->sizeHint().width());
		columns->addWidget(scroll, 4);

		// ── Right: the live argument list, its verdict, and the test.
		auto* const right = new QVBoxLayout{ };
		{
			auto* const shown = new QHBoxLayout{ };
			shown->addWidget(new QLabel{ tr("Shown for"), page });
			ShownFor = new QComboBox{ page };
			ShownFor->setObjectName(QStringLiteral("agentEntryShownFor"));
			ShownFor->setAccessibleName(tr("The kind of run the command line is shown for"));
			shown->addWidget(ShownFor, 1);
			right->addLayout(shown);
			connect(ShownFor, &QComboBox::currentIndexChanged, this, [this] {
				if (!Loading) {
					settle();
				}
			});
		}
		ArgumentList = new QTreeWidget{ page };
		ArgumentList->setObjectName(QStringLiteral("agentEntryArgumentList"));
		ArgumentList->setAccessibleName(tr("The command line, one argument per line"));
		// The change bar, the line number, the argument, what it is.
		ArgumentList->setColumnCount(4);
		ArgumentList->setAlternatingRowColors(true);
		ArgumentList->setIndentation(0);
		ArgumentList->setHeaderHidden(true);
		ArgumentList->setRootIsDecorated(false);
		ArgumentList->setUniformRowHeights(true);
		ArgumentList->setSelectionMode(QAbstractItemView::MultiSelection);
		ArgumentList->setFocusPolicy(Qt::StrongFocus);
		ArgumentList->setMinimumWidth(420);
		// The argument takes the room left after its label, so the labels
		// stay in view at the right; a long argument is elided and whole in
		// its tooltip.
		ArgumentList->setTextElideMode(Qt::ElideMiddle);
		ArgumentList->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		ArgumentList->header()->setStretchLastSection(false);
		ArgumentList->header()->setMinimumSectionSize(4);
		ArgumentList->header()->setSectionResizeMode(0, QHeaderView::Fixed);
		ArgumentList->header()->resizeSection(0, 6);
		ArgumentList->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
		ArgumentList->header()->setSectionResizeMode(2, QHeaderView::Stretch);
		ArgumentList->header()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
		right->addWidget(ArgumentList, 1);
		Verdict = new QLabel{ page };
		Verdict->setObjectName(QStringLiteral("agentEntryVerdict"));
		Verdict->setWordWrap(true);
		Verdict->setTextFormat(Qt::PlainText);
		right->addWidget(Verdict);
		Standing = meaning_label({ }, QStringLiteral("agentEntryStanding"), page);
		right->addWidget(Standing);
		Tested = meaning_label({ }, QStringLiteral("agentEntryTested"), page);
		right->addWidget(Tested);
		{
			auto* const test = new QHBoxLayout{ };
			TestButton       = new quiet_push_button{ tr("Test this agent"), page };
			TestButton->setObjectName(QStringLiteral("agentEntryTest"));
			TestButton->setAutoDefault(false);
			connect(TestButton, &QPushButton::clicked, this, [this] { start_test(); });
			test->addWidget(TestButton);
			test->addStretch(1);
			right->addLayout(test);
			TestCost = meaning_label({ }, QStringLiteral("agentEntryTestCost"), page);
			right->addWidget(TestCost);
		}
		columns->addLayout(right, 5);
		return page;
	}

	void agent_entry_dialog::show_launch_options(const bool aLaunch)
	{
		if (Pages == nullptr) {
			return;
		}
		// Each tab takes its own size, as a macOS settings window does
		// between panes: the Agent tab stays as small as it was.
		AgentPage->setVisible(!aLaunch);
		LaunchPage->setVisible(aLaunch);
		if (auto* const tab = aLaunch ? LaunchTab : AgentTab; tab != nullptr && !tab->isChecked()) {
			tab->setChecked(true);
		}
		if (isVisible()) {
			setMinimumSize(0, 0);
			adjustSize();
		}
	}

	void agent_entry_dialog::fill_order(const std::vector<core::launch_part>& aOrder, const std::vector<core::launch_yours>& aYours)
	{
		const auto loading = std::exchange(Loading, true);
		Order->clear();
		Groups.clear();
		const auto addGroups = [this, &aYours](const core::launch_part aAfter) {
			for (const auto& group : aYours) {
				if (group.After != aAfter) {
					continue;
				}
				Groups.push_back(group.Arguments);
				auto words = QStringList{ };
				for (const auto& argument : group.Arguments) {
					words << text_of(argument);
				}
				auto* const item = new QListWidgetItem{ tr("Your arguments: %1").arg(words.join(QLatin1Char{ ' ' })), Order };
				item->setData(order_kind, 1);
				item->setData(order_value, static_cast<int>(Groups.size() - 1U));
			}
		};
		for (const auto part : aOrder) {
			const auto  pinned = core::launch_part_pinned(LoadedProtocol, part) != core::launch_pin::none;
			auto* const item   = new QListWidgetItem{ pinned ? QStringLiteral("·  %1   %2").arg(part_words(part), tr("always here")) : QStringLiteral("⠿  %1").arg(part_words(part)), Order };
			item->setData(order_kind, 0);
			item->setData(order_value, static_cast<int>(part));
			if (pinned) {
				item->setFlags(item->flags() & ~Qt::ItemIsDragEnabled);
			}
			addGroups(part);
		}
		Loading = loading;
	}

	void agent_entry_dialog::load_profile(const core::launch_profile& aProfile)
	{
		const auto loading = std::exchange(Loading, true);
		auto       profile = aProfile;
		const auto custom  = !Base.Preset.has_value() || static_cast<core::agent_protocol>(Protocol->currentData().toInt()) != Base.Protocol;
		if (const auto standard = core::standard_for(LoadedProtocol, custom); standard && core::protocol_of(profile.Base) != LoadedProtocol) {
			profile = core::standard_launch_profile(*standard);
		}
		ShownProfile = profile;
		fill_order(core::launch_catalogue(LoadedProtocol).empty() ? std::vector<core::launch_part>{ } : core::resolved_launch_order(profile), profile.Yours);
		const auto claude = LoadedProtocol == core::agent_protocol::claude_stream_json;
		const auto codex  = LoadedProtocol == core::agent_protocol::codex_jsonl_exec;
		Folders->set_value(static_cast<int>(profile.Folders.value_or(core::launch_value_form::joined)));
		Rules->set_value(static_cast<int>(profile.Rules.value_or(core::launch_list_form::one_per_argument)));
		PrintSpelling->set_value(profile.LongPrint.value_or(false) ? 1 : 0);
		WorkFolder->set_value(static_cast<int>(profile.WorkFolder.value_or(core::launch_value_form::separate)));
		WritingSettings->setCurrentIndex(core::sends_writing_settings(profile) ? 0 : 1);
		FoldersRow->setVisible(claude);
		RulesRow->setVisible(claude);
		PrintRow->setVisible(claude);
		WorkFolderRow->setVisible(codex);
		FormsNone->setVisible(!claude && !codex);
		WritingSettingsRow->setVisible(claude && profile.Base == core::launch_standard::claude_launcher);
		Loading = loading;
		show_group_editor();
	}

	auto agent_entry_dialog::shown_profile() const -> core::launch_profile
	{
		auto profile = core::launch_profile{ .Base = ShownProfile.Base, .BaseRevision = ShownProfile.BaseRevision };
		auto after   = std::optional<core::launch_part>{ };
		for (auto row = 0; row < Order->count(); ++row) {
			const auto* const item = Order->item(row);
			if (item->data(order_kind).toInt() == 0) {
				after = static_cast<core::launch_part>(item->data(order_value).toInt());
				profile.Order.push_back(*after);
				continue;
			}
			const auto index = static_cast<std::size_t>(item->data(order_value).toInt());
			if (after && index < Groups.size() && !Groups[index].empty()) {
				profile.Yours.push_back({ .After = *after, .Arguments = Groups[index] });
			}
		}
		if (FoldersRow->isVisibleTo(this) || LoadedProtocol == core::agent_protocol::claude_stream_json) {
			profile.Folders   = static_cast<core::launch_value_form>(Folders->value());
			profile.Rules     = static_cast<core::launch_list_form>(Rules->value());
			profile.LongPrint = PrintSpelling->value() == 1;
		}
		if (LoadedProtocol == core::agent_protocol::codex_jsonl_exec) {
			profile.WorkFolder = static_cast<core::launch_value_form>(WorkFolder->value());
		}
		if (profile.Base == core::launch_standard::claude_launcher) {
			profile.WritingSettings = WritingSettings->currentData().toBool();
		}
		return core::launch_profile_differences(std::move(profile));
	}

	void agent_entry_dialog::show_group_editor()
	{
		const auto* const item  = Order->currentItem();
		const auto        group = item != nullptr && item->data(order_kind).toInt() == 1;
		YoursEditor->setVisible(group);
		RemoveGroup->setVisible(group);
		if (group) {
			const auto loading = std::exchange(Loading, true);
			const auto index   = static_cast<std::size_t>(item->data(order_value).toInt());
			YoursEditor->set_arguments(index < Groups.size() ? Groups[index] : std::vector<std::string>{ });
			Loading = loading;
		}
		AddBetween->setEnabled(!core::launch_catalogue(LoadedProtocol).empty() && Groups.size() < core::maximum_launch_yours_groups);
	}

	auto agent_entry_dialog::move_order_row(const int aRow, const int aDelta) -> bool
	{
		const auto target = aRow + aDelta;
		if (aRow < 0 || aRow >= Order->count() || target < 0 || target >= Order->count()) {
			return false;
		}
		const auto before = Order->count();
		Order->model()->moveRow({ }, aRow, { }, aDelta > 0 ? target + 1 : target);
		static_cast<void>(before);
		return OrderNote->text().isEmpty();
	}

	void agent_entry_dialog::read_bundle()
	{
		Bundle.reset();
		const auto path = Program->text().trimmed().toStdString();
		if (!Host.ReadBundle || !core::names_app_bundle(path)) {
			return;
		}
		if (const auto listing = Host.ReadBundle(path)) {
			Bundle = core::resolve_app_bundle_program(*listing);
		}
	}

	void agent_entry_dialog::show_bundle_program()
	{
		if (Bundle && Bundle->has_value()) {
			Program->setText(QString::fromStdString(**Bundle));
		}
	}

	void agent_entry_dialog::offer_efforts()
	{
		const auto kept = Effort->currentData().toString();
		Effort->clear();
		Effort->addItem(tr("The agent's own default"), QString{ });
		const auto protocol = static_cast<core::agent_protocol>(Protocol->currentData().toInt());
		// [[BPR-2422]]. Antigravity's levels come from its session's options.
		if (const auto program = core::entry_settings_program(protocol); program && *program != core::agent_program::antigravity) {
			const auto levels = *program == core::agent_program::claude ? std::array<const char*, 5>{ "low", "medium", "high", "xhigh", "max" }
																		: std::array<const char*, 5>{ "minimal", "low", "medium", "high", "xhigh" };
			for (const auto* const level : levels) {
				Effort->addItem(QString::fromLatin1(level), QString::fromLatin1(level));
			}
		}
		Effort->setCurrentIndex(std::max(0, Effort->findData(kept)));
		Model->setEnabled(core::entry_settings_program(protocol).has_value());
		// A plain-text harness is given no allowance at all. [[BPR-2422]]:
		// each setting is enabled by its own capability.
		const auto capabilities = core::protocol_capabilities(protocol);
		ScratchStarts->setEnabled(capabilities.Grants.has_value());
		Builds->setEnabled(capabilities.Grants.has_value());
		McpServers->setEnabled(capabilities.PersonalMcp);
		// [[BPR-2438]], RFC-BPR-0132. Offer only the web search values the
		// protocol supports; keep the current value across protocol switches
		// when still supported, else fall back to Off.
		const auto keptWeb = WebSearch->count() == 0 ? Base.WebSearch : static_cast<core::agent_web_search>(WebSearch->value());
		{
			const auto loading = std::exchange(Loading, true);
			WebSearch->clear();
			for (const auto value : { core::agent_web_search::off, core::agent_web_search::search_only, core::agent_web_search::own }) {
				if (core::web_search_supported(protocol, value)) {
					WebSearch->add_option(web_search_words(value), static_cast<int>(value), value == core::agent_web_search::off ? QStringLiteral("Off") : value == core::agent_web_search::own ? QStringLiteral("Own")
																																																: QStringLiteral("SearchOnly"));
				}
			}
			WebSearch->set_value(static_cast<int>(core::web_search_supported(protocol, keptWeb) ? keptWeb : core::agent_web_search::off));
			Loading = loading;
		}
		WebSearch->setEnabled(WebSearch->count() > 1);
		// RFC-BPR-0143 AC01. Absent, with the reason, where the protocol
		// cannot limit a launch to named tools.
		const auto checkTools = core::check_tools_supported(protocol);
		CheckTools->setVisible(checkTools);
		CheckToolsCaution->setVisible(checkTools);
		CheckToolsMeaning->setForegroundRole(checkTools ? QPalette::WindowText : QPalette::PlaceholderText);
		CheckToolsMeaning->setText(checkTools ? tr("A check question can run these while you're away, and they can do anything they allow. Name single read-only tools; their results are treated as untrusted.")
											  : text_of(core::check_tools_unsupported_reason(protocol)));
		Instructions->setEnabled(capabilities.SystemPrompt);
		// [[BPR-2305]]. Codex names the two places by its own words.
		const auto codex = protocol == core::agent_protocol::codex_jsonl_exec || protocol == core::agent_protocol::codex_app_server;
		if (LauncherSandbox != nullptr) {
			LauncherSandboxRow->setVisible(codex);
			LauncherSandboxMeaning->setVisible(codex);
		}
		Instructions->setItemText(0, codex ? tr("As developer instructions") : tr("System prompt"));
		Instructions->setItemText(1, codex ? tr("At the start of the prompt") : tr("In the message"));
		Instructions->setToolTip(codex ? tr("Where a built-in prompt's instructions go. Choose At the start of the prompt if Codex runs through a launcher that drops its developer instructions; Check tells you which one it follows.")
									   : tr("Where a built-in prompt's instructions go. Choose In the message if this agent's wrapper ignores the system prompt."));
		// Shown for: the kinds of run this protocol makes.
		{
			const auto loading = std::exchange(Loading, true);
			const auto shown   = ShownFor->currentData();
			ShownFor->clear();
			for (const auto kind : application::launch_run_kinds(protocol)) {
				ShownFor->addItem(kind_words(kind), static_cast<int>(kind));
			}
			ShownFor->setCurrentIndex(std::max(0, ShownFor->findData(shown)));
			Loading = loading;
		}
		explain_skills();
	}

	void agent_entry_dialog::explain_skills()
	{
		const auto protocol = static_cast<core::agent_protocol>(Protocol->currentData().toInt());
		const auto setting  = static_cast<core::skill_delivery>(Skills->currentData().toInt());
		// The choice matters only to an agent that can load a skill itself.
		const auto able    = core::decide_skill_delivery(core::skill_delivery::native, protocol, core::skill_run_tools::read_only, false).Route == core::skill_delivery::native;
		const auto decided = core::decide_skill_delivery(setting, protocol, core::skill_run_tools::read_only, false);
		Skills->setEnabled(able);
		// Greyed, the choice still says what happens.
		Skills->setItemText(0, able ? tr("Load natively") : tr("Copied into the request"));
		auto line  = QString{ };
		auto words = QString{ };
		if (decided.Route == core::skill_delivery::native) {
			line  = tr("Runs with tools load a named skill themselves; runs without tools get a copy.");
			words = tr("A skill a prompt names (/name) is loaded by the agent itself in runs that have tools, with its supporting files. Runs without tools, such as Enhance, get a copy of its "
					   "SKILL.md and the files it names. Only skills a prompt names reach a run.");
		} else if (!able) {
			line  = tr("Every run gets a copy: this agent can't load only the skills a prompt names.");
			words = tr("Copied into every request: the skill's SKILL.md and the supporting files it names. %1").arg(text_of(core::describe(*decided.Reason)));
		} else {
			line  = tr("Every run gets a copy. Only for a launcher that doesn't pass a skills folder on.");
			words = tr("Copied into every request: the skill's SKILL.md and the supporting files it names. Choose this only if the agent's launcher doesn't pass a skills folder on; a run "
					   "then says the skills weren't loaded.");
		}
		SkillsMeaning->setText(line);
		SkillsMeaning->setToolTip(words);
		Skills->setAccessibleDescription(words);
		Skills->setToolTip(words);
	}

	auto agent_entry_dialog::entry() const -> core::agent_entry
	{
		auto result      = Base;
		result.Name      = Name->text().trimmed().toStdString();
		result.Protocol  = static_cast<core::agent_protocol>(Protocol->currentData().toInt());
		result.Program   = Bundle && Bundle->has_value() ? **Bundle : Program->text().trimmed().toStdString();
		result.Arguments = Arguments->arguments();
		result.CheckArguments.clear();
		for (const auto& line : Check->toPlainText().split(QLatin1Char{ '\n' })) {
			if (!line.trimmed().isEmpty()) {
				result.CheckArguments.push_back(line.trimmed().toStdString());
			}
		}
		result.Model  = Model->isEnabled() ? Model->text().trimmed().toStdString() : std::string{ };
		result.Effort = Effort->currentData().toString().toStdString();
		// A popular agent whose protocol was changed is a custom one now.
		const auto codex = result.Protocol == core::agent_protocol::codex_app_server || result.Protocol == core::agent_protocol::codex_jsonl_exec;
		if ((result.Preset == core::setup_agent::claude_code && result.Protocol != core::agent_protocol::claude_stream_json) || (result.Preset == core::setup_agent::codex && !codex)) {
			result.Preset.reset();
		}
		result.ScratchStarts  = ScratchStarts->isChecked();
		result.BuildsAndTests = Builds->isChecked();
		result.McpServers     = static_cast<core::agent_mcp_servers>(McpServers->value());
		result.WebSearch      = static_cast<core::agent_web_search>(WebSearch->value());
		// RFC-BPR-0143. Names only, and none where the protocol takes none.
		result.CheckTools   = core::check_tools_supported(result.Protocol) ? core::split_check_tools_text(CheckTools->text().toStdString()) : std::vector<std::string>{ };
		result.Instructions = static_cast<core::agent_instruction_delivery>(Instructions->currentData().toInt());
		result.Skills       = static_cast<core::skill_delivery>(Skills->currentData().toInt());
		// A popular agent keeps its sign-in check and strict run checks.
		result.StrictRunChecks = StrictChecks == nullptr || StrictChecks->isChecked();
		// [[BPR-2307]]. Only a custom agent that speaks a Codex protocol.
		result.RelyOnLauncherSandbox = LauncherSandbox != nullptr && codex && LauncherSandbox->isChecked();
		if (result.Preset) {
			result.CheckArguments.clear();
			result.StrictRunChecks       = true;
			result.RelyOnLauncherSandbox = false;
		}
		// RFC-BPR-0134 ([[BPR-2483]]). The launch profile the tab shows, its
		// Delivery being the Instructions and Skills settings above; none
		// when it differs from its Standard in nothing.
		auto launch = core::launch_profile{ };
		if (LoadedProtocol == result.Protocol) {
			launch = shown_profile();
		}
		result.Launch   = core::launch_profile_differs(launch) && LoadedProtocol == result.Protocol ? std::optional{ launch } : std::nullopt;
		result.LastTest = LastTest;
		// [[BPR-2481]]. A launch profile follows a change of protocol or
		// kind as the core says it may.
		return core::fit_entry_launch(std::move(result));
	}

	void agent_entry_dialog::settle()
	{
		if (Problem == nullptr || Buttons == nullptr) {
			return;
		}
		const auto current = entry();
		auto       refusal = core::inspect_agent_entry(current);
		// RFC-BPR-0134 AC04. Every kind of run is rendered and checked; the
		// rule a rendering breaks is named beside its argument.
		auto launch = std::optional<application::launch_check_refusal>{ };
		if (!refusal) {
			launch = application::inspect_entry_launches(current);
			if (launch) {
				refusal = core::agent_entry_refusal::launch_breaks_checks;
			}
		}
		const auto bundle = Bundle && !Bundle->has_value() ? bundle_words(Bundle->error(), Program->text().trimmed()) : QString{ };
		Problem->setText(!bundle.isEmpty() ? bundle : refusal ? text_of(core::describe(*refusal))
															  : QString{ });
		Problem->setVisible(!bundle.isEmpty() || refusal.has_value());
		Buttons->button(QDialogButtonBox::Ok)->setEnabled(bundle.isEmpty() && !refusal.has_value());
		// A new refusal brings its kind of run into view.
		if (launch && launch != ShownRefusal) {
			const QSignalBlocker quiet{ ShownFor };
			ShownFor->setCurrentIndex(std::max(0, ShownFor->findData(static_cast<int>(launch->Kind))));
		}
		ShownRefusal = launch;
		// The Agent tab's line under Program, and the tab's dot.
		const auto profile  = core::entry_launch_profile(current);
		const auto standard = profile ? standard_words(profile->Base) : QString{ };
		const auto changes  = profile ? change_count(current) : 0;
		auto       words    = QStringList{ };
		for (const auto& argument : current.Arguments) {
			words << text_of(argument);
		}
		auto line = words.isEmpty() ? QString{ } : tr("Run with %1").arg(words.join(QLatin1Char{ ' ' }));
		if (!standard.isEmpty()) {
			line += (line.isEmpty() ? QString{ } : QStringLiteral(", ")) + (line.isEmpty() ? standard : standard.left(1).toLower() + standard.mid(1));
			if (changes > 0) {
				line += QStringLiteral(", ") + changes_words(changes);
			}
		}
		ProgramLine->setText(line.isEmpty() ? QString{ } : line + QLatin1Char{ '.' });
		ProgramLine->setVisible(!line.isEmpty());
		LaunchTab->setText(changes > 0 ? tr("Launch Options •") : tr("Launch Options"));
		LaunchTab->setAccessibleName(changes > 0 ? tr("Launch Options, changed from its Standard") : tr("Launch Options"));
		StandardLabel->setText(standard.isEmpty() ? tr("None: plain text takes no arguments") : standard);
		ChangesLabel->setText(changes_words(changes));
		ResetButton->setEnabled(changes > 0);
		WritingSettingsMeaning->setVisible(WritingSettingsRow->isVisibleTo(this) && WritingSettings->currentIndex() == 1);
		show_preview(current, launch);
		show_tested(current);
	}

	void agent_entry_dialog::show_preview(const core::agent_entry& aEntry, const std::optional<application::launch_check_refusal>& aRefusal)
	{
		ArgumentList->clear();
		if (ShownFor->count() == 0) {
			Verdict->setText(tr("Plain text is given no arguments beyond yours."));
			Standing->hide();
			return;
		}
		const auto kind     = static_cast<application::launch_run_kind>(ShownFor->currentData().toInt());
		const auto records  = core::shipped_antigravity_qualifications();
		const auto platform = application::launch_preview_platform();
		const auto preview  = application::preview_entry_launch(aEntry, kind, records, platform);
		auto       plain    = aEntry;
		plain.Launch.reset();
		plain.Instructions  = core::agent_instruction_delivery::system_prompt;
		plain.Skills        = core::skill_delivery::native;
		const auto standard = application::preview_entry_launch(plain, kind, records, platform);
		const auto refusal  = aRefusal && aRefusal->Kind == kind ? aRefusal : preview.Refusal;
		auto       mono     = QFontDatabase::systemFont(QFontDatabase::FixedFont);
		const auto program  = aEntry.Program.empty() ? tr("‹the program found on this computer›") : text_of(aEntry.Program);
		const auto dim      = palette().color(QPalette::PlaceholderText);
		const auto bar      = palette().color(QPalette::Highlight);
		const auto hostTone = tone_color(*this, mark_tone::host_value);
		// Every line is laid out the same way, the program's too, so the
		// numbers, the arguments and the labels each stand in one column.
		const auto line = [&](const QString& aNumber, const QString& aArgument, const QString& aLabel, const bool aChanged) {
			auto* const item = new QTreeWidgetItem{ ArgumentList, { aChanged ? QStringLiteral("▌") : QString{ }, aNumber, aArgument, aLabel } };
			item->setForeground(0, bar);
			item->setForeground(1, dim);
			item->setTextAlignment(1, Qt::AlignRight | Qt::AlignVCenter);
			item->setFont(2, mono);
			item->setToolTip(2, aArgument);
			if (aArgument.contains(QChar{ 0x2039 })) {
				item->setForeground(2, hostTone);
			}
			item->setForeground(3, dim);
			item->setTextAlignment(3, Qt::AlignRight | Qt::AlignVCenter);
			if (aChanged) {
				for (auto column = 0; column < ArgumentList->columnCount(); ++column) {
					item->setBackground(column, wash(*this, bar));
				}
				item->setToolTip(0, tr("Changed from the Standard"));
			}
			return item;
		};
		static_cast<void>(line(QStringLiteral("1"), program, tr("Program"), false));
		// A line is changed when it is not in the longest run the Standard's
		// list and this one share, so a line inserted or moved marks itself
		// and not every line after it.
		const auto& was  = standard.Arguments;
		const auto& now  = preview.Arguments;
		auto        kept = std::vector<bool>(now.size(), false);
		{
			auto table = std::vector<std::vector<std::size_t>>(was.size() + 1U, std::vector<std::size_t>(now.size() + 1U, 0U));
			for (auto i = was.size(); i-- > 0U;) {
				for (auto j = now.size(); j-- > 0U;) {
					table[i][j] = was[i] == now[j] ? table[i + 1U][j + 1U] + 1U : std::max(table[i + 1U][j], table[i][j + 1U]);
				}
			}
			for (auto i = std::size_t{ 0U }, j = std::size_t{ 0U }; i < was.size() && j < now.size();) {
				if (was[i] == now[j]) {
					kept[j] = true;
					++i;
					++j;
				} else if (table[i + 1U][j] >= table[i][j + 1U]) {
					++i;
				} else {
					++j;
				}
			}
		}
		auto lastLabel = std::optional<core::launch_origin>{ };
		for (auto index = std::size_t{ 0U }; index < preview.Arguments.size(); ++index) {
			const auto& origin  = preview.Origins[index];
			const auto  changed = !kept[index];
			auto        label   = QString{ };
			if (origin != lastLabel) {
				switch (origin.Kind) {
				case core::launch_origin::kind::fixed: label = tr("Your arguments"); break;
				case core::launch_origin::kind::yours: label = tr("Your arguments after %1").arg(part_words(origin.Part).toLower()); break;
				case core::launch_origin::kind::part:
					label = part_words(origin.Part);
					if (origin.Part == core::launch_part::mcp_off) {
						label = tr("MCP servers: Off");
					} else if (origin.Part == core::launch_part::web_search) {
						label = tr("Web search: Off");
					} else if (origin.Part == core::launch_part::review_agent) {
						label = tr("Web search: %1").arg(web_search_words(aEntry.WebSearch));
					}
					break;
				}
				lastLabel = origin;
			}
			if (origin.Kind == core::launch_origin::kind::part && origin.Part == core::launch_part::tool_rules
				&& (preview.Arguments[index].find("WebSearch") != std::string::npos || preview.Arguments[index].find("WebFetch") != std::string::npos)) {
				label = tr("Web search: %1").arg(web_search_words(aEntry.WebSearch));
			}
			if (refusal && refusal->Argument == index) {
				label = QStringLiteral("✕ %1").arg(text_of(refusal->Words));
			}
			auto* const item = line(QString::number(index + 2U), text_of(preview.Arguments[index]), label, changed);
			item->setData(0, Qt::UserRole, origin.Kind == core::launch_origin::kind::part ? static_cast<int>(origin.Part) : -1);
			if (refusal && refusal->Argument == index) {
				auto bold = item->font(3);
				bold.setWeight(QFont::DemiBold);
				item->setFont(3, bold);
				item->setForeground(3, tone_color(*this, mark_tone::failed));
			}
		}
		ArgumentList->resizeColumnToContents(1);
		ArgumentList->resizeColumnToContents(3);
		// Selecting a part marks its lines.
		if (const auto* const selected = Order->currentItem(); selected != nullptr && selected->data(order_kind).toInt() == 0) {
			const auto part = selected->data(order_value).toInt();
			for (auto row = 0; row < ArgumentList->topLevelItemCount(); ++row) {
				auto* const item = ArgumentList->topLevelItem(row);
				item->setSelected(item->data(0, Qt::UserRole).toInt() == part);
			}
		}
		if (refusal) {
			const auto where = refusal->Kind == kind ? QString{ } : tr(" (%1)").arg(kind_words(refusal->Kind).toLower());
			Verdict->setText(QStringLiteral("✕ %1%2").arg(text_of(refusal->Words), where));
			set_text_color(*Verdict, tone_color(*this, mark_tone::failed));
		} else {
			Verdict->setText(tr("✓ Passes BetterPullReview's launch checks"));
			set_text_color(*Verdict, tone_color(*this, mark_tone::passed));
		}
		if (aEntry.Protocol == core::agent_protocol::antigravity_acp) {
			auto words = QString{ };
			if (!preview.Standing) {
				words = tr("No qualified launch on this computer: a review with Antigravity is refused here.");
			} else if (*preview.Standing == core::antigravity_launch_standing::qualified) {
				words = tr("✓ The qualified launch for %1").arg(text_of(preview.QualifiedVersion));
			} else {
				words = tr("◆ Says what the qualified launch says, written another way. Checked each time it starts.");
			}
			Standing->setText(words + QStringLiteral("\n") + tr("The model, the thinking level and MCP servers off are sent in the session, not on the command line."));
			Standing->show();
		} else {
			Standing->hide();
		}
	}

	void agent_entry_dialog::show_tested(const core::agent_entry& aEntry)
	{
		const auto testable = Host.Test
			&& (aEntry.Protocol == core::agent_protocol::claude_stream_json || aEntry.Protocol == core::agent_protocol::codex_jsonl_exec || aEntry.Protocol == core::agent_protocol::codex_app_server
				|| aEntry.Protocol == core::agent_protocol::antigravity_acp);
		if (!LastTest) {
			Tested->setText(tr("Not tested."));
		} else {
			const auto when    = QDateTime::fromSecsSinceEpoch(LastTest->TestedAt).toString(QStringLiteral("d MMM yyyy, HH:mm"));
			auto       words   = LastTest->Version.empty() ? tr("Tested %1").arg(when) : tr("Tested %1, version %2").arg(when, text_of(LastTest->Version));
			const auto current = core::entry_launch_profile(aEntry);
			if (current != LastTest->Profile) {
				words += tr(", on another command line");
			}
			words += LastTest->Passed ? tr(": every check passed.") : tr(": a check failed.");
			Tested->setText(words);
		}
		const auto model = aEntry.Model.empty() ? tr("the agent's own default model") : tr("its model, %1").arg(text_of(aEntry.Model));
		TestCost->setText(testable ? tr("At most %1 short request, on %2. Nothing is sent from a pull request, and nothing runs until you press it.").arg(core::launch_test_most_requests).arg(model)
								   : tr("This agent can't be tested from here."));
		TestButton->setEnabled(testable && TestButton->text() == tr("Test this agent") && !core::inspect_agent_entry(aEntry) && !ShownRefusal);
		TestButton->setToolTip(aEntry.Protocol == core::agent_protocol::antigravity_acp
								   ? tr("One launch shaped as an Agent tab question is, in BetterPullReview's own settings folder: the check made at every start, instructions with a marker word and a short question. Uses at most %1 short request.")
										 .arg(core::launch_test_most_requests)
								   : tr("One launch shaped as a review is: an empty workspace, a scratch folder, a skill, instructions with a marker word and a short question. Uses at most %1 short request.")
										 .arg(core::launch_test_most_requests));
	}

	void agent_entry_dialog::start_test()
	{
		if (!Host.Test) {
			return;
		}
		const auto tested = entry();
		TestButton->setText(tr("Testing…"));
		TestButton->setEnabled(false);
		Host.Test(tested, [guard = QPointer<agent_entry_dialog>{ this }, tested](application::launch_test_outcome aOutcome) {
			if (guard) {
				guard->take_test(aOutcome, tested);
			}
		});
	}

	namespace {
		/// One row of the test table: its command line, a mark per check and
		/// what the last column says.
		void fill_test_row(QTableWidget& aTable, const int aRow, const QString& aTitle, const core::launch_test_row& aMarks, const QString& aLast, const bool aDimmed)
		{
			const auto  green = tone_color(aTable, mark_tone::passed);
			const auto  red   = tone_color(aTable, mark_tone::failed);
			const auto  dim   = aTable.palette().color(QPalette::PlaceholderText);
			auto* const title = new QTableWidgetItem{ aTitle };
			title->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
			aTable.setItem(aRow, 0, title);
			for (auto index = std::size_t{ 0U }; index < core::launch_test_check_count; ++index) {
				const auto  mark  = aMarks.Marks.at(index);
				const auto  glyph = aDimmed ? QStringLiteral("–") : mark == core::launch_test_mark::passed ? QStringLiteral("✓")
					: mark == core::launch_test_mark::failed                                               ? QStringLiteral("✕")
																										   : QStringLiteral("–");
				auto* const cell  = new QTableWidgetItem{ glyph };
				cell->setTextAlignment(Qt::AlignCenter);
				auto strong = cell->font();
				strong.setWeight(QFont::Bold);
				strong.setPointSizeF(strong.pointSizeF() * 1.15);
				cell->setFont(strong);
				cell->setForeground(aDimmed ? dim : mark == core::launch_test_mark::passed ? green
										: mark == core::launch_test_mark::failed           ? red
																						   : dim);
				cell->setData(Qt::AccessibleTextRole, aDimmed ? QObject::tr("not tried") : mark == core::launch_test_mark::passed ? QObject::tr("passed")
								  : mark == core::launch_test_mark::failed                                                        ? QObject::tr("failed")
																																  : QObject::tr("not reached"));
				aTable.setItem(aRow, static_cast<int>(index) + 1, cell);
			}
			auto* const last = new QTableWidgetItem{ aLast };
			last->setTextAlignment(Qt::AlignRight | Qt::AlignVCenter);
			last->setForeground(dim);
			aTable.setItem(aRow, static_cast<int>(core::launch_test_check_count) + 1, last);
			// A row that passed every check is tinted as the mockup drew it.
			for (auto column = 0; !aDimmed && aMarks.passed() && column < aTable.columnCount(); ++column) {
				if (auto* const item = aTable.item(aRow, column); item != nullptr) {
					item->setBackground(wash(aTable, green));
				}
			}
			if (aDimmed) {
				for (auto column = 0; column < aTable.columnCount(); ++column) {
					if (auto* const item = aTable.item(aRow, column); item != nullptr) {
						item->setForeground(aTable.palette().brush(QPalette::Disabled, QPalette::Text));
					}
				}
			}
		}

		/// The table's size, whole: every check's column, no scrolling.
		void fit_test_table(QTableWidget& aTable)
		{
			aTable.resizeColumnsToContents();
			for (auto column = 0; column < aTable.columnCount(); ++column) {
				aTable.setColumnWidth(column, aTable.columnWidth(column) + 16);
			}
			if (auto* const first = aTable.horizontalHeaderItem(0); first != nullptr) {
				first->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
			}
			aTable.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
			aTable.setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
			auto height = aTable.horizontalHeader()->sizeHint().height() + (2 * aTable.frameWidth());
			for (auto row = 0; row < aTable.rowCount(); ++row) {
				height += aTable.rowHeight(row);
			}
			aTable.setFixedSize(aTable.horizontalHeader()->length() + (2 * aTable.frameWidth()), height);
		}

		/// The edits Find would try for a test's first failure.
		[[nodiscard]] auto find_edits(const core::agent_entry& aTested, const application::launch_test_outcome& aOutcome) -> std::vector<core::launch_remedy>
		{
			if (aOutcome.Row.passed() || aOutcome.Requests == 0U) {
				return { };
			}
			const auto failure = core::launch_failure_of_check(*aOutcome.Row.FirstFailure, aOutcome.Observation);
			if (!failure) {
				return { };
			}
			auto edits = application::offered_launch_remedies(aTested, *failure);
			std::erase_if(edits, [](const core::launch_remedy aRemedy) { return !core::launch_remedy_edits(aRemedy); });
			return edits;
		}
	} // namespace

	void agent_entry_dialog::take_test(const application::launch_test_outcome& aOutcome, const core::agent_entry& aTested)
	{
		TestButton->setText(tr("Test this agent"));
		if (aOutcome.Requests > 0U) {
			LastTest = aOutcome.Record;
		}
		LastOutcome     = aOutcome;
		LastTested      = aTested;
		const auto name = text_of(aTested.Name.empty() ? std::string{ "This agent" } : aTested.Name);
		if (TestWindow == nullptr) {
			TestWindow = new QDialog{ this };
			TestWindow->setObjectName(QStringLiteral("agentTestWindow"));
			auto* const column = new QVBoxLayout{ TestWindow };
			column->setContentsMargins(20, 20, 20, 16);
			column->setSpacing(10);
			TestTable = new QTableWidget{ TestWindow };
			TestTable->setObjectName(QStringLiteral("agentTestTable"));
			TestTable->setAccessibleName(tr("The command lines tried and each check"));
			TestTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
			TestTable->verticalHeader()->hide();
			TestTable->setSelectionMode(QAbstractItemView::NoSelection);
			TestTable->setFocusPolicy(Qt::NoFocus);
			TestTable->setShowGrid(false);
			TestTable->verticalHeader()->setDefaultSectionSize(TestTable->fontMetrics().height() + 18);
			TestTable->horizontalHeader()->setHighlightSections(false);
			TestTable->horizontalHeader()->setDefaultAlignment(Qt::AlignCenter);
			column->addWidget(TestTable);
			auto* const sentence = meaning_label({ }, QStringLiteral("agentTestSentence"), TestWindow);
			sentence->setForegroundRole(QPalette::WindowText);
			column->addWidget(sentence);
			// [[BPR-2495]]. Antigravity's check at start, fact by fact.
			column->addWidget(meaning_label({ }, QStringLiteral("agentTestRestrictions"), TestWindow));
			column->addWidget(meaning_label({ }, QStringLiteral("agentTestSpent"), TestWindow));
			auto* const row = new QHBoxLayout{ };
			// [[BPR-2485]]. Find a command line that works: one press, its
			// largest number of requests said on it before it is pressed.
			FindButton = new QPushButton{ TestWindow };
			FindButton->setObjectName(QStringLiteral("agentTestFind"));
			connect(FindButton, &QPushButton::clicked, this, [this] {
				if (!Host.Find || !LastOutcome) {
					return;
				}
				FindButton->setEnabled(false);
				FindButton->setText(tr("Trying…"));
				Host.Find(LastTested, LastOutcome->Observation, [guard = QPointer<agent_entry_dialog>{ this }](std::vector<application::launch_find_row> aRows) {
					if (guard) {
						guard->take_find(aRows);
					}
				});
			});
			row->addWidget(FindButton);
			row->addStretch(1);
			auto* const close = new QDialogButtonBox{ QDialogButtonBox::Close, TestWindow };
			connect(close, &QDialogButtonBox::rejected, TestWindow, &QDialog::close);
			row->addWidget(close);
			column->addLayout(row);
		}
		TestWindow->setWindowTitle(tr("Test %1").arg(name));
		auto headers = QStringList{ tr("Command line") };
		for (auto index = std::size_t{ 0U }; index < core::launch_test_check_count; ++index) {
			headers << check_words(static_cast<core::launch_test_check>(index));
		}
		headers << QString{ };
		TestTable->clear();
		TestTable->setColumnCount(static_cast<int>(headers.size()));
		TestTable->setHorizontalHeaderLabels(headers);
		// [[BPR-2495]]. Restrictions is Antigravity's seventh column.
		const auto antigravity = aTested.Protocol == core::agent_protocol::antigravity_acp;
		TestTable->setColumnHidden(static_cast<int>(core::launch_test_check::restrictions) + 1, !antigravity);
		const auto edits = Host.Find ? find_edits(aTested, aOutcome) : std::vector<core::launch_remedy>{ };
		TestTable->setRowCount(1 + static_cast<int>(edits.size()));
		const auto profile = core::entry_launch_profile(aTested);
		const auto changes = change_count(aTested);
		auto       title   = profile ? standard_words(profile->Base) : tr("Its command line");
		if (changes > 0) {
			title += QStringLiteral(", ") + changes_words(changes);
		}
		fill_test_row(*TestTable, 0, title, aOutcome.Row, tr("In use"), false);
		auto* const facts = TestWindow->findChild<QLabel*>(QStringLiteral("agentTestRestrictions"));
		if (antigravity && aOutcome.Observation.RestrictionsAsked) {
			const auto lines = restriction_facts(aOutcome.Row, aOutcome.Observation);
			facts->setText(tr("Restrictions, checked at start: %1").arg(lines.join(QStringLiteral("   "))));
			if (auto* const cell = TestTable->item(0, static_cast<int>(core::launch_test_check::restrictions) + 1); cell != nullptr) {
				cell->setToolTip(lines.join(QLatin1Char{ '\n' }));
			}
		}
		facts->setVisible(antigravity && aOutcome.Observation.RestrictionsAsked);
		// The rows Find would try, dimmed until it does.
		for (auto index = std::size_t{ 0U }; index < edits.size(); ++index) {
			fill_test_row(*TestTable, static_cast<int>(index) + 1, launch_remedy_setting(edits[index]), core::launch_test_row{ }, QString{ }, true);
		}
		fit_test_table(*TestTable);
		auto sentence = QString{ };
		if (aOutcome.Row.passed()) {
			sentence = tr("✓ %1 works as it is set up. Nothing to change.").arg(name);
		} else {
			sentence = failure_words(*aOutcome.Row.FirstFailure, name);
			if (aOutcome.Row.FirstFailure == core::launch_test_check::restrictions && aOutcome.Observation.StartRefusal) {
				sentence += QLatin1Char{ ' ' } + text_of(core::antigravity_start_refusal_words(*aOutcome.Observation.StartRefusal));
				if (aOutcome.Row.Remedy == core::launch_remedy::none) {
					if (const auto failure = core::launch_failure_of_check(core::launch_test_check::restrictions, aOutcome.Observation)) {
						sentence += QLatin1Char{ ' ' } + launch_failure_without_fix(*failure);
					}
				}
			}
			if (!aOutcome.Refusal.empty()) {
				sentence += QLatin1Char{ ' ' } + text_of(aOutcome.Refusal);
			}
			if (const auto remedy = launch_remedy_hint(aOutcome.Row.Remedy); !remedy.isEmpty()) {
				sentence += QLatin1Char{ ' ' } + remedy;
			}
		}
		auto* const said = TestWindow->findChild<QLabel*>(QStringLiteral("agentTestSentence"));
		said->setText(sentence);
		set_text_color(*said, aOutcome.Row.passed() ? tone_color(*TestWindow, mark_tone::passed) : TestWindow->palette().color(QPalette::WindowText));
		auto spent = aOutcome.Requests == 1U ? tr("1 short request used of at most %1.").arg(core::launch_test_most_requests) : tr("No request used.");
		if (!aOutcome.Record.Version.empty()) {
			spent += QLatin1Char{ ' ' } + tr("It reported version %1.").arg(text_of(aOutcome.Record.Version));
		}
		TestWindow->findChild<QLabel*>(QStringLiteral("agentTestSpent"))->setText(spent);
		const auto more = std::min<std::size_t>(edits.size(), core::launch_find_most_requests - 1U);
		FindButton->setText(tr("Find a command line that works"));
		FindButton->setToolTip(tr("Tries each change in order, one short request each, and stops at the first that passes. Uses at most %n more short request(s); nothing is saved.", nullptr, static_cast<int>(more)));
		FindButton->setAccessibleDescription(FindButton->toolTip());
		FindButton->setVisible(!edits.empty());
		FindButton->setEnabled(!edits.empty());
		TestWindow->adjustSize();
		TestWindow->show();
		settle();
	}

	void agent_entry_dialog::take_find(const std::vector<application::launch_find_row>& aRows)
	{
		if (TestWindow == nullptr || TestTable == nullptr || !LastOutcome) {
			return;
		}
		const auto name = text_of(LastTested.Name.empty() ? std::string{ "This agent" } : LastTested.Name);
		FindButton->setText(tr("Find a command line that works"));
		FindButton->setVisible(false);
		// The first row is the test; then each row tried, then the edits it
		// never needed, dimmed.
		auto       edits = find_edits(LastTested, *LastOutcome);
		const auto tried = static_cast<int>(aRows.size());
		std::erase_if(edits, [&aRows](const core::launch_remedy aRemedy) { return std::ranges::any_of(aRows, [aRemedy](const application::launch_find_row& aRow) { return aRow.Remedy == aRemedy; }); });
		TestTable->setRowCount(1 + tried + static_cast<int>(edits.size()));
		const auto passed = std::ranges::find_if(aRows, [](const application::launch_find_row& aRow) { return aRow.Row.passed(); });
		for (auto index = 0; index < tried; ++index) {
			const auto& row = aRows[static_cast<std::size_t>(index)];
			fill_test_row(*TestTable, index + 1, launch_remedy_setting(row.Remedy), row.Row, QString{ }, false);
			if (row.Row.passed()) {
				auto* const use = new QPushButton{ tr("Use this"), TestTable };
				use->setObjectName(QStringLiteral("agentTestUseThis"));
				use->setAccessibleDescription(tr("Sets this command line on Launch Options. Saved when you press OK."));
				connect(use, &QPushButton::clicked, this, [this, entry = row.Entry] {
					use_launch(entry);
					if (TestWindow != nullptr) {
						TestWindow->close();
					}
				});
				TestTable->setCellWidget(index + 1, static_cast<int>(core::launch_test_check_count) + 1, use);
			}
		}
		for (auto index = std::size_t{ 0U }; index < edits.size(); ++index) {
			fill_test_row(*TestTable, tried + 1 + static_cast<int>(index), launch_remedy_setting(edits[index]), core::launch_test_row{ }, tr("not needed"), true);
		}
		fit_test_table(*TestTable);
		auto        sentence = passed != aRows.end() ? tr("%1 works with this change: %2.").arg(name, launch_remedy_setting(passed->Remedy))
			: aRows.empty()                          ? tr("Nothing more could be tried.")
													 : tr("None of the command lines tried passed. Copy the test's words into a report for the launcher's owner.");
		auto* const said     = TestWindow->findChild<QLabel*>(QStringLiteral("agentTestSentence"));
		said->setText(sentence);
		set_text_color(*said, passed != aRows.end() ? tone_color(*TestWindow, mark_tone::passed) : TestWindow->palette().color(QPalette::WindowText));
		const auto used = 1U + static_cast<std::uint32_t>(aRows.size());
		TestWindow->findChild<QLabel*>(QStringLiteral("agentTestSpent"))
			->setText(tr("%1 short requests used of at most %2.").arg(used).arg(core::launch_find_most_requests) + (passed != aRows.end() ? QLatin1Char{ ' ' } + tr("It stopped at the first that passed.") : QString{ }));
		TestWindow->adjustSize();
	}

	void agent_entry_dialog::use_launch(const core::agent_entry& aEntry)
	{
		Instructions->setCurrentIndex(aEntry.Instructions == core::agent_instruction_delivery::message ? 1 : 0);
		Skills->setCurrentIndex(aEntry.Skills == core::skill_delivery::copy ? 1 : 0);
		load_profile(core::entry_launch_profile(aEntry).value_or(core::launch_profile{ }));
		show_launch_options(true);
		settle();
	}

	auto agent_entry_dialog::event(QEvent* aEvent) -> bool
	{
		const auto handled = QDialog::event(aEvent);
		if (aEvent->type() == QEvent::LayoutRequest) {
			fit_height();
		}
		return handled;
	}

	void agent_entry_dialog::resizeEvent(QResizeEvent* aEvent)
	{
		QDialog::resizeEvent(aEvent);
		fit_height();
	}

	void agent_entry_dialog::fit_height()
	{
		auto* const column = layout();
		if (column == nullptr || !column->hasHeightForWidth()) {
			return;
		}
		auto need = column->totalHeightForWidth(width());
		if (const auto* const shown = screen(); shown != nullptr) {
			need = std::min(need, shown->availableGeometry().height());
		}
		need = std::max(need, column->totalMinimumSize().height());
		if (need > 0 && need != minimumHeight()) {
			setMinimumHeight(need);
		}
	}

	auto default_agent_entry_editor(agent_program_host aHost) -> agent_entry_editor
	{
		return [host = std::move(aHost)](const core::agent_entry& aStart, QWidget* aParent) -> std::optional<core::agent_entry> {
			auto dialog = agent_entry_dialog{ aStart, aParent, host };
			if (dialog.exec() != QDialog::Accepted) {
				if (host.StopTest) {
					host.StopTest();
				}
				return std::nullopt;
			}
			return dialog.entry();
		};
	}
} // namespace bpr::qt
