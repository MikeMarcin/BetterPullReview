#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_run_status.hpp"

#include "bpr/core/agent_entry.hpp"

#include "bpr/core/agent_setup.hpp"
#include "bpr/core/terminal_text.hpp"
#include "bpr/qt/quiet_tool_button.hpp"

#include <QAction>
#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QLabel>
#include <QListWidget>
#include <QListWidgetItem>
#include <QPlainTextEdit>
#include <QSignalBlocker>
#include <QStandardItem>
#include <QStandardItemModel>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVariant>

#include <algorithm>
#include <array>
#include <utility>

namespace bpr::qt {
	namespace {
		/// \brief [[BPR-1738]]. What a reviewer is told when the agent's
		/// workspace could not be made: what happened, then what to do. Git's
		/// own words stay in the log.
		[[nodiscard]] auto workspace_stop_reason(const application::agent_workspace_unavailable_reason aReason, const QString& aHead) -> QString
		{
			using reason = application::agent_workspace_unavailable_reason;
			switch (aReason) {
			case reason::retained_unavailable:
			case reason::retained_objects_missing:
				return QStringLiteral("The retained workspace or required Git objects are unavailable. Choose New session in History; this conversation's transcript and files are kept.");
			case reason::inspection_output_limit:
				return QStringLiteral("The retained workspace check reached its output limit. Its transcript and files are kept.");
			case reason::inspection_timed_out:
				return QStringLiteral("The retained workspace check reached its time limit. Its transcript and files are kept.");
			// [[BPR-2246]]. History the linked clone lacks is no longer a
			// cause: the copy ends its history where the clone's does. What
			// is left is told as it is; reopening repaired none of it.
			case reason::copy_failed:
				return QStringLiteral("The agent's copy of this pull request could not be made. Resend to try again, or show the log for the cause.");
			// [[BPR-1873]]. The agent's workspace borrows the linked clone and
			// fetches only what the clone lacks; no step is asked of the
			// reviewer's clone.
			case reason::download_failed:
				return QStringLiteral("The linked clone is missing head %1, and fetching the pull request's new objects for the agent failed. Resend, or show the log for the cause.").arg(aHead);
			case reason::connection_failed:
				return QStringLiteral("The linked clone is missing head %1, and GitHub could not be reached to fetch the pull request's new objects. Check the connection, then resend.").arg(aHead);
			case reason::sign_in_refused:
				return QStringLiteral("The linked clone is missing head %1, and GitHub refused to send the pull request's new objects to the signed-in account. Check that gh is signed in with access to this repository, then resend.").arg(aHead);
			case reason::too_large:
				return QStringLiteral("The linked clone is missing head %1, and the pull request's new objects are larger than the agent's private copy may fetch. Fetch the full head, or pull your clone, then resend.").arg(aHead);
			case reason::clone_needed:
				return QStringLiteral("This review holds only the files it shows, and the agent works in a clone of the repository. Link your clone in Settings › Repositories, then resend.");
			// [[BPR-2295]]. Deterministic: a resend stops the same way, so
			// none is suggested; the clone setting is what changes it.
			case reason::history_missing:
				return QStringLiteral("The agent's copy could not be made because the review cache is missing objects for head %1. Refresh the review or link a clone that holds this head in Settings › Repositories.").arg(aHead);
			}
			return { };
		}

		/// \brief [[BPR-1827]]. What one decoder refusal means, in words.
		[[nodiscard]] auto protocol_failure_words(const application::agent_protocol_failure aFailure) -> QString
		{
			using failure = application::agent_protocol_failure;
			switch (aFailure) {
			case failure::malformed_frame:               return QStringLiteral("A line of its output isn't in the format its profile names, or arrived out of order.");
			case failure::incomplete_frame:              return QStringLiteral("Its output stopped before the turn finished: the last line was cut off, or no final result came.");
			case failure::frame_too_large:               return QStringLiteral("One line of its output is longer than this app reads.");
			case failure::output_too_large:              return QStringLiteral("It wrote more output than this app reads in one run.");
			case failure::remote_failed:                 return QStringLiteral("It reported that its turn failed.");
			case failure::remote_interrupted:            return QStringLiteral("It reported that its turn was interrupted.");
			case failure::causal_violation:              return QStringLiteral("It answered before it was asked.");
			case failure::finding_payload_too_large:     return QStringLiteral("Its findings are larger than one turn may return.");
			case failure::too_many_findings:             return QStringLiteral("It returned more findings than one turn may carry.");
			case failure::malformed_finding_payload:     return QStringLiteral("Its findings aren't in the format this app reads.");
			case failure::unknown_finding_session:       return QStringLiteral("Its findings name a different session.");
			case failure::unsupported_finding_transport: return QStringLiteral("Its output format can't carry findings.");
			case failure::invalid_runtime_metadata:      return QStringLiteral("What it reported about its model or session isn't readable.");
			case failure::input_too_large:               return QStringLiteral("The question and its context are larger than an agent may be sent.");
			case failure::not_signed_in:                 return QStringLiteral("It isn't signed in.");
			case failure::tool_refused:                  return QStringLiteral("It tried a tool or action this run may not use, so the run was stopped.");
			case failure::helpers_unfinished:            return QStringLiteral("It stopped before the helpers it started finished.");
			case failure::usage_limit:                   return QStringLiteral("Its account has reached its usage limit.");
			case failure::working_directory_mismatch:    return QStringLiteral("It started in a different folder than this pull request's workspace.");
			case failure::working_directory_unreported:  return QStringLiteral("Its startup report lacks a valid working directory.");
			case failure::skills_not_loaded:             return QStringLiteral("It didn't load the skills this request names. If its launcher doesn't pass a skills folder on, set this agent's Skills to \"Copy into the request\" in Settings > Agents.");
			case failure::option_unavailable:            return QStringLiteral("The model or thinking level chosen isn't one it offers now, so nothing was sent.");
			case failure::unsupported_version:           return QStringLiteral("It speaks a protocol version this app doesn't. Update it, then resend.");
			case failure::start_refused:                 return QStringLiteral("The check made at its start found it did not start as BetterPullReview set it up, so nothing was sent.");
			}
			return QStringLiteral("Its output couldn't be read.");
		}

