#include "bpr/qt/author_worktree_dialog.hpp"

#include "bpr/core/hex.hpp"
#include "wrapped_text_field.hpp"

#include <QFileDialog>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStringList>
#include <QVBoxLayout>

#include <optional>
#include <string_view>
#include <utility>

namespace bpr::qt {
	namespace {
		[[nodiscard]] auto text_of(const std::string_view aText) -> QString { return QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size())); }

		/// "acme/engine", and its host when that is not github.com.
		[[nodiscard]] auto repository_words(const core::remote_location& aRepository) -> QString
		{
			const auto name = text_of(aRepository.Owner) + QLatin1Char{ '/' } + text_of(aRepository.Name);
			const auto host = text_of(aRepository.Host).toLower();
			return host.isEmpty() || host == QLatin1String{ "github.com" } ? name : QObject::tr("%1 on %2").arg(name, host);
		}

		[[nodiscard]] auto short_commit(const std::optional<core::git_commit_oid>& aCommit) -> QString
		{
			return aCommit ? text_of(core::canonical_hex(*aCommit).view()).left(7) : QObject::tr("an unknown commit");
		}

		[[nodiscard]] auto this_computer() -> QString
		{
#if defined(Q_OS_MACOS)
			return QObject::tr("this Mac");
#else
			return QObject::tr("this computer");
#endif
		}

		[[nodiscard]] auto with_git_words(const QString& aSentence, const std::string& aMessage) -> QString
		{
			const auto words = text_of(aMessage).trimmed();
			return words.isEmpty() ? aSentence : aSentence + QLatin1Char{ '\n' } + words;
		}

		[[nodiscard]] auto danger_ink(const QPalette& aPalette) -> QColor
		{
			return aPalette.color(QPalette::Window).lightness() < 128 ? QColor{ 248, 81, 73 } : QColor{ 207, 34, 46 };
		}

		void wear(QLabel& aLabel, const bool aDanger)
		{
			auto palette = aLabel.palette();
			palette.setColor(QPalette::WindowText, aDanger ? danger_ink(aLabel.window()->palette()) : aLabel.window()->palette().color(QPalette::PlaceholderText));
			aLabel.setPalette(palette);
		}

		[[nodiscard]] auto wrapped(const QString& aName, QWidget* aParent) -> QLabel*
		{
			auto* const label = new QLabel{ aParent };
			label->setObjectName(aName);
			label->setWordWrap(true);
			label->setTextFormat(Qt::PlainText);
			label->setTextInteractionFlags(Qt::TextSelectableByMouse);
			return label;
		}
	} // namespace

	auto author_worktree_state_text(const application::author_worktree_projection& aProjection) -> QString
	{
		switch (aProjection.Activity) {
		case core::worktree_activity::reading:    return QObject::tr("Reading the folder…");
		case core::worktree_activity::setting_up: return QObject::tr("Setting up the worktree…");
		case core::worktree_activity::idle:       break;
		}
		if (aProjection.Associated) {
			return QObject::tr("Set up on %1").arg(this_computer());
		}
		return QObject::tr("Not checked out on %1").arg(this_computer());
	}

	auto author_worktree_refusal_text(const application::author_worktree_outcome& aOutcome, const core::pull_request_checkout& aPullRequest) -> QString
	{
		const auto branch = text_of(aPullRequest.HeadRef);
		const auto theirs = short_commit(aPullRequest.Head);
		const auto mine   = short_commit(aOutcome.Head);
		switch (aOutcome.Refusal) {
		case core::worktree_refusal::other_branch:
			return aOutcome.Branch.empty() ? author_worktree_refusal_text(aOutcome.Refusal, aPullRequest)
										   : QObject::tr("That checkout is on %1. This pull request's branch is %2: check it out there, or set up a worktree for it.").arg(text_of(aOutcome.Branch), branch);
		case core::worktree_refusal::behind:
			return QObject::tr("That checkout's %1 is at %2, behind the pull request's %3. Pull, then choose it again.").arg(branch, mine, theirs);
		case core::worktree_refusal::diverged:
			return QObject::tr("That checkout's %1 (%2) and the pull request's (%3) each have commits the other lacks. Bring them together, then choose it again.").arg(branch, mine, theirs);
		case core::worktree_refusal::head_missing:
			return QObject::tr("That checkout does not have the pull request's latest commit, %1. Pull %2, then choose it again.").arg(theirs, branch);
		case core::worktree_refusal::local_branch_behind:
			return QObject::tr("The clone already has a %1 branch, at %2, that is behind GitHub's. Update or delete that branch, then set up again.").arg(branch, mine);
		case core::worktree_refusal::local_branch_diverged:
			return QObject::tr("The clone already has a %1 branch, at %2, that has gone its own way from GitHub's. Bring them together or delete that branch, then set up again.").arg(branch, mine);
		case core::worktree_refusal::fetch_failed:
			return with_git_words(QObject::tr("Git could not fetch %1 from %2.").arg(branch, repository_words(aPullRequest.HeadRepository)), aOutcome.Message);
		case core::worktree_refusal::add_failed:
			return with_git_words(QObject::tr("Git could not create the worktree at %1.").arg(text_of(aOutcome.Location)), aOutcome.Message);
		case core::worktree_refusal::unreadable:
			return with_git_words(author_worktree_refusal_text(aOutcome.Refusal, aPullRequest), aOutcome.Message);
		default:
			return author_worktree_refusal_text(aOutcome.Refusal, aPullRequest);
		}
	}

	auto author_worktree_refusal_text(const core::worktree_refusal aRefusal, const core::pull_request_checkout& aPullRequest) -> QString
	{
		const auto branch = text_of(aPullRequest.HeadRef);
		switch (aRefusal) {
		case core::worktree_refusal::none:                   return { };
		case core::worktree_refusal::pull_request_unknown:   return QObject::tr("The pull request is still being read. Try again in a moment.");
		case core::worktree_refusal::not_a_checkout:         return QObject::tr("That folder is not a Git checkout.");
		case core::worktree_refusal::unreadable:             return QObject::tr("That folder could not be read.");
		case core::worktree_refusal::unsupported_repository: return QObject::tr("That repository uses a format BetterPullReview does not read.");
		case core::worktree_refusal::no_branch:              return QObject::tr("That checkout is not on a branch. Check out %1 there, then choose it again.").arg(branch);
		case core::worktree_refusal::other_repository:
			return QObject::tr("That is not a clone of %1: none of its remotes names it.").arg(repository_words(aPullRequest.HeadRepository));
		case core::worktree_refusal::base_repository_missing:
			return QObject::tr("That clone has no remote for %1, which this pull request merges into. Add one, then try again.").arg(repository_words(aPullRequest.Repository));
		case core::worktree_refusal::other_branch:
			return QObject::tr("That checkout is on another branch. This pull request's branch is %1: check it out there, or set up a worktree for it.").arg(branch);
		case core::worktree_refusal::behind:       return QObject::tr("That checkout's %1 is behind the pull request's. Pull, then choose it again.").arg(branch);
		case core::worktree_refusal::diverged:     return QObject::tr("That checkout's %1 and the pull request's each have commits the other lacks.").arg(branch);
		case core::worktree_refusal::head_missing: return QObject::tr("That checkout does not have the pull request's latest commit. Pull %1, then choose it again.").arg(branch);
		case core::worktree_refusal::base_branch_missing:
			return QObject::tr("That checkout cannot be compared with %1, the branch this pull request merges into. Fetch %1 there, then choose it again.").arg(text_of(aPullRequest.BaseRef));
		case core::worktree_refusal::moved:
			return QObject::tr("That checkout has a local draft that was prepared at another location. Open it with Prepare Pull Request… on Home to move the draft there first.");
		case core::worktree_refusal::store: return QObject::tr("BetterPullReview could not record the worktree in this profile.");
		case core::worktree_refusal::git_unavailable:
			return QObject::tr("Git could not be run to do this on %1. Choose a folder where %2 is already checked out.").arg(this_computer(), branch);
		case core::worktree_refusal::invalid_destination:   return QObject::tr("That is not a folder a worktree can go in. Choose another.");
		case core::worktree_refusal::local_branch_behind:   return QObject::tr("The clone already has a %1 branch that is behind GitHub's.").arg(branch);
		case core::worktree_refusal::local_branch_diverged: return QObject::tr("The clone already has a %1 branch that has gone its own way from GitHub's.").arg(branch);
		case core::worktree_refusal::fetch_failed:          return QObject::tr("Git could not fetch %1.").arg(branch);
		case core::worktree_refusal::add_failed:            return QObject::tr("Git could not create the worktree.");
		case core::worktree_refusal::cancelled:             return QObject::tr("Stopped before it finished.");
		}
		return { };
	}

	auto author_worktree_wrappable(const QString& aWords) -> QString
	{
		constexpr auto longestRun = qsizetype{ 16 };
		auto           out        = QString{ };
		out.reserve(aWords.size() + aWords.size() / 4);
		auto run = qsizetype{ 0 };
		for (qsizetype index = 0; index < aWords.size(); ++index) {
			const auto character = aWords[index];
			out.append(character);
			if (character.isSpace()) {
				run = 0;
				continue;
			}
			++run;
			const auto separator = character == QLatin1Char{ '/' } || character == QLatin1Char{ '-' } || character == QLatin1Char{ '_' } || character == QLatin1Char{ '.' }
				|| character == QLatin1Char{ ':' } || character == QLatin1Char{ '=' } || character == QLatin1Char{ '@' };
			if ((separator || run >= longestRun) && index + 1 < aWords.size() && !aWords[index + 1].isSpace()) {
				out.append(QChar{ 0x200B });
				run = 0;
			}
		}
		return out;
	}

	author_worktree_dialog::author_worktree_dialog(QWidget* const aParent)
		: QDialog{ aParent }
	{
		setObjectName(QStringLiteral("authorWorktreeDialog"));
		setWindowTitle(QObject::tr("Set Up a Worktree"));
		setMinimumWidth(540);
		auto* const column = new QVBoxLayout{ this };
		column->setSpacing(6);

		Intro = wrapped(QStringLiteral("authorWorktreeIntro"), this);
		column->addWidget(Intro);
		column->addSpacing(8);

		const auto folderRow = [this, column](QLabel*& aLabel, QLineEdit*& aField, const QString& aName, const QString& aAccessible) {
			aLabel = new QLabel{ this };
			column->addWidget(aLabel);
			auto* const row = new QHBoxLayout{ };
			row->setSpacing(8);
			aField = new QLineEdit{ this };
			aField->setObjectName(aName);
			aField->setAccessibleName(aAccessible);
			aLabel->setBuddy(aField);
			row->addWidget(aField, 1);
			auto* const choose = new QPushButton{ QObject::tr("Choose…"), this };
			choose->setObjectName(aName + QStringLiteral("Choose"));
			choose->setAutoDefault(false);
			row->addWidget(choose);
			column->addLayout(row);
			return choose;
		};
		auto* const chooseClone = folderRow(CloneLabel, Clone, QStringLiteral("authorWorktreeClone"), QObject::tr("Your clone's folder"));
		CloneState              = wrapped(QStringLiteral("authorWorktreeCloneState"), this);
		column->addWidget(CloneState);
		column->addSpacing(8);

		auto*       parentLabel  = static_cast<QLabel*>(nullptr);
		auto* const chooseParent = folderRow(parentLabel, Parent, QStringLiteral("authorWorktreeParent"), QObject::tr("The folder the worktree goes in"));
		parentLabel->setText(QObject::tr("Put the worktree &in"));
		Parent->setPlaceholderText(QObject::tr("Beside the clone"));
		Destination = wrapped(QStringLiteral("authorWorktreeDestination"), this);
		column->addWidget(Destination);
		column->addSpacing(8);

		// The one thing this dialog is for: exactly what runs, before it runs.
		RunsCaption = new QLabel{ QObject::tr("What Set Up Worktree runs"), this };
		column->addWidget(RunsCaption);
		Commands = new QPlainTextEdit{ this };
		Commands->setObjectName(QStringLiteral("authorWorktreeCommands"));
		Commands->setAccessibleName(QObject::tr("The Git commands Set Up Worktree runs"));
		Commands->setReadOnly(true);
		Commands->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
		Commands->setPlaceholderText(QObject::tr("Choose your clone to see the two Git commands."));
		detail::hold_wrapped_text_still(*Commands);
		Commands->setWordWrapMode(QTextOption::WrapAtWordBoundaryOrAnywhere);
		Commands->setFixedHeight(QFontMetrics{ Commands->font() }.lineSpacing() * 6 + 12);
		RunsCaption->setBuddy(Commands);
		column->addWidget(Commands);
		RunsNote = wrapped(QStringLiteral("authorWorktreeRunsNote"), this);
		RunsNote->setText(QObject::tr("Your own Git runs them in your clone, with your credentials. None of the clone's hooks run, nothing is forced, and your clone stays on its branch."));
		column->addWidget(RunsNote);

		Result = wrapped(QStringLiteral("authorWorktreeResult"), this);
		Result->hide();
		column->addSpacing(4);
		column->addWidget(Result);
		column->addStretch(1);

		auto* const buttons = new QHBoxLayout{ };
		buttons->addStretch(1);
		Cancel = new QPushButton{ QObject::tr("Cancel"), this };
		Cancel->setObjectName(QStringLiteral("authorWorktreeCancel"));
		Cancel->setAutoDefault(false);
		SetUp = new QPushButton{ QObject::tr("Set Up Worktree"), this };
		SetUp->setObjectName(QStringLiteral("authorWorktreeSetUp"));
		SetUp->setDefault(true);
		SetUp->setEnabled(false);
		buttons->addWidget(Cancel);
		buttons->addWidget(SetUp);
		column->addLayout(buttons);

		connect(chooseClone, &QPushButton::clicked, this, [this] { choose(*Clone, QObject::tr("Choose Your Clone")); });
		connect(chooseParent, &QPushButton::clicked, this, [this] { choose(*Parent, QObject::tr("Choose Where the Worktree Goes")); });
		connect(Clone, &QLineEdit::editingFinished, this, [this] { ask_plan(); });
		connect(Parent, &QLineEdit::editingFinished, this, [this] { ask_plan(); });
		connect(SetUp, &QPushButton::clicked, this, [this] {
			// The host answers at once with "setting up", which is what
			// disables the button: a press is never left without an answer.
			const auto* const planning = Projection.Planning ? &*Projection.Planning : nullptr;
			if (Dispatch.SetUp && planning != nullptr && planning->Plan) {
				RunningPath = text_of(planning->Plan->Path);
				Dispatch.SetUp();
			}
		});
		connect(Cancel, &QPushButton::clicked, this, [this] {
			if (Projection.Activity == core::worktree_activity::setting_up) {
				if (Dispatch.Stop) {
					Dispatch.Stop();
				}
				return;
			}
			reject();
		});
	}

	void author_worktree_dialog::set_dispatch(author_worktree_dispatch aDispatch) { Dispatch = std::move(aDispatch); }

	void author_worktree_dialog::set_folder_chooser(author_folder_chooser aChooser) { Chooser = std::move(aChooser); }

	void author_worktree_dialog::choose(QLineEdit& aField, const QString& aTitle)
	{
		const auto start  = aField.text().isEmpty() ? Clone->text() : aField.text();
		const auto chosen = Chooser ? Chooser(aTitle, start) : QFileDialog::getExistingDirectory(this, aTitle, start);
		if (chosen.isEmpty()) {
			return;
		}
		aField.setText(chosen);
		ask_plan();
	}

	void author_worktree_dialog::ask_plan()
	{
		const auto clone  = Clone->text().trimmed();
		const auto parent = Parent->text().trimmed();
		if (clone == AskedClone && parent == AskedParent) {
			return;
		}
		AskedClone  = clone;
		AskedParent = parent;
		RunningPath.clear();
		Result->hide();
		if (Dispatch.Plan) {
			Dispatch.Plan(clone.toStdString(), parent.toStdString());
		}
		present(Projection);
	}

	void author_worktree_dialog::begin(const application::author_worktree_projection& aProjection)
	{
		Began = true;
		Clone->clear();
		Parent->clear();
		AskedClone.clear();
		AskedParent.clear();
		RunningPath.clear();
		Result->hide();
		present(aProjection);
		Clone->setFocus();
	}

	void author_worktree_dialog::present(const application::author_worktree_projection& aProjection)
	{
		Projection = aProjection;
		if (!Projection.PullRequest) {
			return;
		}
		const auto& pullRequest = *Projection.PullRequest;
		const auto  repository  = repository_words(pullRequest.HeadRepository);
		Intro->setText(QObject::tr("Pull request #%1 is on the branch %2 of %3. A worktree is a second folder of a clone you already have, checked out on that branch: you work "
								   "there, and your clone stays as it is.")
						   .arg(pullRequest.Number)
						   .arg(text_of(pullRequest.HeadRef), repository));
		CloneLabel->setText(QObject::tr("Your &clone of %1").arg(text_of(pullRequest.HeadRepository.Owner) + QLatin1Char{ '/' } + text_of(pullRequest.HeadRepository.Name)));

		// The plan shown is the one for the folders in the fields, or none.
		const auto* const planning = Projection.Planning && !AskedClone.isEmpty() && text_of(Projection.Planning->Clone) == AskedClone && text_of(Projection.Planning->Parent) == AskedParent ? &*Projection.Planning : nullptr;
		const auto* const plan     = planning != nullptr && planning->Plan ? &*planning->Plan : nullptr;
		const auto        busy     = Projection.Activity == core::worktree_activity::setting_up;
		if (plan != nullptr) {
			CloneState->setText(QObject::tr("Its remote %1 is %2.").arg(text_of(plan->HeadRemote), repository));
			wear(*CloneState, false);
			Destination->setText(author_worktree_wrappable(QObject::tr("New folder: %1").arg(text_of(plan->Path))));
			auto lines = QStringList{ };
			for (const auto& fetch : plan->Fetches) {
				lines << text_of(fetch.Text);
			}
			lines << text_of(plan->Add.Text);
			if (const auto shown = lines.join(QStringLiteral("\n\n")); Commands->toPlainText() != shown) {
				Commands->setPlainText(shown);
			}
		} else {
			if (planning != nullptr) {
				CloneState->setText(author_worktree_refusal_text(planning->Refusal, pullRequest));
				wear(*CloneState, true);
			} else {
				CloneState->setText(AskedClone.isEmpty() ? QObject::tr("The folder on %1 where you cloned it.").arg(this_computer()) : QObject::tr("Reading the folder…"));
				wear(*CloneState, false);
			}
			Destination->setText(QObject::tr("New folder: named for the clone and the pull request, like engine-pr-%1").arg(pullRequest.Number));
			Commands->clear();
		}
		wear(*Destination, false);
		wear(*RunsNote, false);

		// What the last Set Up came to, when it was this dialog's.
		const auto* const outcome = Began && Projection.Outcome && !RunningPath.isEmpty() && text_of(Projection.Outcome->Location) == RunningPath ? &*Projection.Outcome : nullptr;
		if (outcome != nullptr && !busy && outcome->Refusal != core::worktree_refusal::none) {
			Result->setText(author_worktree_wrappable(author_worktree_refusal_text(*outcome, pullRequest)));
			wear(*Result, true);
			Result->show();
		} else if (busy) {
			Result->setText(QObject::tr("Setting up the worktree…"));
			wear(*Result, false);
			Result->show();
		} else {
			Result->hide();
		}
		Clone->setEnabled(!busy);
		Parent->setEnabled(!busy);
		SetUp->setText(busy ? QObject::tr("Setting Up…") : QObject::tr("Set Up Worktree"));
		SetUp->setEnabled(plan != nullptr && !busy && Projection.Offer.SetUp);
		Cancel->setText(busy ? QObject::tr("Stop") : QObject::tr("Cancel"));
		if (Began && isVisible() && outcome != nullptr && outcome->accepted()) {
			// Set up and accepted: the window shows the worktree now.
			Began = false;
			accept();
		}
	}

	void author_worktree_dialog::done(const int aResult)
	{
		const auto dismissed = aResult != QDialog::Accepted;
		QDialog::done(aResult);
		if (dismissed && std::exchange(Began, false) && Dispatch.Dismiss) {
			Dispatch.Dismiss();
		}
	}

	auto author_worktree_dialog::text() const -> QString
	{
		auto lines = QStringList{ Intro->text(), CloneLabel->text(), Clone->text(), CloneState->text(), Parent->text(), Destination->text(), Commands->toPlainText(), RunsNote->text() };
		if (!Result->isHidden()) {
			lines << Result->text();
		}
		return lines.join(QLatin1Char{ '\n' });
	}
} // namespace bpr::qt
