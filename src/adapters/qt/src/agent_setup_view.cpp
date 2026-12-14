#include "bpr/qt/agent_setup_view.hpp"

#include "bpr/core/terminal_text.hpp"

#include "bpr/qt/disclosure_button.hpp"
#include "bpr/qt/elapsed_words_label.hpp"
#include "bpr/qt/quiet_push_button.hpp"

#include "held_editor.hpp"
#include "setup_step_parts.hpp"

#include <QApplication>
#include <QClipboard>
#include <QDir>
#include <QFileDialog>
#include <QFont>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QLocale>
#include <QMetaObject>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QStyleOptionButton>
#include <QStylePainter>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <limits>
#include <tuple>
#include <utility>

namespace bpr::qt {
	namespace {
		using namespace setup_parts;

		[[nodiscard]] auto text_of(const std::string& aText) -> QString { return QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size())); }

		[[nodiscard]] auto plain(const core::setup_agent aAgent) -> QString
		{
			const auto name = core::plain_name(aAgent);
			return QString::fromUtf8(name.data(), static_cast<qsizetype>(name.size()));
		}

		/// A path as the reviewer reads it: their home folder as `~`.
		[[nodiscard]] auto shown_path(const std::string& aPath) -> QString
		{
			auto       path = QDir::toNativeSeparators(text_of(aPath));
			const auto home = QDir::toNativeSeparators(QDir::homePath());
			if (!home.isEmpty() && (path == home || path.startsWith(home + QDir::separator()))) {
				path.replace(0, home.size(), QStringLiteral("~"));
			}
			return path;
		}

		/// Local output is a literal, read-only disclosure, never rich text,
		/// an automatic clipboard copy or an application diagnostic record.
		void append_check_details(QVBoxLayout& aBody, const QString& aTitle, const QString& aName, const std::string& aDetail, bool& aOpen)
		{
			auto* const parent = aBody.parentWidget();
			auto* const toggle = new disclosure_button{ parent };
			toggle->setObjectName(aName);
			toggle->setText(aTitle);
			toggle->setAccessibleName(aTitle);
			toggle->setChecked(aOpen);
			aBody.addWidget(toggle);
			auto* const content = new QWidget{ parent };
			auto* const body    = new QVBoxLayout{ content };
			body->setContentsMargins(0, 0, 0, 0);
			auto* const note = words(QObject::tr("Local output may include account or network details. Check it before sharing."), content);
			body->addWidget(note);
			auto* const output = new QPlainTextEdit{ content };
			output->setObjectName(aName + QStringLiteral("Text"));
			output->setAccessibleName(aTitle);
			output->setReadOnly(true);
			output->setFont(code_font(parent->font()));
			// [[BPR-2215]]. What the process printed, without its terminal colours.
			output->setPlainText(aDetail.empty() ? QObject::tr("No process output was returned.") : text_of(core::plain_terminal_text(aDetail)));
			output->setMinimumHeight(96);
			output->setMaximumHeight(144);
			body->addWidget(output);
			content->setVisible(aOpen);
			aBody.addWidget(content);
			QObject::connect(toggle, &QToolButton::toggled, content, [content, open = &aOpen](const bool aChecked) {
				*open = aChecked;
				content->setVisible(aChecked);
			});
		}
	} // namespace

	auto workspace_unavailable_words(const application::agent_workspace_unavailable_reason aReason, const QString& aHead) -> QString
	{
		using reason    = application::agent_workspace_unavailable_reason;
		const auto head = aHead.isEmpty() ? QObject::tr("the pull request's head") : QObject::tr("head %1").arg(aHead);
		switch (aReason) {
		case reason::retained_unavailable:
		case reason::retained_objects_missing:
			return QStringLiteral("The retained workspace or required Git objects are unavailable. Choose New session in History; this conversation's transcript and files are kept.");
		case reason::inspection_output_limit:
			return QStringLiteral("The retained workspace check reached its output limit. Its transcript and files are kept.");
		case reason::inspection_timed_out:
			return QStringLiteral("The retained workspace check reached its time limit. Its transcript and files are kept.");
		case reason::copy_failed:
			// [[BPR-2246]]. As the launch panel says it.
			return QObject::tr("The agent's copy of this pull request could not be made. Check again, or show the log for the cause.");
		// [[BPR-1873]]. Only what the linked clone lacks is fetched; nothing
		// is asked of the reviewer's clone.
		case reason::download_failed:
			return QObject::tr("The linked clone is missing %1, and fetching the pull request's new objects for the agent failed. Check again, or show the log for the cause.").arg(head);
		case reason::connection_failed:
			return QObject::tr("The linked clone is missing %1, and GitHub could not be reached to fetch the pull request's new objects. Check the connection, then check again.").arg(head);
		case reason::sign_in_refused:
			return QObject::tr("The linked clone is missing %1, and GitHub refused to send the pull request's new objects to the signed-in account. Check that gh is signed in with access to this repository, then check again.").arg(head);
		case reason::too_large:
			return QObject::tr("The linked clone is missing %1, and the pull request's new objects are larger than the agent may fetch. Once your clone has the head, check again.").arg(head);
		case reason::clone_needed:
			return QObject::tr("This review holds only the files it shows, and the agent works in a clone of the repository. Link your clone, then check again.");
		// [[BPR-2295]].
		case reason::history_missing:
			return QObject::tr("The agent's copy could not be made because the review cache is missing objects for %1. Refresh the review or link a clone that holds this head.").arg(head);
		}
		return { };
	}

	auto agent_ready_gets(const agent_ready_facts& aFacts) -> QString
	{
		auto lines = QStringList{ };
		lines << QObject::tr("Pull request: %1 #%2, \u201c%3\u201d, and its description").arg(text_of(aFacts.Repository)).arg(aFacts.Number).arg(text_of(aFacts.Title));
		lines << QObject::tr("Base and head: %1 at %2, head %3").arg(text_of(aFacts.BaseBranch), text_of(aFacts.Base), text_of(aFacts.Head));
		lines << (aFacts.Sparse && !aFacts.Clone ? QObject::tr("Changes: %1 files; no base to compare with in its copy").arg(aFacts.Files)
												 : QObject::tr("Changes: %1 files; the diff is git diff %2...%3 in its workspace").arg(aFacts.Files).arg(text_of(aFacts.Base), text_of(aFacts.Head)));
		lines << QObject::tr("Threads: %1 review threads, %2 unresolved").arg(aFacts.Threads).arg(aFacts.Unresolved);
		lines << (aFacts.Clone        ? QObject::tr("Workspace: its own, at the head, with the history of %1").arg(shown_path(*aFacts.Clone))
					  : aFacts.Sparse ? QObject::tr("Workspace: only this pull request's files, at the head")
									  : QObject::tr("Workspace: the files BetterPullReview has, at the head"));
		lines << QObject::tr("Review skill: bpr-pr-review, editable in Settings");
		lines << QObject::tr("It may not: push, comment or change your checkout");
		return lines.join(QLatin1Char{ '\n' });
	}

	auto sign_in_command(const core::setup_agent aAgent) -> QString
	{
		switch (aAgent) {
		case core::setup_agent::claude_code:        return QStringLiteral("claude auth login");
		case core::setup_agent::codex:              return QStringLiteral("codex login");
		case core::setup_agent::antigravity_cli:    return QStringLiteral("agy acp --login");
		case core::setup_agent::plain_text_harness: break;
		}
		return { };
	}

	auto status_command(const core::setup_agent aAgent) -> QString
	{
		switch (aAgent) {
		case core::setup_agent::claude_code:        return QStringLiteral("claude auth status");
		case core::setup_agent::codex:              return QStringLiteral("codex login status");
		case core::setup_agent::plain_text_harness: return QStringLiteral("--version");
		// [[BPR-2426]]. Its version, then a short ACP session it closes.
		case core::setup_agent::antigravity_cli: return QStringLiteral("agy --version");
		}
		return { };
	}

	auto host_not_mapped_words() -> QString { return QObject::tr("Agents aren't allowed for this pull request's server."); }

	auto agent_verdict_words(const core::agent_invocation_verdict& aVerdict, const bool aPolicyObserved) -> QString
	{
		if (aVerdict.Permitted) {
			return { };
		}
		if (!aPolicyObserved) {
			return QObject::tr("Waiting for the pull request to load…");
		}
		using refusal = core::agent_invocation_refusal;
		switch (aVerdict.Refusal) {
		case refusal::host_not_mapped:           return host_not_mapped_words();
		case refusal::profile_forbidden_on_host: return QObject::tr("Not allowed for this pull request's host.");
		case refusal::profile_not_required_one:  {
			auto required = QString{ };
			if (aVerdict.RequiredInstead) {
				auto profiles = core::built_in_agent_profiles();
				std::ranges::move(core::agent_entry_profiles(), std::back_inserter(profiles));
				const auto found = std::ranges::find(profiles, *aVerdict.RequiredInstead, &core::agent_profile::Id);
				if (found != profiles.end()) {
					required = QString::fromStdString(found->DisplayName);
				}
			}
			return required.isEmpty() ? QObject::tr("This pull request's host requires a different agent.") : QObject::tr("This pull request's host requires %1.").arg(required);
		}
		case refusal::profile_invalid: return QObject::tr("This agent's settings can't be used. Edit it in Settings › Agents.");
		case refusal::profile_unknown: return QObject::tr("This agent isn't set up in this app.");
		case refusal::none:            break;
		}
		return QObject::tr("Not allowed for this pull request's host.");
	}

	auto setup_failure_words(const core::agent_setup_failure aFailure, const QString& aAgent, const QString& aDetail) -> QString
	{
		using failure = core::agent_setup_failure;
		switch (aFailure) {
		case failure::agent_not_found:       return QObject::tr("%1 isn't where it was found any more. Look again, or choose its program in Settings.").arg(aAgent);
		case failure::program_refused:       return QObject::tr("%1's program can't be used: %2").arg(aAgent, aDetail.isEmpty() ? QObject::tr("it is not an absolute path to a file this account can run.") : aDetail);
		case failure::no_program_chosen:     return QObject::tr("Choose the program for %1 in Settings first.").arg(aAgent);
		case failure::not_signed_in:         return QObject::tr("%1 isn't signed in. Sign in from a terminal, then check again.").arg(aAgent);
		case failure::failed_to_start:       return QObject::tr("%1 didn't start.").arg(aAgent) + (aDetail.isEmpty() ? QString{ } : QStringLiteral(" ") + aDetail);
		case failure::status_unreadable:     return QObject::tr("%1 answered, but not in a way BetterPullReview can read. Check again, or show the details.").arg(aAgent);
		case failure::timed_out:             return QObject::tr("%1 didn't answer within 15 seconds. Check again.").arg(aAgent);
		case failure::workspace_unavailable: return QObject::tr("The agent's workspace could not be made.");
		case failure::settings_unreadable:
			return QObject::tr("Your saved agents couldn't be read from %1, so no agent was checked. Open Settings › Agents for what to do.")
				.arg(aDetail.isEmpty() ? QObject::tr("this profile's agent settings file") : QDir::toNativeSeparators(aDetail));
		// [[BPR-2305]]. Which way instructions reach a custom Codex.
		case failure::instructions_dropped:
			return QObject::tr("%1 ignored BetterPullReview's instructions given as developer instructions, and followed them at the start of the prompt. Its launcher may set its own. Switch Instructions to At the start of the prompt.").arg(aAgent);
		case failure::instructions_not_followed:
			return QObject::tr("%1 answered, but followed BetterPullReview's instructions neither as developer instructions nor at the start of the prompt. Show the details for its answer.").arg(aAgent);
		case failure::output_unreadable:
			return QObject::tr("%1 answered, but not as Codex's JSON lines. If its program is a launcher that runs Codex in a terminal, update the launcher to a version that passes Codex's output through.").arg(aAgent)
				+ (aDetail.startsWith(QStringLiteral("version: ")) ? QStringLiteral(" ") + QObject::tr("Its check says it is %1.").arg(aDetail.section(QLatin1Char{ '\n' }, 0, 0).mid(9).left(120)) : QString{ });
		case failure::working_directory_mismatch: {
			auto reported = QString{ };
			for (const auto& part : aDetail.split(QLatin1Char{ '\n' })) {
				if (part.startsWith(QStringLiteral("reported_cwd: "))) {
					reported = part.mid(14).left(240);
					break;
				}
			}
			return reported.isEmpty()
				? QObject::tr("%1's startup report did not confirm its working folder. Configure its launcher to report the working directory BetterPullReview sets.").arg(aAgent)
				: QObject::tr("%1 started in \"%2\" instead of the folder BetterPullReview gave it, so it won't be able to read a pull request's code. Configure its launcher to use the working directory BetterPullReview sets.").arg(aAgent, reported);
		}
		// RFC-BPR-0131 ([[BPR-2422]]).
		case failure::unsupported_version:
			// RFC-BPR-0131 ([[BPR-2427]]). Installed, but not qualified for
			// review here: the Check started no `agy acp`.
			if (aDetail.startsWith(QStringLiteral("qualification: "))) {
				const auto version = aDetail.mid(15).left(64);
				return (version == QStringLiteral("unknown") ? QObject::tr("This version of %1 hasn't been qualified for review on this computer yet.").arg(aAgent)
															 : QObject::tr("%1 %2 hasn't been qualified for review on this computer yet.").arg(aAgent, version))
					+ QStringLiteral(" ") + QObject::tr("BetterPullReview doesn't start it, and sends it nothing, until a release qualifies it.");
			}
			return QObject::tr("%1 is a version BetterPullReview doesn't support. Update it, then check again.").arg(aAgent) + (aDetail.isEmpty() ? QString{ } : QStringLiteral(" ") + aDetail);
		}
		return { };
	}

	auto setup_agent_name(const application::agent_setup_projection& aSetup, const core::setup_agent aAgent) -> QString
	{
		const auto& preferences = aSetup.Preferences;
		const auto  found       = std::ranges::find(preferences.Agents, preferences.PreferredAgent, &core::agent_entry::Id);
		if (preferences.PreferredAgent != 0U && found != preferences.Agents.end() && core::setup_agent_of(found->Protocol) == aAgent) {
			return text_of(found->Name);
		}
		if (const auto named = aSetup.Names.find(aAgent); named != aSetup.Names.end()) {
			return text_of(named->second);
		}
		return plain(aAgent);
	}

	namespace {
		/// [[BPR-2320]]. The entry the running check is on, else the one
		/// whose result is shown.
		[[nodiscard]] auto checked_entry(const application::agent_setup_projection& aSetup) -> const core::agent_entry*
		{
			const auto id = aSetup.Checking ? aSetup.CheckingEntry : aSetup.CheckedEntry;
			if (!id) {
				return nullptr;
			}
			const auto& agents = aSetup.Preferences.Agents;
			const auto  found  = std::ranges::find(agents, *id, &core::agent_entry::Id);
			return found == agents.end() ? nullptr : &*found;
		}

		/// [[BPR-2320]]. What a custom entry's check ran: the step that
		/// failed before its probe, else the last step its settings ask for.
		[[nodiscard]] auto custom_step(const application::agent_setup_projection& aSetup, const core::agent_entry& aEntry) -> application::agent_check_step
		{
			using step = application::agent_check_step;
			if (aSetup.State.AgentCheck.State == core::setup_check_state::failed && !aSetup.Checking && (aSetup.CheckStep == step::program || aSetup.CheckStep == step::check_command)) {
				return aSetup.CheckStep;
			}
			return aEntry.Protocol == core::agent_protocol::codex_jsonl_exec  ? step::instructions_probe
				: aEntry.Protocol == core::agent_protocol::claude_stream_json ? step::protocol_probe
				: aEntry.CheckArguments.empty()                               ? step::program
																			  : step::check_command;
		}
	} // namespace

	auto check_sign_in_command(const application::agent_setup_projection& aSetup) -> QString
	{
		if (aSetup.Checking || aSetup.State.AgentCheck.Failure != core::agent_setup_failure::not_signed_in) {
			return { };
		}
		const auto* const entry = checked_entry(aSetup);
		if (aSetup.CheckedEntry && entry == nullptr) {
			return { };
		}
		auto agent = aSetup.State.Chosen ? aSetup.State.Chosen : aSetup.Preferences.Chosen;
		if (entry != nullptr) {
			agent = core::setup_agent_of(entry->Protocol);
		} else if (aSetup.CheckStep == application::agent_check_step::acp_session) {
			agent = core::setup_agent::antigravity_cli;
		}
		if (agent == core::setup_agent::antigravity_cli && aSetup.SeparateAntigravityLogin) {
			return text_of(application::separate_antigravity_login(aSetup, aSetup.CheckedEntry));
		}
		return agent ? sign_in_command(*agent) : QString{ };
	}

	auto checked_agent_name(const application::agent_setup_projection& aSetup, const QString& aFallback) -> QString
	{
		const auto* const entry = checked_entry(aSetup);
		return entry != nullptr ? text_of(entry->Name) : aFallback;
	}

	auto agent_check_words(const application::agent_setup_projection& aSetup, const QString& aAgent) -> QString
	{
		using step              = application::agent_check_step;
		const auto* const entry = checked_entry(aSetup);
		const auto        name  = entry != nullptr ? text_of(entry->Name) : aAgent;
		// RFC-BPR-0131 ([[BPR-2426]]). What Antigravity's check shows: a session opens.
		if ((entry != nullptr && entry->Protocol == core::agent_protocol::antigravity_acp) || (entry == nullptr && aSetup.CheckStep == step::acp_session)) {
			return QObject::tr("%1 opens a session").arg(name);
		}
		if (entry != nullptr && !entry->Preset) {
			switch (custom_step(aSetup, *entry)) {
			case step::instructions_probe:
				return aSetup.State.AgentCheck.State == core::setup_check_state::passed && aSetup.VerifiedWorkingDirectoryEntry != entry->Id
					? QObject::tr("%1's instructions reach the model. Working folder unverified.").arg(name)
					: QObject::tr("%1's instructions reach the model").arg(name);
			case step::protocol_probe: return QObject::tr("%1 answers in Claude Code's stream JSON").arg(name);
			case step::check_command:  return QObject::tr("%1's check command passes").arg(name);
			case step::unknown:
			case step::sign_in:
			case step::acp_session:
			case step::program:        break;
			}
			return QObject::tr("%1's program can run").arg(name);
		}
		if (entry != nullptr) {
			return entry->Preset == core::setup_agent::plain_text_harness                ? QObject::tr("%1 is available").arg(name)
				: aSetup.ChecksWrapper && entry->Id == aSetup.Preferences.PreferredAgent ? QObject::tr("Claude process wrapper reports signed in")
																						 : QObject::tr("%1 is signed in").arg(name);
		}
		return !aSetup.ChecksSignIn ? QObject::tr("%1 is available").arg(name)
			: aSetup.ChecksWrapper  ? QObject::tr("Claude process wrapper reports signed in")
									: QObject::tr("%1 is signed in").arg(name);
	}

	auto agent_check_failure_words(const application::agent_setup_projection& aSetup, const QString& aFallback) -> QString
	{
		using step     = application::agent_check_step;
		using failure  = core::agent_setup_failure;
		const auto& at = aSetup.State.AgentCheck;
		if (!at.Failure) {
			return { };
		}
		const auto* const entry  = checked_entry(aSetup);
		const auto        name   = entry != nullptr ? text_of(entry->Name) : aFallback;
		const auto        detail = text_of(core::plain_terminal_text(aSetup.CheckDetail));
		const auto        output = [&detail] { return detail.isEmpty() ? QString{ } : QStringLiteral(" ") + detail; };
		// RFC-BPR-0131 ([[BPR-2426]]). Antigravity's sign-in is its own, done
		// outside BetterPullReview; an answer it cannot use is a protocol error.
		if ((entry != nullptr && entry->Protocol == core::agent_protocol::antigravity_acp) || aSetup.CheckStep == step::acp_session) {
			switch (*at.Failure) {
			case failure::not_signed_in:
				if (aSetup.SeparateAntigravityLogin) {
					return check_sign_in_command(aSetup).isEmpty()
						? QObject::tr("Check Antigravity again to get the sign-in command for this profile.")
						: QObject::tr("Sign in for BetterPullReview. Copy the command into a terminal and sign in once for this profile. Then check again. Your usual Antigravity sign-in stays separate.");
				}
				// [[BPR-2429]]. The host names the exact command for the folder
				// the review uses.
				if (detail.startsWith(QStringLiteral("sign in: "))) {
					return QObject::tr("%1 isn't signed in. In Terminal, run %2 and sign in with Google, then check again.").arg(name, detail.section(QLatin1Char{ '\n' }, 0, 0).mid(9));
				}
				return QObject::tr("%1 isn't signed in. In a terminal, run agy or agy acp --login to sign in, then check again.").arg(name);
			case failure::status_unreadable: return QObject::tr("%1 started, but its session answered in a way BetterPullReview can't use. Show the details, update Antigravity CLI, then check again.").arg(name);
			default:                         break;
			}
			return setup_failure_words(*at.Failure, name, detail);
		}
		if (entry == nullptr || entry->Preset) {
			return setup_failure_words(*at.Failure, name, detail);
		}
		// [[BPR-2320]]. A custom check says which of its steps failed.
		const auto ran = aSetup.CheckStep;
		if (ran == step::check_command) {
			switch (*at.Failure) {
			case failure::failed_to_start:   return QObject::tr("%1's check command didn't start.").arg(name) + output();
			case failure::status_unreadable: return QObject::tr("%1's check command failed. Show the details for what it printed.").arg(name);
			case failure::timed_out:         return QObject::tr("%1's check command didn't finish within 15 seconds. Check again.").arg(name);
			default:                         break;
			}
		}
		if (ran == step::instructions_probe || ran == step::protocol_probe) {
			const auto probe = ran == step::instructions_probe ? QObject::tr("%1's instructions probe").arg(name) : QObject::tr("%1's test turn").arg(name);
			switch (*at.Failure) {
			case failure::failed_to_start: return QObject::tr("%1 didn't start.").arg(probe) + output();
			case failure::timed_out:       return QObject::tr("%1 got no answer within 2 minutes. Check again.").arg(probe);
			default:                       break;
			}
		}
		if (*at.Failure == failure::output_unreadable && entry->Protocol == core::agent_protocol::claude_stream_json) {
			const auto line = [&detail](const QString& aPrefix) {
				for (const auto& part : detail.split(QLatin1Char{ '\n' })) {
					if (part.startsWith(aPrefix)) {
						return part.mid(aPrefix.size()).left(120);
					}
				}
				return QString{ };
			};
			auto words = QObject::tr("%1 answered, but not in Claude Code's stream JSON. If its program opens a window, choose the launcher's command-line program instead.").arg(name);
			if (const auto wrote = line(QStringLiteral("wrote: ")); !wrote.isEmpty()) {
				words += QStringLiteral(" ") + (wrote == QStringLiteral("nothing") ? QObject::tr("It wrote nothing.") : QObject::tr("Its first line: %1").arg(wrote));
			}
			if (const auto version = line(QStringLiteral("version: ")); !version.isEmpty()) {
				words += QStringLiteral(" ") + QObject::tr("Its check says it is %1.").arg(version);
			}
			return words;
		}
		return setup_failure_words(*at.Failure, name, detail);
	}

	auto setup_passed_colour(const QPalette& aPalette) -> QColor { return aPalette.color(QPalette::Window).lightness() < 128 ? QColor{ 0x3F, 0xB9, 0x50 } : QColor{ 0x1A, 0x7F, 0x37 }; }
	auto setup_failed_colour(const QPalette& aPalette) -> QColor { return aPalette.color(QPalette::Window).lightness() < 128 ? QColor{ 0xF8, 0x51, 0x49 } : QColor{ 0xCF, 0x22, 0x2E }; }

	auto setup_check_mark(const core::setup_check_state aState, const QPalette& aPalette) -> std::pair<QString, QColor>
	{
		switch (aState) {
		case core::setup_check_state::not_run: break;
		case core::setup_check_state::running: return { QString{ QChar{ 0x25D4 } }, aPalette.color(QPalette::Highlight) };
		case core::setup_check_state::passed:  return { QString{ QChar{ 0x2713 } }, passed_colour(aPalette) };
		case core::setup_check_state::failed:  return { QString{ QChar{ 0x2715 } }, failed_colour(aPalette) };
		}
		return { QString{ QChar{ 0x25CB } }, aPalette.color(QPalette::PlaceholderText) };
	}

	agent_setup_view::agent_setup_view(QWidget* aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("agentSetup"));
		setAccessibleName(tr("Set up an agent"));
		auto* const outer = new QVBoxLayout{ this };
		outer->setContentsMargins(0, 0, 0, 0);
		auto* const scroll = new QScrollArea{ this };
		scroll->setObjectName(QStringLiteral("agentSetupScroll"));
		scroll->setWidgetResizable(true);
		scroll->setFrameShape(QFrame::NoFrame);
		scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		auto* const content = new QWidget{ scroll };
		auto* const column  = new QVBoxLayout{ content };
		column->setContentsMargins(16, 14, 16, 12);
		column->setSpacing(10);
		Title = new QLabel{ tr("Set up an agent"), content };
		Title->setObjectName(QStringLiteral("agentSetupTitle"));
		auto heading = Title->font();
		heading.setPointSizeF(heading.pointSizeF() * 1.25);
		heading.setWeight(QFont::DemiBold);
		Title->setFont(heading);
		column->addWidget(Title);
		Intro = muted(tr("Ask an agent you already use about this pull request. It runs on this computer with its own sign-in, in its own copy of the pull request at its head. Nothing it says is published unless you make it a comment."), content);
		Intro->setObjectName(QStringLiteral("agentSetupIntro"));
		column->addWidget(Intro);
		Steps = new QVBoxLayout{ };
		Steps->setSpacing(8);
		column->addLayout(Steps);
		// [[BPR-2256]], owner amendment 2026-11-18 ("If we can't get past
		// step 1 then the whole drawer should just be in a loading state"):
		// until the pull request's host policy is known, one quiet line and
		// a busy bar, and nothing that could read as an agent refused.
		Loading = new QWidget{ content };
		Loading->setObjectName(QStringLiteral("agentSetupLoading"));
		{
			auto* const lines = new QVBoxLayout{ Loading };
			lines->setContentsMargins(0, 24, 0, 0);
			lines->setSpacing(8);
			auto* const busy = new QProgressBar{ Loading };
			busy->setObjectName(QStringLiteral("agentSetupLoadingBar"));
			busy->setRange(0, 0);
			busy->setTextVisible(false);
			busy->setMaximumWidth(120);
			lines->addWidget(busy, 0, Qt::AlignHCenter);
			auto* const said = muted(agent_verdict_words({ }, false), Loading);
			said->setObjectName(QStringLiteral("agentSetupLoadingText"));
			said->setAlignment(Qt::AlignHCenter);
			lines->addWidget(said);
			Loading->setAccessibleName(said->text());
		}
		Loading->hide();
		column->addWidget(Loading);
		column->addStretch(1);
		scroll->setWidget(content);
		outer->addWidget(scroll, 1);

		auto* const footer = new QWidget{ this };
		Footer             = footer;
		footer->setObjectName(QStringLiteral("agentSetupFooter"));
		auto* const row = new QHBoxLayout{ footer };
		row->setContentsMargins(12, 6, 12, 8);
		row->addStretch(1);
		auto* const settings = link_button(tr("Agent settings"), footer, QStringLiteral("agentSetupSettings"));
		connect(settings, &QPushButton::clicked, this, [this] {
			if (Intents.OpenSettings) {
				Intents.OpenSettings();
			}
		});
		row->addWidget(settings);
		outer->addWidget(footer);
		rebuild();
	}

	void agent_setup_view::set_intents(agent_setup_intents aIntents) { Intents = std::move(aIntents); }

	void agent_setup_view::set_change_observer(std::function<void()> aObserver) { Changed = std::move(aObserver); }

	void agent_setup_view::present(const application::agent_setup_projection& aSetup, const application::clone_link_projection& aClones, const agent_setup_facts& aFacts)
	{
		if (Setup.CheckDetail != aSetup.CheckDetail || aSetup.State.AgentCheck.State != core::setup_check_state::failed) {
			AgentDetailsOpen = false;
		}
		if (Setup.WorkspaceDetail != aSetup.WorkspaceDetail || aSetup.State.WorkspaceCheck.State != core::setup_check_state::failed) {
			WorkspaceLogOpen = false;
		}
		Setup  = aSetup;
		Clones = aClones;
		Facts  = aFacts;
		// The setup shows once the host knows a step is missing: the agents
		// were looked for, and the repository's stored link has been read and
		// checked again.
		const auto known   = Setup.Detected && Clones.Loaded && !Clones.Verifying;
		const auto missing = Setup.Step == core::setup_step::agent || Setup.Step == core::setup_step::repository;
		if (known && missing) {
			Active = true;
		}
		if (Active && Setup.Step == core::setup_step::ready && !Editing) {
			Active = false;
			Ready  = true;
		}
		if (Editing && *Editing == core::setup_step::agent && Picked && Setup.State.Chosen == Picked && (PickedEntry == 0U || Setup.Preferences.PreferredAgent == PickedEntry)) {
			Editing.reset();
		}
		if (Editing && *Editing == core::setup_step::repository && Setup.State.RepositoryChosen && Clones.Linked) {
			Editing.reset();
		}
		rebuild();
		if (Changed) {
			Changed();
		}
	}

	void agent_setup_view::begin(const core::setup_step aStep)
	{
		Active  = true;
		Ready   = false;
		Editing = aStep == core::setup_step::ready ? std::optional<core::setup_step>{ } : std::optional{ aStep };
		Picked.reset();
		PickedEntry = 0U;
		rebuild();
		if (Changed) {
			Changed();
		}
	}

	auto agent_setup_view::take_ready() -> bool { return std::exchange(Ready, false); }

	auto agent_setup_view::agent_name() const -> QString { return Setup.State.Chosen ? name_for(*Setup.State.Chosen) : tr("The agent"); }

	auto agent_setup_view::name_for(const core::setup_agent aAgent) const -> QString { return setup_agent_name(Setup, aAgent); }

	void agent_setup_view::set_entry_editor(agent_entry_editor aEditor) { Editor = std::move(aEditor); }

	void agent_setup_view::add_custom_agent()
	{
		if (!Editor || !Intents.AddCustomAgent) {
			return;
		}
		if (auto entry = Editor(core::agent_entry{ }, this)) {
			Intents.AddCustomAgent(std::move(*entry));
		}
	}

	auto agent_setup_view::workspace_words() const -> QString
	{
		if (Clones.Linked && !Clones.Linked->PrivateCopy) {
			// [[BPR-1879]]. The clone BetterPullReview keeps is named as such.
			return Clones.Linked->Managed ? tr("a workspace with the history of the clone BetterPullReview keeps, at %1").arg(text_of(Facts.Head))
										  : tr("a workspace with the history of %1 at %2").arg(shown_path(Clones.Linked->Path), text_of(Facts.Head));
		}
		return Facts.Sparse ? tr("only this pull request's files at %1").arg(text_of(Facts.Head)) : tr("the files BetterPullReview has at %1").arg(text_of(Facts.Head));
	}

	auto agent_setup_view::ready_title() const -> QString { return tr("%1 is ready").arg(agent_name()); }

	auto agent_setup_view::ready_text() const -> QString
	{
		const auto& version  = Setup.State.AgentCheck.Version;
		const auto  signedIn = !Setup.ChecksSignIn ? tr("Program check passed.") : version.empty() ? tr("Signed in.")
																								   : tr("Signed in, version %1.").arg(text_of(version));
		auto        where    = workspace_words();
		if (!where.isEmpty()) {
			where[0] = where[0].toUpper();
		}
		return signedIn + QStringLiteral(" ") + tr("Works in %1.").arg(workspace_words());
	}

	auto agent_setup_view::step_text() const -> QString
	{
		auto       text    = QString{ };
		const auto collect = [&text](const QObject* aObject, const auto& aSelf) -> void {
			for (const auto* const child : aObject->children()) {
				if (const auto* const label = qobject_cast<const QLabel*>(child); label != nullptr && !label->text().isEmpty()) {
					text += label->text() + QLatin1Char{ '\n' };
				}
				if (const auto* const button = qobject_cast<const QPushButton*>(child); button != nullptr && !button->text().isEmpty()) {
					text += QStringLiteral("[") + button->text() + QStringLiteral("]\n");
				}
				aSelf(child, aSelf);
			}
		};
		collect(this, collect);
		return text;
	}

	void agent_setup_view::rebuild()
	{
		// RFC-BPR-0136 ([[BPR-2539]]). A folder typed into the link card
		// stays, cursor and focus too, when the setup is presented again.
		if (auto* const folder = findChild<QLineEdit*>(QStringLiteral("agentSetupFolderPath")); folder != nullptr && folder->isModified()) {
			detail::keep_line(KeptFolder, folder, *this);
		}
		while (auto* const item = Steps->takeAt(0)) {
			if (auto* const widget = item->widget()) {
				// Out of the view at once, so nothing finds a step that is
				// gone; deleted once any press inside it has returned.
				widget->hide();
				widget->setParent(nullptr);
				widget->deleteLater();
			}
			delete item;
		}
		const auto current = Setup.Step == core::setup_step::ready ? core::setup_step::check : Setup.Step;
		Open               = Editing.value_or(current);
		// [[BPR-2256]]. No host policy yet: the loading state alone.
		const auto loading = Setup.PolicyPending;
		Loading->setVisible(loading);
		Title->setVisible(!loading);
		Intro->setVisible(!loading);
		Footer->setVisible(!loading);
		setAccessibleName(loading ? Loading->accessibleName() : tr("Set up an agent"));
		if (loading) {
			detail::drop_line(KeptFolder);
			return;
		}
		struct step
		{
			core::setup_step Step;
			QString          Title;
			QString          Summary;
		};
		// [[BPR-1879]], owner look v006. A review that holds every file needs
		// no clone, so with none linked it says whose files the agent uses.
		const auto unlinked   = Facts.Sparse ? tr("This pull request only") : tr("Files BetterPullReview has");
		const auto repository = Clones.Linked ? (Clones.Linked->PrivateCopy ? unlinked : (Clones.Linked->Managed ? tr("Kept by BetterPullReview") : shown_path(Clones.Linked->Path)))
											  : (Facts.Sparse ? QString{ } : unlinked);
		const auto steps      = std::array{
			step{ core::setup_step::agent, tr("Agent"), Setup.State.Chosen ? name_for(*Setup.State.Chosen) : QString{ } },
			step{ core::setup_step::repository, tr("Repository"), repository },
			step{ core::setup_step::check, tr("Check it works"), QString{ } },
			step{ core::setup_step::ready, tr("Ready"), QString{ } },
		};
		for (auto index = std::size_t{ 0U }; index < steps.size(); ++index) {
			const auto& item  = steps[index];
			const auto  order = static_cast<int>(item.Step);
			const auto  done  = order < static_cast<int>(current) || (item.Step == core::setup_step::check && Setup.Step == core::setup_step::ready);
			const auto  open  = item.Step == Open;
			auto* const block = new QWidget{ this };
			block->setObjectName(QStringLiteral("agentSetupStep%1").arg(index + 1U));
			auto* const blockColumn = new QVBoxLayout{ block };
			blockColumn->setContentsMargins(0, 0, 0, 0);
			blockColumn->setSpacing(6);
			auto* const headerRow = new step_header{ block };
			headerRow->setObjectName(QStringLiteral("agentSetupStepHeader"));
			auto* const header = new QHBoxLayout{ headerRow };
			header->setContentsMargins(0, 2, 0, 2);
			header->setSpacing(10);
			header->addWidget(new step_marker{ order + 1, done && !open ? step_marker::state::done : open ? step_marker::state::open
																										  : step_marker::state::ahead,
											   block });
			auto* const name = new QLabel{ item.Title, block };
			auto        bold = name->font();
			bold.setWeight(QFont::DemiBold);
			name->setFont(bold);
			if (!open && !done) {
				name->setForegroundRole(QPalette::PlaceholderText);
			}
			header->addWidget(name);
			if (done && !open && !item.Summary.isEmpty()) {
				auto* const summary = muted(item.Summary, block);
				summary->setWordWrap(false);
				summary->setObjectName(QStringLiteral("agentSetupSummary"));
				// A long path gives way to Change rather than widening the step.
				summary->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
				summary->setToolTip(item.Summary);
				header->addWidget(summary, 1);
			} else {
				header->addStretch(1);
			}
			if (done && !open && item.Step != core::setup_step::check && item.Step != core::setup_step::ready) {
				auto* const change = link_button(tr("Change"), block, QStringLiteral("agentSetupChange"));
				change->setAccessibleName(tr("Change the %1").arg(item.Title.toLower()));
				const auto target = item.Step;
				connect(change, &QPushButton::clicked, this, [this, target] {
					Editing = target;
					Picked.reset();
					PickedEntry = 0U;
					PickedClone.reset();
					if (target == core::setup_step::repository && Intents.FindClones) {
						Intents.FindClones();
					}
					rebuild();
				});
				header->addWidget(change);
			}
			// A step reached and not open opens from its header: the current
			// step closes any Change, an earlier one is changed.
			const auto reached = order <= static_cast<int>(current) && item.Step != core::setup_step::ready;
			if (reached && !open) {
				const auto target   = item.Step;
				headerRow->Activate = [this, target, current] {
					if (target == current) {
						Editing.reset();
					} else {
						Editing = target;
						if (target == core::setup_step::repository && Intents.FindClones) {
							Intents.FindClones();
						}
					}
					Picked.reset();
					PickedEntry = 0U;
					rebuild();
				};
				headerRow->setToolTip(target == current ? tr("Continue setting up") : tr("Change this step"));
			}
			headerRow->settle();
			blockColumn->addWidget(headerRow);
			if (open) {
				auto* const body       = new QWidget{ block };
				auto* const bodyColumn = new QVBoxLayout{ body };
				bodyColumn->setContentsMargins(34, 0, 0, 4);
				bodyColumn->setSpacing(8);
				switch (item.Step) {
				case core::setup_step::agent:      build_agent(*bodyColumn); break;
				case core::setup_step::repository: build_repository(*bodyColumn); break;
				case core::setup_step::check:      build_check(*bodyColumn); break;
				case core::setup_step::ready:      break;
				}
				// [[BPR-1879]], owner look v006: the Repository step searches the
				// clone folders itself, so only the Agent step has a search link.
				if (item.Step == core::setup_step::agent) {
					const auto  agents = item.Step == core::setup_step::agent;
					auto* const rescan = link_button(agents ? tr("Find agents again") : tr("Find matching clones"), body,
													 agents ? QStringLiteral("agentSetupFindAgents") : QStringLiteral("agentSetupFindClones"));
					rescan->setAccessibleName(rescan->text());
					rescan->setToolTip(agents ? tr("Search this computer for agent programs again. No agent runs.")
											  : tr("Search your clone folders for this repository again. No Git command runs."));
					rescan->setEnabled(agents ? !Setup.Detecting : !Clones.Discovering && !Clones.Verifying);
					const auto dispatch = agents ? Intents.FindAgents : Intents.FindClones;
					connect(rescan, &QPushButton::clicked, this, [dispatch] { if (dispatch) { dispatch(); } });
					bodyColumn->addWidget(rescan, 0, Qt::AlignLeft);
				}
				blockColumn->addWidget(body);
			}
			Steps->addWidget(block);
		}
		// A kept folder line the new steps have no place for goes.
		detail::drop_line(KeptFolder);
	}

	void agent_setup_view::build_agent(QVBoxLayout& aBody)
	{
		auto* const parent = aBody.parentWidget();
		if (!Setup.Detected || Setup.Detecting) {
			aBody.addWidget(muted(tr("Looking for agents on this computer…"), parent));
			return;
		}
		// Owner report: the cards are the agent list as it is now, so an agent
		// added, edited or removed in Settings shows here at once.
		const auto& choices = Setup.Choices;
		if (choices.empty()) {
			auto* const none = words(tr("No agent found on this computer"), parent);
			none->setObjectName(QStringLiteral("agentSetupNoneFound"));
			auto bold = none->font();
			bold.setWeight(QFont::DemiBold);
			none->setFont(bold);
			aBody.addWidget(none);
			auto searched = QStringList{ };
			for (const auto agent : Setup.Searched) {
				if (agent != core::setup_agent::plain_text_harness) {
					searched << plain(agent);
				}
			}
			// [[BPR-2426]]. "A and B", or "A, B and C".
			auto named = searched.size() < 2 ? searched.join(QString{ }) : QStringList{ searched.mid(0, searched.size() - 1) }.join(tr(", ")) + tr(" and ") + searched.back();
			aBody.addWidget(muted(tr("Looked for %1 on PATH and in the usual install folders. Nothing was run.").arg(named), parent));
			auto* const installs = new QHBoxLayout{ };
			// RFC-BPR-0131 ([[BPR-2426]]). Antigravity CLI after Claude Code and Codex.
			for (const auto& [label, agent, name] : { std::tuple{ tr("Install Claude Code"), core::setup_agent::claude_code, QStringLiteral("agentSetupInstallClaude") },
													  std::tuple{ tr("Install Codex"), core::setup_agent::codex, QStringLiteral("agentSetupInstallCodex") },
													  std::tuple{ tr("Install Antigravity CLI"), core::setup_agent::antigravity_cli, QStringLiteral("agentSetupInstallAntigravity") } }) {
				auto* const button = new quiet_push_button{ label, parent };
				button->setObjectName(name);
				const auto target = agent;
				connect(button, &QPushButton::clicked, this, [this, target] {
					if (Intents.OpenInstallPage) {
						Intents.OpenInstallPage(target);
					}
				});
				installs->addWidget(button);
			}
			installs->addStretch(1);
			aBody.addLayout(installs);
			// Owner amendment 2026-10-23: a wrapper of the reviewer's own is a
			// custom agent, described here and added to the list.
			auto* const chosen = link_button(tr("Custom agent…"), parent, QStringLiteral("agentSetupCustomAgent"));
			chosen->setToolTip(tr("Use a program of your own, such as a wrapper, with fixed arguments"));
			connect(chosen, &QPushButton::clicked, this, [this] { add_custom_agent(); });
			aBody.addWidget(chosen, 0, Qt::AlignLeft);
			return;
		}
		for (const auto& choice : choices) {
			const auto  available = choice.Verdict.Permitted && choice.How.has_value();
			const auto  name      = text_of(choice.Name);
			auto* const card      = new choice_card{ parent };
			card->setObjectName(QStringLiteral("agentSetupAgentRow"));
			card->Chosen     = Picked ? *Picked == choice.Agent && PickedEntry == choice.Entry : choice.Chosen;
			card->Disabled   = !available;
			auto* const grid = new QHBoxLayout{ card };
			grid->setContentsMargins(12, 10, 12, 10);
			grid->setSpacing(10);
			auto* const radio = new QRadioButton{ card };
			radio->setObjectName(QStringLiteral("agentSetupAgentChoice"));
			radio->setChecked(card->Chosen);
			radio->setEnabled(available);
			radio->setAccessibleName(name);
			grid->addWidget(radio, 0, Qt::AlignTop);
			auto* const lines = new QVBoxLayout{ };
			lines->setSpacing(2);
			auto* const title = words(name, card);
			auto        bold  = title->font();
			bold.setWeight(QFont::DemiBold);
			title->setFont(bold);
			lines->addWidget(title);
			if (!choice.Path.empty()) {
				auto* const path = words(shown_path(choice.Path), card);
				path->setFont(code_font(font()));
				path->setToolTip(text_of(choice.Path));
				lines->addWidget(path);
			}
			auto how = tr("Not found on this computer.");
			if (choice.How) {
				switch (*choice.How) {
				case core::agent_found_how::on_path:       how = tr("Found on PATH."); break;
				case core::agent_found_how::usual_folder:  how = tr("Found in a usual install folder."); break;
				case core::agent_found_how::saved_program: how = choice.Agent == core::setup_agent::claude_code ? tr("Your process wrapper.") : tr("The program you chose."); break;
				}
			}
			// [[BPR-2256]]. Waiting, or the refusal's own reason.
			if (!choice.Verdict.Permitted) {
				how = agent_verdict_words(choice.Verdict, !Setup.PolicyPending);
			}
			lines->addWidget(muted(how, card));
			grid->addLayout(lines, 1);
			const auto agent = choice.Agent;
			const auto entry = choice.Entry;
			const auto taken = choice.Chosen;
			card->Activate   = [this, agent, entry, taken] {
				Picked      = agent;
				PickedEntry = entry;
				if (taken) {
					// The agent already chosen: keep it and go on.
					Editing.reset();
					rebuild();
					return;
				}
				if (entry != 0U) {
					if (Intents.ChooseEntry) {
						Intents.ChooseEntry(entry);
					}
				} else if (Intents.Choose) {
					Intents.Choose(agent);
				}
			};
			card->setAccessibleName(name);
			card->settle();
			aBody.addWidget(card);
		}
		// Owner look v002 ("If I click change on agent it really makes me
		// change it"): changing is optional; the agent already chosen stays a
		// choice and Continue goes on with it.
		if (Editing == core::setup_step::agent && Setup.State.Chosen) {
			auto* const keep = primary_button(tr("Continue with %1").arg(name_for(*Setup.State.Chosen)), parent, QStringLiteral("agentSetupContinue"));
			connect(keep, &QPushButton::clicked, this, [this] {
				Editing.reset();
				Picked.reset();
				PickedEntry = 0U;
				rebuild();
			});
			aBody.addWidget(keep, 0, Qt::AlignLeft);
		}
		auto* const other = link_button(tr("Custom agent…"), parent, QStringLiteral("agentSetupCustomAgent"));
		other->setToolTip(tr("Use a program of your own, such as a wrapper, with fixed arguments"));
		connect(other, &QPushButton::clicked, this, [this] { add_custom_agent(); });
		aBody.addWidget(other, 0, Qt::AlignLeft);
	}

	/// [[BPR-1750]], [[BPR-1873]], [[BPR-1879]] owner looks v002 to v006. The
	/// Repository step is one choice between cards in order of strength, the
	/// same wherever no clone is linked, sparse or complete:
	///
	/// - **Link your clone**, first, chosen at first, marked Recommended. The
	///   clone folders are searched without being asked (owner, v006: "Choose
	///   its folder" and "Find matching clones" are one intent). Clones found
	///   are offered on the card, the first chosen, and the button links it;
	///   with none, the button is Choose its folder…, Edit clone folders… a
	///   small link; with no folder listed yet, the folder line is on the card
	///   and the button adds it.
	/// - **Keep a clone for me**, second, when the review can (its size, where
	///   it goes).
	/// - The weakest last: a sparse review's This pull request only, or a
	///   complete review's private copy.
	///
	/// One default button acts on the card chosen. Owner look v004: once the
	/// kept clone downloads, its progress and Cancel are the whole step.
	void agent_setup_view::build_repository(QVBoxLayout& aBody)
	{
		auto* const parent = aBody.parentWidget();
		const auto  name   = text_of(Facts.Repository);
		if (!Clones.Repository || name.isEmpty()) {
			aBody.addWidget(muted(tr("Open a pull request to choose the repository the agent reads."), parent));
			return;
		}
		if (Clones.Problem != application::clone_link_problem::none && !Clones.Links.empty() && Clones.Keeping.State != application::managed_clone_state::downloading) {
			const auto* const link = [this]() -> const application::repository_link* {
				for (const auto& candidate : Clones.Links) {
					if (candidate.Owner + "/" + candidate.Name == Facts.Repository && !candidate.PrivateCopy) {
						return &candidate;
					}
				}
				return nullptr;
			}();
			const auto  where   = link != nullptr ? shown_path(link->Path) : tr("The linked folder");
			auto* const problem = words(Clones.Problem == application::clone_link_problem::not_a_clone ? tr("%1 is no longer a clone.").arg(where)
																									   : tr("%1 no longer has a remote for %2.").arg(where, name),
										parent);
			problem->setObjectName(QStringLiteral("agentSetupLinkProblem"));
			aBody.addWidget(problem);
		}
		// The clone folders are searched once the step shows, without a press.
		if (!Clones.Folders.empty() && !Clones.Discovered && !Clones.Discovering && Intents.FindClones && AutoSearched != Facts.Repository) {
			AutoSearched = Facts.Repository;
			QMetaObject::invokeMethod(
				this,
				[this] {
					if (Intents.FindClones) {
						Intents.FindClones();
					}
				},
				Qt::QueuedConnection);
		}
		build_no_clone_choice(aBody);
	}

	void agent_setup_view::build_no_clone_choice(QVBoxLayout& aBody)
	{
		auto* const parent  = aBody.parentWidget();
		const auto  canKeep = Clones.Repository && Clones.Repository->CanKeep && !Clones.ManagedLocation.empty();
		const auto  locale  = QLocale{ };
		// Decimal units, as the Finder shows sizes on macOS.
		const auto amount      = [&locale](const std::uint64_t aBytes) { return locale.formattedDataSize(static_cast<qint64>(std::min<std::uint64_t>(aBytes, std::numeric_limits<qint64>::max())), 0, QLocale::DataSizeSIFormat); };
		const auto approximate = canKeep ? Clones.Repository->ApproximateBytes : std::optional<std::uint64_t>{ };
		const auto downloading = canKeep && Clones.Keeping.State == application::managed_clone_state::downloading;
		const auto failed      = canKeep && Clones.Keeping.State == application::managed_clone_state::failed && Clones.Keeping.Failure;
		auto       pick        = NoClonePick.value_or(no_clone_pick::link);
		if ((pick == no_clone_pick::keep && !canKeep) || (pick == no_clone_pick::pull_request && !Facts.Sparse)) {
			pick = no_clone_pick::link;
		}
		const auto keep         = pick == no_clone_pick::keep;
		const auto link         = pick == no_clone_pick::link;
		const auto chooseFolder = [this] {
			const auto folder = QFileDialog::getExistingDirectory(this, tr("Choose the clone's folder"), QDir::homePath());
			if (!folder.isEmpty() && Intents.ChooseClone) {
				Intents.ChooseClone(QDir::toNativeSeparators(folder).toStdString());
			}
		};

		// One card: a radio, a title, a figure at the right, and its lines.
		const auto card = [parent](const QString& aName, const QString& aTitle, const QString& aFigure, const bool aChosen, std::function<void()> aActivate) {
			auto* const box = new choice_card{ parent };
			box->setObjectName(aName);
			box->Chosen      = aChosen;
			box->Activate    = std::move(aActivate);
			auto* const grid = new QGridLayout{ box };
			grid->setContentsMargins(12, 10, 12, 10);
			grid->setHorizontalSpacing(10);
			grid->setVerticalSpacing(4);
			auto* const radio = new QRadioButton{ box };
			radio->setChecked(aChosen);
			radio->setAccessibleName(aTitle);
			grid->addWidget(radio, 0, 0, Qt::AlignVCenter);
			auto* const title = words(aTitle, box);
			title->setObjectName(aName + QStringLiteral("Title"));
			auto heavy = title->font();
			heavy.setWeight(QFont::DemiBold);
			title->setFont(heavy);
			grid->addWidget(title, 0, 1);
			auto* const figure = new QLabel{ aFigure, box };
			figure->setObjectName(aName + QStringLiteral("Figure"));
			figure->setTextFormat(Qt::PlainText);
			auto tabular = figure->font();
			tabular.setFeature(QFont::Tag{ "tnum" }, 1);
			figure->setFont(tabular);
			grid->addWidget(figure, 0, 2, Qt::AlignRight | Qt::AlignVCenter);
			grid->setColumnStretch(1, 1);
			box->setAccessibleName(aTitle);
			return std::pair{ box, grid };
		};
		const auto fact = [](QWidget* aBox, const QString& aName, const QString& aText) {
			auto* const line = muted(aText, aBox);
			line->setObjectName(aName);
			// Wraps when the Agent tab is narrow, so a card never widens it.
			line->setWordWrap(true);
			return line;
		};
		auto looked = QStringList{ };
		for (const auto& folder : Clones.Folders) {
			looked << shown_path(folder);
		}
		const auto folders = QFontMetrics{ font() }.elidedText(looked.join(QStringLiteral(", ")), Qt::ElideMiddle, 220);

		// 1. Link your clone: recommended, and the clone folders searched.
		auto*      folderLine   = static_cast<QLineEdit*>(nullptr);
		auto*      folderStatus = static_cast<QLabel*>(nullptr);
		const auto noFolders    = Clones.Folders.empty();
		const auto searching    = !noFolders && (Clones.Discovering || !Clones.Discovered);
		const auto found        = !noFolders && !searching && !Clones.Matches.empty();
		if (!downloading) {
			const auto choose = [this] {
				NoClonePick = no_clone_pick::link;
				rebuild();
			};
			auto [box, grid]    = card(QStringLiteral("agentSetupLinkCard"), tr("Link your clone"), tr("Recommended"), link, choose);
			auto* const advised = box->findChild<QLabel*>(QStringLiteral("agentSetupLinkCardFigure"));
			advised->setForegroundRole(QPalette::Highlight);
			auto row = 1;
			if (noFolders) {
				grid->addWidget(fact(box, QStringLiteral("agentSetupNoFolders"), tr("Add the folder your clones are in")), row++, 1, 1, 2);
				// Owner looks v003 and v004 on BPR-1753: one folder, typed or
				// browsed, the likeliest found already in the line.
				auto* const line = new QHBoxLayout{ };
				line->setSpacing(6);
				folderLine = detail::adopt_line(KeptFolder, *box, *this);
				if (folderLine == nullptr) {
					folderLine = new QLineEdit{ box };
					folderLine->setObjectName(QStringLiteral("agentSetupFolderPath"));
					folderLine->setPlaceholderText(QDir::toNativeSeparators(QStringLiteral("~/Documents/GitHub")));
					folderLine->setAccessibleName(tr("The folder your clones are in"));
					if (!Clones.Suggestions.empty()) {
						folderLine->setText(shown_path(Clones.Suggestions.front()));
					}
				}
				if (!Clones.Suggestions.empty()) {
					folderLine->setToolTip(tr("Found on this computer: %1").arg(text_of(Clones.Suggestions.front())));
				}
				line->addWidget(folderLine, 1);
				detail::show_kept(*folderLine);
				auto* const browse = new quiet_push_button{ tr("Browse…"), box };
				browse->setObjectName(QStringLiteral("agentSetupFolderBrowse"));
				connect(browse, &QPushButton::clicked, this, [this, edit = folderLine] {
					const auto folder = QFileDialog::getExistingDirectory(this, tr("Choose the folder your clones are in"), QDir::homePath());
					if (!folder.isEmpty()) {
						edit->setText(QDir::toNativeSeparators(folder));
					}
				});
				line->addWidget(browse);
				grid->addLayout(line, row++, 1, 1, 2);
				folderStatus = fact(box, QStringLiteral("agentSetupFolderStatus"), { });
				folderStatus->hide();
				grid->addWidget(folderStatus, row++, 1, 1, 2);
			} else if (searching) {
				grid->addWidget(fact(box, QStringLiteral("agentSetupSearching"), tr("Looking in %1…").arg(folders)), row++, 1, 1, 2);
			} else if (found) {
				if (!PickedClone || std::ranges::none_of(Clones.Matches, [this](const core::clone_match& aMatch) { return aMatch.Path == *PickedClone; })) {
					PickedClone = Clones.Matches.front().Path;
				}
				for (const auto& match : Clones.Matches) {
					// A clone found: its folder and remote, one click to choose.
					auto* const clone = new choice_card{ box };
					clone->setObjectName(QStringLiteral("agentSetupCloneRow"));
					clone->Chosen     = link && PickedClone == match.Path;
					auto* const lines = new QGridLayout{ clone };
					lines->setContentsMargins(10, 6, 10, 6);
					lines->setHorizontalSpacing(8);
					lines->setVerticalSpacing(1);
					auto* const radio = new QRadioButton{ clone };
					radio->setObjectName(QStringLiteral("agentSetupCloneChoice"));
					radio->setChecked(PickedClone == match.Path);
					radio->setAccessibleName(shown_path(match.Path));
					lines->addWidget(radio, 0, 0, 2, 1, Qt::AlignVCenter);
					lines->addWidget(words(shown_path(match.Path), clone), 0, 1);
					lines->addWidget(fact(clone, QStringLiteral("agentSetupCloneRemote"), match.Branch.empty() ? text_of(match.Remote) : tr("%1, on %2").arg(text_of(match.Remote), text_of(match.Branch))), 1, 1);
					lines->setColumnStretch(1, 1);
					const auto chosen = match.Path;
					clone->Activate   = [this, chosen] {
						NoClonePick = no_clone_pick::link;
						PickedClone = chosen;
						rebuild();
					};
					clone->setAccessibleName(shown_path(match.Path));
					clone->settle();
					grid->addWidget(clone, row++, 1, 1, 2);
				}
			} else {
				grid->addWidget(fact(box, QStringLiteral("agentSetupNoClone"), tr("None in %1").arg(folders)), row++, 1, 1, 2);
			}
			if (!noFolders) {
				// Secondary, small: the folders searched, and another folder.
				auto* const extras = new QHBoxLayout{ };
				extras->setSpacing(0);
				auto* const edit = link_button(tr("Edit clone folders…"), box, QStringLiteral("agentSetupEditFolders"));
				connect(edit, &QPushButton::clicked, this, [this] {
					if (Intents.OpenRepositorySettings) {
						Intents.OpenRepositorySettings();
					}
				});
				extras->addWidget(edit);
				if (found) {
					auto* const other = link_button(tr("Choose another folder…"), box, QStringLiteral("agentSetupChooseOther"));
					connect(other, &QPushButton::clicked, this, chooseFolder);
					extras->addWidget(other);
				}
				extras->addStretch(1);
				grid->addLayout(extras, row++, 1, 1, 2);
			}
			box->settle();
			aBody.addWidget(box);
		}

		// 2. Keep a clone for me.
		if (canKeep) {
			const auto choose = [this] {
				NoClonePick = no_clone_pick::keep;
				rebuild();
			};
			const auto received   = Clones.Keeping.Received;
			const auto within     = approximate && *approximate > 0U && received < *approximate;
			const auto figure     = downloading ? (within ? tr("%1 of %2").arg(amount(received), amount(*approximate)) : amount(received)) : (approximate ? amount(*approximate) : QString{ });
			auto [box, grid]      = card(QStringLiteral("agentSetupKeepCard"), downloading ? tr("Keeping a clone") : tr("Keep a clone for me"), figure, keep || downloading, downloading ? std::function<void()>{ } : std::function<void()>{ choose });
			auto* const figureTag = box->findChild<QLabel*>(QStringLiteral("agentSetupKeepCardFigure"));
			figureTag->setObjectName(downloading ? QStringLiteral("agentSetupKeepStatus") : QStringLiteral("agentSetupKeepSize"));
			if (downloading) {
				// Nothing to choose while it downloads: no radio. The card is the
				// progress: a thin bar across it, the bytes at the right, Cancel.
				box->findChild<QRadioButton*>()->hide();
				auto* const row = new QHBoxLayout{ };
				row->setSpacing(10);
				auto* const bar = new QProgressBar{ box };
				bar->setObjectName(QStringLiteral("agentSetupKeepBar"));
				bar->setTextVisible(false);
				bar->setFixedHeight(6);
				bar->setAccessibleName(tr("Downloading %1").arg(text_of(Facts.Repository)));
				if (within) {
					// GitHub's size is approximate, so the bar stops short of
					// full until the clone is in place.
					bar->setRange(0, 1000);
					bar->setValue(static_cast<int>(std::min<std::uint64_t>(990U, received * 1000U / *approximate)));
				} else {
					// No limit (owner decision 2026-11-05): past GitHub's figure,
					// or with none, the bar is busy while the bytes go on counting.
					bar->setRange(0, 0);
				}
				row->addWidget(bar, 1, Qt::AlignVCenter);
				auto* const cancel = new quiet_push_button{ tr("Cancel"), box };
				cancel->setObjectName(QStringLiteral("agentSetupKeepCancel"));
				connect(cancel, &QPushButton::clicked, this, [this] {
					if (Intents.CancelKeeping) {
						Intents.CancelKeeping();
					}
				});
				row->addWidget(cancel);
				grid->addLayout(row, 1, 1, 1, 2);
			} else if (failed) {
				const auto why = [](const application::managed_clone_failure aFailure) -> QString {
					switch (aFailure) {
					case application::managed_clone_failure::sign_in_refused:   return tr("GitHub refused the sign-in.");
					case application::managed_clone_failure::connection_failed: return tr("No connection to GitHub.");
					case application::managed_clone_failure::too_large:         return tr("Too large to keep.");
					case application::managed_clone_failure::unavailable:       return tr("Needs a GitHub CLI sign-in.");
					case application::managed_clone_failure::cancelled:
					case application::managed_clone_failure::failed:
					// [[BPR-2499]]. Only Fetch the full head says these.
					case application::managed_clone_failure::clone_busy:
					case application::managed_clone_failure::clone_unsuitable: break;
					}
					return tr("Download failed.");
				}(*Clones.Keeping.Failure);
				grid->addWidget(fact(box, QStringLiteral("agentSetupKeepFailed"), why), 1, 1, 1, 2);
			} else {
				// Where it goes, shortened in the middle; the whole path is the
				// tooltip.
				const auto  where = QFontMetrics{ font() }.elidedText(shown_path(Clones.ManagedLocation), Qt::ElideMiddle, 200);
				auto* const line  = fact(box, QStringLiteral("agentSetupKeepCost"), tr("Full history, kept in %1").arg(where));
				line->setToolTip(QDir::toNativeSeparators(text_of(Clones.ManagedLocation)));
				grid->addWidget(line, 1, 1, 1, 2);
			}
			box->settle();
			aBody.addWidget(box);
			if (downloading) {
				// Owner look v004: once it downloads, its progress and Cancel
				// are the whole step.
				return;
			}
		}

		// 3. The weakest, only where it is a real choice: a review holding only
		// the pull request's files. A review that holds every file needs no
		// clone, per owner look v006: Link your clone is offered alone there, as
		// an improvement, and the step is already done without it.
		if (Facts.Sparse) {
			const auto choose = [this] {
				NoClonePick = no_clone_pick::pull_request;
				rebuild();
			};
			// [[BPR-1879]], owner look v006: one name for it, This pull request
			// only, which says what the agent gets.
			auto [box, grid] = card(QStringLiteral("agentSetupPullRequestOnlyCard"), tr("This pull request only"), { }, pick == no_clone_pick::pull_request, choose);
			grid->addWidget(fact(box, QStringLiteral("agentSetupPullRequestOnlyFact"), tr("No callers, tests or history")), 1, 1, 1, 2);
			box->settle();
			aBody.addWidget(box);
		}

		// One default button, for the card chosen.
		auto* const row    = new QHBoxLayout{ };
		auto        label  = QString{ };
		auto        name   = QString{ };
		auto        action = std::function<void()>{ };
		if (link && noFolders) {
			label  = tr("Add folder");
			name   = QStringLiteral("agentSetupFolderAdd");
			action = [this, edit = folderLine, status = folderStatus] {
				auto typed = edit->text().trimmed();
				if (typed == QStringLiteral("~") || typed.startsWith(QStringLiteral("~/")) || typed.startsWith(QStringLiteral("~\\"))) {
					typed = QDir::homePath() + typed.mid(1);
				}
				if (typed.isEmpty()) {
					return;
				}
				if (!QDir::isAbsolutePath(typed)) {
					status->setText(tr("Type the folder's full path, such as %1.").arg(QDir::toNativeSeparators(QDir::homePath() + QStringLiteral("/Documents/GitHub"))));
					status->show();
					return;
				}
				if (Intents.AddCloneFolder) {
					Intents.AddCloneFolder(QDir::toNativeSeparators(QDir::cleanPath(typed)).toStdString());
				}
			};
		} else if (link && found) {
			label  = tr("Link this clone");
			name   = QStringLiteral("agentSetupUseClone");
			action = [this] {
				if (PickedClone && Intents.ChooseClone) {
					Intents.ChooseClone(*PickedClone);
				}
			};
		} else if (link) {
			label  = tr("Choose its folder…");
			name   = QStringLiteral("agentSetupChooseFolder");
			action = chooseFolder;
		} else if (keep) {
			label  = failed ? tr("Retry") : tr("Keep a clone");
			name   = QStringLiteral("agentSetupKeepClone");
			action = [this] {
				if (Intents.KeepClone) {
					Intents.KeepClone();
				}
			};
		} else {
			label  = tr("Use this pull request only");
			name   = QStringLiteral("agentSetupPullRequestOnly");
			action = [this] {
				if (Intents.UsePrivateCopy) {
					Intents.UsePrivateCopy();
				}
			};
		}
		auto* const button = primary_button(label, parent, name);
		connect(button, &QPushButton::clicked, this, action);
		row->addWidget(button);
		row->addStretch(1);
		aBody.addLayout(row);
		if (folderLine != nullptr) {
			button->setEnabled(!folderLine->text().trimmed().isEmpty());
			connect(folderLine, &QLineEdit::textChanged, button, [button, status = folderStatus](const QString& aText) {
				button->setEnabled(!aText.trimmed().isEmpty());
				status->hide();
			});
			connect(folderLine, &QLineEdit::returnPressed, button, &QPushButton::click);
		}
	}

	void agent_setup_view::build_check(QVBoxLayout& aBody)
	{
		auto* const parent    = aBody.parentWidget();
		const auto  agent     = Setup.State.Chosen.value_or(core::setup_agent::claude_code);
		const auto  name      = name_for(agent);
		const auto  introText = agent == core::setup_agent::antigravity_cli
			// RFC-BPR-0131 ([[BPR-2426]]).
			? tr("Before your first question, BetterPullReview runs agy --version, opens one Antigravity session in an empty folder and closes it again. It sends no question and no code, and makes the agent's workspace once.")
			: !Setup.ChecksSignIn
				? tr("BetterPullReview checks your program and runs its configured check, if any, then makes the workspace once. This does not check sign-in. No code is sent; a custom Codex JSONL agent is asked one short question to see where its instructions arrive, and a custom Claude agent one to see it answers in stream JSON.")
				: Setup.ChecksWrapper
				? tr("BetterPullReview asks your Claude process wrapper for auth status --json and --version, using its saved arguments, and makes the workspace once. Sign-in is reported by your wrapper for its configured provider. No question or code is sent.")
				: tr("Before your first question, BetterPullReview runs %1, which sends no question and no code, and makes the agent's workspace once.")
					  .arg(agent == core::setup_agent::plain_text_harness ? tr("your harness with --version") : status_command(agent));
		auto* const intro     = words(introText, parent);
		aBody.addWidget(intro);
		auto* const card = new choice_card{ parent };
		card->setObjectName(QStringLiteral("agentSetupCheckRows"));
		auto* const rows = new QVBoxLayout{ card };
		rows->setContentsMargins(12, 10, 12, 10);
		rows->setSpacing(6);
		const auto row = [&](const core::setup_check& aCheck, const QString& aLabel, const QString& aName) {
			auto* const line = new QHBoxLayout{ };
			line->setSpacing(8);
			auto* const mark = new QLabel{ card };
			mark->setObjectName(aName + QStringLiteral("Mark"));
			const auto [glyph, colour] = setup_check_mark(aCheck.State, palette());
			mark->setText(glyph);
			auto markPalette = mark->palette();
			markPalette.setColor(QPalette::WindowText, colour);
			mark->setPalette(markPalette);
			line->addWidget(mark, 0, Qt::AlignTop);
			auto* const label = words(aLabel, card);
			label->setObjectName(aName);
			line->addWidget(label, 1);
			rows->addLayout(line);
		};
		row(Setup.State.AgentCheck, agent_check_words(Setup, name), QStringLiteral("agentSetupAgentCheck"));
		auto where = workspace_words();
		if (!where.isEmpty()) {
			where[0] = where[0].toUpper();
		}
		row(Setup.State.WorkspaceCheck, where, QStringLiteral("agentSetupWorkspaceCheck"));
		aBody.addWidget(card);

		// A failed row says what failed and what to do.
		const auto failed = [&](const core::setup_check& aCheck) { return aCheck.State == core::setup_check_state::failed && aCheck.Failure.has_value(); };
		if (failed(Setup.State.AgentCheck)) {
			auto* const why = words(agent_check_failure_words(Setup, name), parent);
			why->setObjectName(QStringLiteral("agentSetupCheckFailure"));
			aBody.addWidget(why);
			if (const auto login = check_sign_in_command(Setup); !login.isEmpty()) {
				auto* const line    = new QHBoxLayout{ };
				auto* const command = words(login, parent);
				command->setTextFormat(Qt::PlainText);
				command->setObjectName(QStringLiteral("agentSetupSignInCommand"));
				command->setFont(code_font(font()));
				command->setTextInteractionFlags(Qt::TextSelectableByMouse);
				line->addWidget(command);
				auto* const copy = new quiet_push_button{ tr("Copy"), parent };
				copy->setObjectName(QStringLiteral("agentSetupCopyCommand"));
				copy->setAccessibleName(tr("Copy sign-in command"));
				connect(copy, &QPushButton::clicked, this, [login] { QApplication::clipboard()->setText(login); });
				line->addWidget(copy);
				line->addStretch(1);
				aBody.addLayout(line);
			}
			append_check_details(aBody, tr("Show details"), QStringLiteral("agentSetupShowDetails"), Setup.CheckDetail, AgentDetailsOpen);
		}
		if (failed(Setup.State.WorkspaceCheck)) {
			auto* const why = words(Facts.WorkspaceReason ? workspace_unavailable_words(*Facts.WorkspaceReason, text_of(Facts.Head).left(12)) : setup_failure_words(core::agent_setup_failure::workspace_unavailable, name, { }), parent);
			why->setObjectName(QStringLiteral("agentSetupWorkspaceFailure"));
			aBody.addWidget(why);
			append_check_details(aBody, tr("Show the log"), QStringLiteral("agentSetupShowWorkspaceLog"), Setup.WorkspaceDetail, WorkspaceLogOpen);
		}
		auto* const buttons          = new QHBoxLayout{ };
		const auto  workspaceRunning = Setup.State.WorkspaceCheck.State == core::setup_check_state::running;
		if (Setup.Checking || workspaceRunning) {
			auto* const stop = new quiet_push_button{ tr("Stop"), parent };
			stop->setObjectName(QStringLiteral("agentSetupStop"));
			connect(stop, &QPushButton::clicked, this, [this] {
				if (Intents.Stop) {
					Intents.Stop();
				}
			});
			buttons->addWidget(stop);
			auto* const progress = new QProgressBar{ parent };
			progress->setObjectName(QStringLiteral("agentSetupProgress"));
			progress->setRange(0, 0);
			progress->setTextVisible(false);
			progress->setMaximumWidth(64);
			const auto status = Setup.Checking && workspaceRunning ? tr("Checking agent and preparing workspace…")
				: Setup.Checking                                   ? tr("Checking agent…")
																   : tr("Preparing workspace…");
			progress->setAccessibleName(status);
			buttons->addWidget(progress);
			// [[BPR-2215]] (owner, 0.5.0 build 76). A workspace being prepared
			// says how long it has taken, from when the host started it.
			auto* const said = new elapsed_words_label{ parent, Clock };
			said->setObjectName(QStringLiteral("agentSetupRunning"));
			said->setWordWrap(true);
			said->setTextFormat(Qt::PlainText);
			said->present(status, workspaceRunning ? Setup.WorkspaceCheckStartedMs : std::nullopt);
			buttons->addWidget(said);
		} else {
			const auto  ran   = Setup.State.AgentCheck.State != core::setup_check_state::not_run || Setup.State.WorkspaceCheck.State != core::setup_check_state::not_run;
			auto* const check = primary_button(ran ? tr("Check again") : tr("Check"), parent, QStringLiteral("agentSetupCheck"));
			connect(check, &QPushButton::clicked, this, [this] {
				if (Intents.Check) {
					Intents.Check();
				}
			});
			buttons->addWidget(check);
			if (failed(Setup.State.WorkspaceCheck) && !(Clones.Linked && Clones.Linked->PrivateCopy)) {
				buttons->addWidget(link_button(Facts.Sparse ? tr("This pull request only, for now") : tr("Use BetterPullReview's files for now"), parent, QStringLiteral("agentSetupCheckPrivateCopy")));
				auto* const fallback = qobject_cast<QPushButton*>(buttons->itemAt(buttons->count() - 1)->widget());
				connect(fallback, &QPushButton::clicked, this, [this] {
					if (Intents.UsePrivateCopy) {
						Intents.UsePrivateCopy();
					}
				});
			}
		}
		buttons->addStretch(1);
		aBody.addLayout(buttons);
	}
} // namespace bpr::qt