		/// \brief At most \p aLines lines and \p aCharacters characters from
		/// the end of \p aText.
		[[nodiscard]] auto tail(const QString& aText, const qsizetype aLines, const qsizetype aCharacters) -> QString
		{
			auto lines = aText.trimmed().split(QLatin1Char{ '\n' });
			if (lines.size() > aLines) {
				lines = lines.mid(lines.size() - aLines);
			}
			auto text = lines.join(QLatin1Char{ '\n' });
			return text.size() > aCharacters ? QStringLiteral("…") + text.right(aCharacters) : text;
		}
	} // namespace

	auto agent_launch_panel::failure_log(const application::agent_run_result& aResult) -> QString
	{
		auto sections = QStringList{ };
		if (aResult.Outcome == application::agent_run_outcome::protocol_failure) {
			const auto cause = aResult.ProtocolFailure.value_or(application::agent_protocol_failure::malformed_frame);
			const auto named = application::name(cause);
			sections << QStringLiteral("What went wrong: %1 (%2)")
							.arg(protocol_failure_words(cause), QString::fromUtf8(named.data(), static_cast<qsizetype>(named.size())));
		}
		if (aResult.ExitCode) {
			sections << QStringLiteral("Exit code: %1").arg(*aResult.ExitCode);
		}
		sections << QStringLiteral("It wrote %1 bytes of output and %2 bytes of errors.")
						.arg(aResult.StandardOutputBytes)
						.arg(aResult.StandardError.size());
		if (!aResult.RejectedOutputLine.empty()) {
			auto line = QString::fromStdString(core::plain_terminal_text(aResult.RejectedOutputLine));
			if (line.size() > 400) {
				line = line.left(400) + QStringLiteral("…");
			}
			// [[BPR-2242]]. A line the run was read up to and stopped at (a
			// 401 retry, a usage limit, a refused tool, a failed turn) was
			// read; only the others are lines this app could not read.
			using failure      = application::agent_protocol_failure;
			const auto endings = std::array{ failure::not_signed_in, failure::usage_limit, failure::tool_refused, failure::remote_failed, failure::remote_interrupted, failure::working_directory_mismatch, failure::working_directory_unreported, failure::skills_not_loaded };
			const auto endedAt = aResult.Outcome == application::agent_run_outcome::protocol_failure && aResult.ProtocolFailure && std::ranges::contains(endings, *aResult.ProtocolFailure);
			sections << (endedAt ? QStringLiteral("The line it ended at:\n%1") : QStringLiteral("First line this app couldn't read:\n%1")).arg(line);
		}
		if (!aResult.StandardError.empty()) {
			sections << QStringLiteral("Last lines of its errors:\n%1")
							.arg(tail(QString::fromStdString(core::plain_terminal_text(aResult.StandardError)), 20, 4000));
		}
		return sections.join(QStringLiteral("\n\n"));
	}

	agent_launch_panel::agent_launch_panel(
		agent_intent_dispatch aDispatch,
		QWidget* const        aParent)
		: QWidget{ aParent }
		, Dispatch{ std::move(aDispatch) }
	{
		setObjectName(QStringLiteral("agentLaunchPanel"));
		setAccessibleName(QStringLiteral("AI agent"));

		ProfileSelector = new QComboBox{ this };
		ProfileSelector->setObjectName(QStringLiteral("agentProfileSelector"));
		ProfileSelector->setAccessibleName(QStringLiteral("AI agent provider"));
		ProfileSelector->setPlaceholderText(QStringLiteral("No agent configured"));

		Disclosure = new QLabel{ this };
		Disclosure->setObjectName(QStringLiteral("agentScopeDisclosure"));
		Disclosure->setAccessibleName(QStringLiteral("What the agent will read"));
		Disclosure->setWordWrap(true);
		Disclosure->setTextFormat(Qt::PlainText);
		NoteSelector = new QListWidget{ this };
		NoteSelector->setObjectName(QStringLiteral("agentPrivateNoteSelector"));
		NoteSelector->setAccessibleName(
			QStringLiteral("Local comments included with this request"));
		DraftSelector = new QCheckBox{ this };
		DraftSelector->setObjectName(QStringLiteral("agentDraftSelector"));
		DraftSelector->setAccessibleName(
			QStringLiteral("Include current private draft"));
		DraftSelector->setText(QStringLiteral("No current draft"));
		DraftSelector->setEnabled(false);

		StartAction = new QAction{ QStringLiteral("&Ask the agent"), this };
		StartAction->setObjectName(QStringLiteral("startAgentAction"));
		CancelAction = new QAction{ QStringLiteral("&Stop the agent"), this };
		CancelAction->setObjectName(QStringLiteral("cancelAgentAction"));
		ExistingCheckoutAction = new QAction{
			QStringLiteral("Use my &working copy"),
			this,
		};
		ExistingCheckoutAction->setObjectName(
			QStringLiteral("agentExistingCheckoutAction"));
		ExistingCheckoutAction->setCheckable(true);
		ExistingCheckoutAction->setToolTip(
			QStringLiteral(
				"Let the agent see uncommitted work in your checkout. "
				"Off by default; chosen for this run only."));

		auto* const layout = new QVBoxLayout{ this };
		auto* const form   = new QFormLayout{ };
		form->addRow(QStringLiteral("Provider"), ProfileSelector);
		form->addRow(QStringLiteral("Local comments"), NoteSelector);
		form->addRow(QStringLiteral("Draft"), DraftSelector);
		layout->addLayout(form);
		layout->addWidget(Disclosure);

		// BPR-0527. Stacked, for the reason BPR-0506 stacked the finding
		// actions and BPR-0520 the defect rows. This panel is mounted in the
		// conversations drawer, which scrolls down and never sideways, so a row
		// wider than the drawer does not push a button offscreen - it puts the
		// button where no gesture reaches. Measured at the drawer's default
		// width, *Stop the agent* began 8 px past the right edge. A column
		// cannot clip: each button is as wide as its own label.
		//
		// This row was also the widest thing in that column - 366 px against
		// the 226 px the stacked version asks for - so it set the width the
		// drawer opened at and then overflowed it by what the vertical scroll
		// bar took, and it stretched the panels above it past the same edge.
		// `workbench_window.cpp` now states the opening width rather than
		// inheriting it from whichever row is widest, which is the other half
		// of this repair.
		//
		// The stretch goes with the row. It held the two run controls at the
		// far edge, away from the run-scope toggle, and a column has nothing to
		// push against. The three actions, their order, their labels, their
		// object names, and the single intent each emits are untouched - this
		// is where they are drawn, not what they are.
		auto* const actions    = new QVBoxLayout{ };
		ExistingCheckoutButton = new quiet_tool_button{ this };
		ExistingCheckoutButton->setDefaultAction(ExistingCheckoutAction);
		ExistingCheckoutButton->setAccessibleName(
			QStringLiteral("Use existing working copy for this run"));
		StartButton = new QToolButton{ this };
		StartButton->setDefaultAction(StartAction);
		StartButton->setAccessibleName(QStringLiteral("Ask selected AI agent"));
		CancelButton = new quiet_tool_button{ this };
		CancelButton->setDefaultAction(CancelAction);
		CancelButton->setAccessibleName(QStringLiteral("Stop running AI agent"));
		actions->addWidget(ExistingCheckoutButton);
		actions->addWidget(StartButton);
		actions->addWidget(CancelButton);
		layout->addLayout(actions);

		SessionCatalog = new QLabel{ QStringLiteral("Agent sessions unavailable"), this };
		SessionCatalog->setObjectName(QStringLiteral("agentSessionCatalog"));
		SessionCatalog->setAccessibleName(QStringLiteral("Latest AI agent session"));
		SessionCatalog->setTextFormat(Qt::PlainText);
		SessionCatalog->setWordWrap(true);
		layout->addWidget(SessionCatalog);
		Status = new QLabel{ QStringLiteral("No agent invocation"), this };
		Status->setObjectName(QStringLiteral("agentInvocationStatus"));
		Status->setAccessibleName(QStringLiteral("AI agent status"));
		Status->setTextFormat(Qt::PlainText);
		layout->addWidget(Status);
		Output = new QPlainTextEdit{ this };
		Output->setObjectName(QStringLiteral("agentInvocationOutput"));
		Output->setAccessibleName(QStringLiteral("AI agent output"));
		Output->setReadOnly(true);
		Output->setPlaceholderText(QStringLiteral("Agent output appears here"));
		layout->addWidget(Output);

		QObject::connect(StartAction, &QAction::triggered, this, [this] {
			const auto profile = selected_profile();
			if (!profile.has_value() || !Dispatch) {
				return;
			}
			++Statistics.StartIntents;
			auto notes = std::vector<application::local_comment_id>{ };
			for (auto row = 0; row < NoteSelector->count(); ++row) {
				const auto* const item = NoteSelector->item(row);
				if (item->checkState() == Qt::Checked) {
					notes.emplace_back(item->data(Qt::UserRole).toULongLong());
				}
			}
			Dispatch(start_agent_intent{
				.Profile                = *profile,
				.IncludedNotes          = std::move(notes),
				.IncludedDraft          = DraftSelector->isChecked()
					? OfferedDraft
					: std::nullopt,
				.ExistingCheckoutChosen = ExistingCheckoutAction->isChecked(),
			});
		});
		QObject::connect(CancelAction, &QAction::triggered, this, [this] {
			if (!Dispatch) {
				return;
			}
			++Statistics.CancelIntents;
			Dispatch(cancel_agent_intent{ });
		});
		QObject::connect(
			ProfileSelector,
			&QComboBox::currentIndexChanged,
			this,
			[this](const int aIndex) {
				// [[BPR-1823]]. A change this panel did not make is a choice:
				// the reviewer's, in this menu or one that shares its model.
				if (!Settling && aIndex >= 0) {
					if (const auto chosen = ProfileSelector->itemData(aIndex); chosen.isValid()) {
						settle_pick(core::agent_profile_id{ chosen.toULongLong() });
						return;
					}
				}
				update_actions();
			});

		update_actions();
	}

	void agent_launch_panel::set_configuration_observer(std::function<void()> aObserver)
	{
		ConfigurationObserver = std::move(aObserver);
		if (ConfigurationObserver) {
			ConfigurationObserver();
		}
	}

	void agent_launch_panel::set_dispatch(agent_intent_dispatch aDispatch)
	{
		Dispatch = std::move(aDispatch);
	}

	void agent_launch_panel::offer_profiles(
		const std::span<const core::agent_profile> aProfiles)
	{
		const auto before           = selected_profile();
		auto       selectionSignals = QSignalBlocker{ ProfileSelector };
		Settling                    = true;
		ProfileSelector->clear();
		OfferedIds.clear();
		for (const auto& profile : aProfiles) {
			// [[BPR-1753]], RFC-BPR-0092 Q4: the menu says the agent's
			// plain name, as the setup does.
			const auto plain = core::plain_name(core::setup_agent_of(profile.Protocol));
			auto       name  = QString::fromUtf8(plain.data(), static_cast<qsizetype>(plain.size()));
			if (profile.Protocol == core::agent_protocol::codex_jsonl_exec) {
				name += QStringLiteral(" (JSONL)");
			}
			// [[BPR-1753]]. An added agent is named as the reviewer named it.
			// [[BPR-2177]]. A tests-on build's fixture agent says so.
			if (core::is_agent_entry_profile(profile.Id) || profile.DisplayName.starts_with("Fixture agent")) {
				name = QString::fromStdString(profile.DisplayName);
			}
			ProfileSelector->addItem(name, QVariant::fromValue<qulonglong>(profile.Id.value()));
			ProfileSelector->setItemData(ProfileSelector->count() - 1, QString::fromStdString(profile.DisplayName), Qt::ToolTipRole);
			OfferedIds.push_back(profile.Id);
			// [[BPR-1823]]. Remembered, so a chosen agent that goes is named.
			const auto known = std::ranges::find(KnownNames, profile.Id, &std::pair<core::agent_profile_id, QString>::first);
			if (known != KnownNames.end()) {
				known->second = name;
			} else {
				KnownNames.emplace_back(profile.Id, name);
			}
		}
		Settling = false;
		// [[BPR-1823]]. Offering again never moves a kept choice.
		settle_pick(std::nullopt);
		selectionSignals.unblock();
		if (before != selected_profile()) {
			// Rebuilding a menu is one settled selection observation. An
			// intermediate empty row must not switch/clear a live conversation.
			Settling = true;
			Q_EMIT ProfileSelector->currentIndexChanged(ProfileSelector->currentIndex());
			Settling = false;
		}
	}

	void agent_launch_panel::prefer_profile(const std::optional<core::agent_profile_id> aProfile)
	{
		PreferredProfile = aProfile;
		SetupKnown       = true;
		settle_pick(std::nullopt);
	}

	void agent_launch_panel::choose_profile_from_setup(const core::agent_profile_id aProfile)
	{
		settle_pick(aProfile);
	}

	void agent_launch_panel::forget_choice()
	{
		Pick = { };
		PreferredProfile.reset();
		SetupKnown = false;
		settle_pick(std::nullopt);
	}

	auto agent_launch_panel::unavailable_agent_name() const -> QString
	{
		return UnavailableName;
	}

	void agent_launch_panel::settle_pick(const std::optional<core::agent_profile_id> aChose)
	{
		Pick     = core::decide_agent_pick({
			.Current    = Pick,
			.Offered    = OfferedIds,
			.Saved      = PreferredProfile,
			.SetupKnown = SetupKnown,
			.Chose      = aChose,
		});
		Settling = true;
		// The unavailable entry, when there is one, follows the offered agents.
		while (ProfileSelector->count() > static_cast<int>(OfferedIds.size())) {
			ProfileSelector->removeItem(ProfileSelector->count() - 1);
		}
		UnavailableName.clear();
		if (core::agent_pick_available(Pick, OfferedIds)) {
			ProfileSelector->setCurrentIndex(ProfileSelector->findData(QVariant::fromValue<qulonglong>(Pick.Agent->value())));
		} else if (Pick.Agent) {
			// Chosen, and gone: said as unavailable, never replaced. The
			// entry carries no agent, so nothing can be sent to it.
			const auto known = std::ranges::find(KnownNames, *Pick.Agent, &std::pair<core::agent_profile_id, QString>::first);
			UnavailableName  = known != KnownNames.end() ? known->second : QStringLiteral("The chosen agent");
			ProfileSelector->addItem(QStringLiteral("%1 (unavailable)").arg(UnavailableName));
			const auto at = ProfileSelector->count() - 1;
			ProfileSelector->setItemData(at, QStringLiteral("%1 isn't in your agents, or this pull request's server doesn't allow it. Choose an agent.").arg(UnavailableName), Qt::ToolTipRole);
			if (auto* const model = qobject_cast<QStandardItemModel*>(ProfileSelector->model()); model != nullptr && model->item(at) != nullptr) {
				model->item(at)->setEnabled(false);
			}
			ProfileSelector->setCurrentIndex(at);
		} else {
			ProfileSelector->setCurrentIndex(-1);
		}
		Settling = false;
		update_actions();
	}

	void agent_launch_panel::offer(
		const std::span<const core::agent_profile> aProfiles)
	{
		offer_profiles(aProfiles);
	}

	void agent_launch_panel::offer_private_context(
		const std::span<const application::local_comment_id> aNotes,
		std::optional<application::agent_draft_choice>       aDraft)
	{
		NoteSelector->clear();
		for (const auto id : aNotes) {
			auto* const item = new QListWidgetItem{
				QStringLiteral("Local comment #%1").arg(id.value()), NoteSelector
			};
			item->setData(Qt::UserRole, QVariant::fromValue<qulonglong>(id.value()));
			item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
			item->setCheckState(Qt::Unchecked);
		}
		OfferedDraft = std::move(aDraft);
		DraftSelector->setChecked(false);
		if (OfferedDraft.has_value()) {
			DraftSelector->setText(
				QStringLiteral("Current draft #%1, revision %2")
					.arg(OfferedDraft->Id.value())
					.arg(OfferedDraft->Revision));
		} else {
			DraftSelector->setText(QStringLiteral("No current draft"));
		}
		update_actions();
	}

	void agent_launch_panel::refuse(const std::string_view aReason)
	{
		++Refusals;
		LastRefusal = QString::fromUtf8(aReason.data(), static_cast<qsizetype>(aReason.size()));
		if (ActiveInvocation.has_value()) {
			// The running turn's status stays; the refusal is still said.
			progressed();
			return;
		}
		Running = false;
		Output->clear();
		StopReason.clear();
		LastPinned.reset();
		LastMoveRefusal.reset();
		LastMove.reset();
		Status->setText(
			QStringLiteral("Not started: %1")
				.arg(QString::fromUtf8(aReason.data(), static_cast<qsizetype>(aReason.size()))));
		update_actions();
		progressed();
	}

	void agent_launch_panel::admit(
		const application::agent_invocation_projection_identity& aIdentity)
	{
		if (
			ActiveInvocation.has_value()
			&& ActiveInvocation != std::optional{ aIdentity }) {
			return;
		}
		ActiveInvocation = aIdentity;
		Output->clear();
		TerminalCarry.clear();
		Steered.clear();
		StopReason.clear();
		LastPinned.reset();
		LastMoveRefusal.reset();
		LastMove.reset();
		KeptText.clear();
		LastFailure.reset();
		LastUnfinished.clear();
		LastFailedWrites.clear();
		LastFailedWriteCount = 0U;
		RunningTurnCost.reset();
		WorkspaceChecking = false;
		Activity          = { };
		ActivityReported  = false;
		ActivityStartedMs = agent_activity_clock_ms();
		Status->setText(QStringLiteral("Preparing agent invocation"));
		Phase = phase::preparing;
		set_running(true);
		progressed();
	}

	auto agent_launch_panel::latest_output_line() const -> QString
	{
		const auto text      = Output->toPlainText().trimmed();
		const auto lineBreak = text.lastIndexOf(QLatin1Char{ '\n' });
		return lineBreak < 0 ? text : text.mid(lineBreak + 1);
	}

	void agent_launch_panel::add_progress_observer(std::function<void()> aObserver)
	{
		if (aObserver) {
			ProgressObservers.push_back(std::move(aObserver));
		}
	}

	void agent_launch_panel::add_change_observer(std::function<void()> aObserver)
	{
		if (aObserver) {
			ChangeObservers.push_back(std::move(aObserver));
		}
	}

	void agent_launch_panel::progressed()
	{
		for (const auto& observer : ProgressObservers) {
			observer();
		}
	}

	void agent_launch_panel::start(
		const application::agent_invocation_projection_identity& aIdentity,
		const application::prepared_workspace&                   aWorkspace)
	{
		if (ActiveInvocation != std::optional{ aIdentity }) {
			return;
		}
		Output->clear();
		TerminalCarry.clear();
		Status->setText(
			QStringLiteral("Running in %1")
				.arg(QString::fromStdString(aWorkspace.Path)));
		PullRequestFilesOnly = aWorkspace.Shallow;
		DeltaFailure         = aWorkspace.DeltaFailure;
		Phase                = phase::running;
		WorkspaceChecking    = false;
		// [[BPR-2005]]. The block's times count from the agent's start.
		Activity          = { };
		ActivityStartedMs = agent_activity_clock_ms();
		set_running(true);
		progressed();
	}

	void agent_launch_panel::stream(
		const application::agent_invocation_projection_identity& aIdentity,
		const application::agent_stream_event&                   aEvent)
	{
		if (
			ActiveInvocation != std::optional{ aIdentity }
			|| aEvent.Session != aIdentity.Session.Id) {
			return;
		}
		// [[BPR-2261]]. Before the run: its kept workspace is being checked.
		// No frame of the agent's.
		if (aEvent.Kind == application::agent_stream_kind::workspace_check) {
			WorkspaceChecking = Phase == phase::preparing;
			progressed();
			return;
		}
		// [[BPR-2005]]. Every event is a frame; an activity says what the
		// agent or a helper is doing. Neither is the answer.
		const auto at = static_cast<std::uint64_t>(qMax(qint64{ 0 }, agent_activity_clock_ms() - ActivityStartedMs));
		if (aEvent.Kind == application::agent_stream_kind::activity && aEvent.Activity) {
			Activity         = core::apply_agent_activity(std::move(Activity), *aEvent.Activity, at);
			ActivityReported = true;
		} else {
			Activity = core::note_agent_frame(std::move(Activity), at);
			if (aEvent.Kind == application::agent_stream_kind::heartbeat) {
				ActivityReported = true;
			}
		}
		if (aEvent.Kind == application::agent_stream_kind::text) {
			// [[BPR-2215]]. What a program prints is shown without terminal
			// colours; so are its errors below. A sequence split between two
			// chunks waits for its end.
			auto piece    = core::plain_terminal_chunk(TerminalCarry, aEvent.Text);
			TerminalCarry = std::move(piece.Carry);
			if (!piece.Text.empty() || aEvent.Text.empty()) {
				Output->appendPlainText(QString::fromStdString(piece.Text));
			}
		}
		// [[BPR-2252]]. The turn's cost so far, said on its running line.
		if (aEvent.Kind == application::agent_stream_kind::cost) {
			RunningTurnCost = aEvent.Cost;
		}
		// [[BPR-2153]]. The reviewer's steered message, where it went in.
		if (aEvent.Kind == application::agent_stream_kind::steered && aEvent.Steered && Steered.size() < core::maximum_steers_per_run) {
			Steered.push_back({ .Text = aEvent.Steered->Text, .At = static_cast<std::size_t>(Output->toPlainText().trimmed().size()), .AfterSteps = aEvent.Steered->AfterSteps });
		}
		progressed();
	}

	void agent_launch_panel::finish(
		const application::agent_invocation_projection_identity& aIdentity,
		const application::agent_run_result&                     aResult)
	{
		if (
			ActiveInvocation != std::optional{ aIdentity }
			|| aResult.Session != aIdentity.Session.Id) {
			return;
		}
		// [[BPR-2215]]. A sequence the stream ended inside is dropped.
		TerminalCarry.clear();
		// [[BPR-2153]]. Each steered message as it ended.
		for (std::size_t index = 0U; index < Steered.size() && index < aResult.SteeredInputs.size(); ++index) {
			Steered[index].Disposition = aResult.SteeredInputs[index].Disposition;
		}
		// [[BPR-2004]]. Stopped, or ended under its helpers: what arrived is
		// kept for the turn.
		LastFailure    = aResult.Outcome == application::agent_run_outcome::protocol_failure ? aResult.ProtocolFailure : std::nullopt;
		LastUnfinished = aResult.UnfinishedHelpers;
		// RFC-BPR-0134 ([[BPR-2485]]). What the failure card's Fix row and
		// launch report read: typed facts, never a path or the agent's text.
		LastLaunchFailure = application::launch_failure_of(aResult);
		LastLaunchFacts   = aResult.Outcome == application::agent_run_outcome::success ? std::nullopt : std::optional{ application::launch_report_facts_of(aResult, application::launch_run_kind::question) };
		KeptText          = aResult.Outcome == application::agent_run_outcome::cancelled || LastFailure == application::agent_protocol_failure::helpers_unfinished ? Output->toPlainText() : QString{ };
		Activity          = core::end_agent_activity(std::move(Activity), static_cast<std::uint64_t>(qMax(qint64{ 0 }, agent_activity_clock_ms() - ActivityStartedMs)));
		// [[BPR-2007]]. The host found these written in the scratch folder.
		Activity.ScratchFiles = aResult.ScratchFiles;
		// [[BPR-2305]]. The runtime's warnings fold with the turn, and a
		// turn whose file changes all failed names them.
		Activity.Warnings = aResult.HarnessWarnings;
		if (aResult.Outcome == application::agent_run_outcome::success && aResult.WorkingDirectoryUnverified) {
			Activity.Warnings.push_back(tr("Codex JSONL did not report its working folder.").toStdString());
		}
		LastFailedWrites     = application::writes_all_failed(aResult) ? aResult.FailedWrites : std::vector<std::string>{ };
		LastFailedWriteCount = application::writes_all_failed(aResult) ? aResult.FailedWriteCount : 0U;
		if (aResult.Outcome != application::agent_run_outcome::success) {
			Output->clear();
			// [[BPR-1827]]. A run that read nothing still says what it
			// read, and why; a protocol failure always has a log.
			if (aResult.Outcome == application::agent_run_outcome::protocol_failure || aResult.StandardOutputBytes != 0U) {
				Output->setPlainText(failure_log(aResult));
			} else if (!aResult.StandardError.empty()) {
				Output->setPlainText(QString::fromStdString(core::plain_terminal_text(aResult.StandardError)));
			}
		}
		LastOutcome         = aResult.Outcome;
		LastWorkspaceReason = aResult.WorkspaceReason;
		// [[BPR-2498]]. A copy that stopped over the per-file limit offers
		// the fetch of the full head, as one that fell back does.
		if (aResult.Outcome == application::agent_run_outcome::workspace_unavailable) {
			DeltaFailure = aResult.WorkspaceReason == application::agent_workspace_unavailable_reason::too_large ? core::workspace_delta_failure::too_large : core::workspace_delta_failure::none;
		}
		LastModel.clear();
		for (const auto& report : aResult.Metadata.ProtocolReported) {
			if (report.Settings.Model) {
				LastModel = QString::fromStdString(*report.Settings.Model);
			}
		}
		LastCost        = aResult.ReportedCostUsd ? QString::fromStdString(*aResult.ReportedCostUsd) : QString{ };
		LastTurnCost    = aResult.TurnCost;
		LastSessionCost = aResult.SessionCost;
		RunningTurnCost.reset();
		StopReason.clear();
		LastPinned      = aResult.PinnedConversation;
		LastMoveRefusal = aResult.MoveRefusal;
		LastMove        = aResult.ConversationMove;
		if (!aResult.RefusalReason.empty()) {
			StopReason = QString::fromStdString(aResult.RefusalReason);
		} else if (aResult.Outcome == application::agent_run_outcome::workspace_unavailable) {
			const auto head = core::canonical_hex(aIdentity.Session.Binding.HeadOid);
			StopReason      = workspace_stop_reason(aResult.WorkspaceReason.value_or(application::agent_workspace_unavailable_reason::copy_failed), QString::fromUtf8(head.view().substr(0U, 12U)));
		}
		// Owner decision 2026-10-23: a run the time limit ended says so.
		if (aResult.Outcome == application::agent_run_outcome::timeout) {
			StopReason = RunLimitMinutes == 0U ? tr("Stopped: the run took longer than the process allows.")
											   : tr("Stopped at your time limit of %n minute(s). Settings › Agents turns it off or raises it.", nullptr, static_cast<int>(RunLimitMinutes));
		}
		Status->setText(
			QStringLiteral("Finished: %1")
				.arg(QString::fromUtf8(application::name(aResult.Outcome))));
		Phase = phase::idle;
		set_running(false);
		ActiveInvocation.reset();
		progressed();
	}

	void agent_launch_panel::present_session_catalog(
		const application::agent_session_catalog_projection& aProjection)
	{
		if (!aProjection.Latest.has_value()) {
			SessionCatalog->setText(
				aProjection.Next.has_value()
					? QStringLiteral("No retained agent session; next session #%1")
						  .arg(aProjection.Next->value())
					: QStringLiteral("No retained agent session"));
			return;
		}
		const auto& session = *aProjection.Latest;
		// The views below read these values' own storage, so they are kept for
		// the whole presentation (a view of a temporary dangled: [[BPR-1179]]'s
		// Release run read freed bytes here).
		const auto baseHex = core::canonical_hex(session.Binding.BaseOid);
		const auto headHex = core::canonical_hex(session.Binding.HeadOid);
		const auto base    = baseHex.view();
		const auto head    = headHex.view();
		const auto state   = aProjection.LatestStatus.has_value()
			? core::stable_name(aProjection.LatestStatus->Staleness)
			: std::string_view{ "unclassified" };
		const auto next    = aProjection.Next.has_value()
			? QStringLiteral(" · next #%1").arg(aProjection.Next->value())
			: QString{ };
		SessionCatalog->setText(
			QStringLiteral(
				"Latest session #%1 · profile #%2 · %3 · base %4 · head %5 · "
				"epochs %6–%7%8")
				.arg(session.Id.value())
				.arg(session.Profile.value())
				.arg(QString::fromUtf8(state.data(), static_cast<qsizetype>(state.size())))
				.arg(QString::fromUtf8(base.data(), static_cast<qsizetype>(base.size())))
				.arg(QString::fromUtf8(head.data(), static_cast<qsizetype>(head.size())))
				.arg(session.Binding.LeftEpoch.value())
				.arg(session.Binding.RightEpoch.value())
				.arg(next));
	}

	void agent_launch_panel::disclose_scope(const QString& aScope)
	{
		Disclosure->setText(aScope);
		Disclosed = !aScope.isEmpty();
		++Statistics.Disclosures;
		update_actions();
	}

	void agent_launch_panel::set_running(const bool aRunning)
	{
		Running = aRunning;
		update_actions();
	}

	auto agent_launch_panel::profile_selector() const noexcept -> QComboBox*
	{
		return ProfileSelector;
	}

	auto agent_launch_panel::start_action() const noexcept -> QAction*
	{
		return StartAction;
	}

	auto agent_launch_panel::cancel_action() const noexcept -> QAction*
	{
		return CancelAction;
	}

	auto agent_launch_panel::existing_checkout_action() const noexcept -> QAction*
	{
		return ExistingCheckoutAction;
	}

	auto agent_launch_panel::disclosure_text() const -> QString
	{
		return Disclosure->text();
	}

	auto agent_launch_panel::status_text() const -> QString
	{
		return Status->text();
	}

	auto agent_launch_panel::stop_reason_text() const -> QString
	{
		return StopReason;
	}

	auto agent_launch_panel::output_text() const -> QString
	{
		return Output->toPlainText();
	}

	auto agent_launch_panel::session_catalog_text() const -> QString
	{
		return SessionCatalog->text();
	}

	auto agent_launch_panel::start_button() const noexcept -> QToolButton*
	{
		return StartButton;
	}

	auto agent_launch_panel::note_selector() const noexcept -> QListWidget*
	{
		return NoteSelector;
	}

	auto agent_launch_panel::draft_selector() const noexcept -> QCheckBox*
	{
		return DraftSelector;
	}

	auto agent_launch_panel::selected_profile() const
		-> std::optional<core::agent_profile_id>
	{
		const auto index = ProfileSelector->currentIndex();
		if (index < 0) {
			return std::nullopt;
		}
		const auto value = ProfileSelector->itemData(index);
		if (!value.isValid()) {
			return std::nullopt;
		}
		return core::agent_profile_id{ value.toULongLong() };
	}

	auto agent_launch_panel::statistics() const noexcept
		-> agent_launch_panel_statistics
	{
		return Statistics;
	}

	void agent_launch_panel::update_actions()
	{
		// Start requires a provider *and* a disclosure. A reviewer who cannot
		// see which tool is about to read their repository has not been asked,
		// so the action is unavailable until they can.
		StartAction->setEnabled(
			!Running && Disclosed && selected_profile().has_value());
		// Cancellation is its own action and is offered only while something
		// is running, so stopping is never the same gesture as starting.
		CancelAction->setEnabled(Running);
		ExistingCheckoutAction->setEnabled(!Running);
		NoteSelector->setEnabled(!Running);
		DraftSelector->setEnabled(!Running && OfferedDraft.has_value());
		if (ConfigurationObserver) {
			ConfigurationObserver();
		}
		for (const auto& observer : ChangeObservers) {
			observer();
		}
	}
} // namespace bpr::qt
