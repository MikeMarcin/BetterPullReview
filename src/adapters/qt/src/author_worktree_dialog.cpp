#include "bpr/qt/author_worktree_dialog.hpp"

#include "bpr/core/hex.hpp"
#include "wrapped_text_field.hpp"

#include <QAbstractButton>
#include <QButtonGroup>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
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
		case core::worktree_activity::updating:   return QObject::tr("Fetching and updating the worktree…");
		case core::worktree_activity::idle:       break;
		}
		if (aProjection.Associated) {
			return QObject::tr("Set up on %1").arg(this_computer());
		}
		// [[BPR-2510]]. What looking in the author's clones found.
		if (aProjection.Discovery) {
			const auto& discovery = *aProjection.Discovery;
			if (discovery.State == application::worktree_discovery_state::looking) {
				return QObject::tr("Looking in your clones…");
			}
			switch (discovery.Selection.State) {
			case core::worktree_selection_state::found:
				return author_worktree_wrappable(QObject::tr("Checked out at %1").arg(text_of(discovery.Selection.Candidates.front().Path)));
			case core::worktree_selection_state::ambiguous:
				return QObject::tr("Checked out in %1 worktrees of your clone").arg(discovery.Selection.Candidates.size());
			case core::worktree_selection_state::none: break;
			}
		}
		return QObject::tr("Not checked out on %1").arg(this_computer());
	}

	auto author_worktree_found_at_once(const application::author_worktree_projection& aProjection) -> std::optional<std::string>
	{
		if (!aProjection.Offer.UseFoundAtOnce || !aProjection.Discovery || aProjection.Discovery->Selection.State != core::worktree_selection_state::found
			|| aProjection.Discovery->Selection.Candidates.size() != 1U) {
			return std::nullopt;
		}
		return aProjection.Discovery->Selection.Candidates.front().Path;
	}

	auto author_use_found_text(const application::author_worktree_projection& aProjection) -> QString
	{
		return author_worktree_found_at_once(aProjection) ? QObject::tr("Use Found Worktree") : QObject::tr("Use Found Worktree…");
	}

	auto author_use_found_tip(const application::author_worktree_projection& aProjection) -> QString
	{
		if (const auto path = author_worktree_found_at_once(aProjection)) {
			return QObject::tr("Use the worktree at %1, already on this pull request's branch. Nothing in it changes.").arg(text_of(*path));
		}
		return QObject::tr("Worktrees of your clone are already on this pull request's branch: choose the one to use.");
	}

	auto author_worktree_notice_text(const application::author_worktree_projection& aProjection) -> QString
	{
		if (!aProjection.PullRequest || aProjection.Activity != core::worktree_activity::idle) {
			return { };
		}
		if (aProjection.Outcome && aProjection.Outcome->Refusal != core::worktree_refusal::none) {
			return author_worktree_wrappable(author_worktree_refusal_text(*aProjection.Outcome, *aProjection.PullRequest));
		}
		if (!aProjection.Stale) {
			return { };
		}
		const auto& stale    = *aProjection.Stale;
		const auto  location = text_of(stale.Worktree.Location);
		switch (stale.Reason) {
		case application::stale_worktree_reason::missing:
			return author_worktree_wrappable(QObject::tr("The worktree set up for this pull request, %1, is no longer there, so your clones were looked in again.").arg(location));
		case application::stale_worktree_reason::other_branch:
			return author_worktree_wrappable(stale.Found.empty() ? QObject::tr("The worktree set up for this pull request, %1, is no longer on %2, so your clones were looked in again.")
																	   .arg(location, text_of(stale.Worktree.Branch))
																 : QObject::tr("The worktree set up for this pull request, %1, is on %2 now, not %3, so your clones were looked in again.")
																	   .arg(location, text_of(stale.Found), text_of(stale.Worktree.Branch)));
		}
		return { };
	}

	auto author_update_worktree_tip(const application::author_worktree_projection& aProjection) -> QString
	{
		if (!aProjection.Outcome || !aProjection.Outcome->Update) {
			return { };
		}
		const auto& plan = *aProjection.Outcome->Update;
		return QObject::tr("Fetch the pull request's commit %1, then fast-forward %2 to it if your worktree has no uncommitted changes and nothing of its own the pull request "
						   "lacks. Never a reset, a merge commit or a discard. Runs in %3:\n%4\n%5")
			.arg(short_commit(plan.Head), text_of(plan.Branch), text_of(plan.Worktree), text_of(plan.Fetch.Text), text_of(plan.FastForward.Text));
	}

	auto author_worktree_found_text(const application::author_worktree_discovery& aDiscovery) -> QString
	{
		if (aDiscovery.Clone.empty()) {
			return { };
		}
		return aDiscovery.Linked ? QObject::tr("Found: the clone you linked for the agent's review of this repository.")
								 : QObject::tr("Found in your clone folders (Settings, Agent).");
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
			// [[BPR-2510]]. Which worktree, and that nothing moves it unasked.
			// [[BPR-2633]]. Fetch and Update moves it, on the author's press.
			return aOutcome.Update ? QObject::tr("The worktree at %1 is at %2, behind the pull request's %3. Fetch and Update fast-forwards %4 to it.")
										 .arg(text_of(aOutcome.Location), mine, theirs, branch)
								   : QObject::tr("The worktree at %1 is at %2, behind the pull request's %3. Pull there, then use it again.").arg(text_of(aOutcome.Location), mine, theirs);
		case core::worktree_refusal::diverged:
			return QObject::tr("The worktree at %1 (%2) and the pull request (%3) each have commits the other lacks, so it cannot be fast-forwarded. Nothing in it was changed: "
							   "bring them together there, then use it again.")
				.arg(text_of(aOutcome.Location), mine, theirs);
		case core::worktree_refusal::head_missing:
			// Owner, 2026-12-15: a merge made on GitHub leaves the checkout without the head.
			return aOutcome.Update ? QObject::tr("That checkout does not have the pull request's latest commit, %1: %2 changed on GitHub. Fetch and Update fetches it and "
												 "fast-forwards your branch when it can.")
										 .arg(theirs, branch)
								   : QObject::tr("That checkout does not have the pull request's latest commit, %1. Pull %2, then choose it again.").arg(theirs, branch);
		case core::worktree_refusal::uncommitted_changes:
			return QObject::tr("The worktree at %1 has changes that are not committed, so %2 was not moved. Nothing in it was changed: commit or set them aside, then Fetch and "
							   "Update again.")
				.arg(text_of(aOutcome.Location), branch);
		case core::worktree_refusal::operation_in_progress:
			return with_git_words(QObject::tr("The worktree at %1 has a merge or rebase in progress, so %2 was not moved. Nothing in it was changed: finish or abort it, then Fetch "
											  "and Update again.")
									  .arg(text_of(aOutcome.Location), branch),
								  aOutcome.Message);
		case core::worktree_refusal::head_not_fetched:
			return QObject::tr("The fetch did not bring the pull request's commit %1: %2 on GitHub has moved on since it was read. Nothing in the worktree was changed.").arg(theirs, branch);
		case core::worktree_refusal::update_failed:
			return with_git_words(QObject::tr("Git could not fast-forward %1 at %2. Nothing in it was changed.").arg(branch, text_of(aOutcome.Location)), aOutcome.Message);
		case core::worktree_refusal::local_branch_behind:
			return QObject::tr("The clone already has a %1 branch, at %2, that is behind GitHub's. Update or delete that branch, then set up again.").arg(branch, mine);
		case core::worktree_refusal::local_branch_diverged:
			return QObject::tr("The clone already has a %1 branch, at %2, that has gone its own way from GitHub's. Bring them together or delete that branch, then set up again.").arg(branch, mine);
		case core::worktree_refusal::fetch_failed:
			return with_git_words(aOutcome.Update ? QObject::tr("Git could not fetch %1 from %2. Nothing in the worktree was changed.").arg(branch, repository_words(aPullRequest.HeadRepository))
												  : QObject::tr("Git could not fetch %1 from %2.").arg(branch, repository_words(aPullRequest.HeadRepository)),
								  aOutcome.Message);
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
			return QObject::tr("That clone has no remote for %1, which this pull request merges into, so its branch cannot be fetched from there. Add one, then try again.")
				.arg(repository_words(aPullRequest.Repository));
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
		case core::worktree_refusal::uncommitted_changes:   return QObject::tr("That worktree has changes that are not committed, so its branch was not moved.");
		case core::worktree_refusal::operation_in_progress: return QObject::tr("That worktree has a merge or rebase in progress, so its branch was not moved.");
		case core::worktree_refusal::head_not_fetched:      return QObject::tr("The fetch did not bring the pull request's latest commit: %1 has moved on since it was read.").arg(branch);
		case core::worktree_refusal::update_failed:         return QObject::tr("Git could not fast-forward %1.").arg(branch);
		}
		return { };
	}

	auto feedback_head_words_of(const core::feedback_head& aHead, const QString& aBranch, const bool aUpdateOffered) -> feedback_head_words
	{
		const auto mine   = short_commit(aHead.Local);
		const auto theirs = short_commit(aHead.PullRequest);
		const auto branch = aBranch.isEmpty() ? QObject::tr("Your branch") : QObject::tr("Your branch %1").arg(aBranch);
		switch (aHead.State) {
		case core::feedback_head_state::unobserved: return { .State = QObject::tr("Reading your branch…"), .Detail = { } };
		case core::feedback_head_state::same:
			return { .State  = QObject::tr("At the pull request's head"),
					 .Detail = QObject::tr("%1 is at %2, the commit the pull request has on GitHub.").arg(branch, theirs) };
		case core::feedback_head_state::ahead:
			return { .State  = QObject::tr("Ahead of the pull request"),
					 .Detail = aHead.Ahead > 0U ? QObject::tr("%1 is at %2, %3 after the pull request's %4. They go to GitHub when you push.")
													  .arg(branch, mine, aHead.Ahead == 1U ? QObject::tr("one commit") : QObject::tr("%1 commits").arg(aHead.Ahead), theirs)
												: QObject::tr("%1 is at %2, with commits after the pull request's %3. They go to GitHub when you push.").arg(branch, mine, theirs) };
		case core::feedback_head_state::behind:
			if (aUpdateOffered) {
				// [[BPR-2664]]. The branch only lacks commits: they can be brought in here.
				return { .State  = QObject::tr("Behind the pull request"),
						 .Detail = QObject::tr("%1 is at %2; the pull request's %3 has commits it lacks. Fetch and Update brings them in: it fetches the pull request's head and "
											   "fast-forwards your branch, and needs a clean tree. No run starts until then.")
									   .arg(branch, mine, theirs) };
			}
			return { .State  = QObject::tr("Behind the pull request"),
					 .Detail = QObject::tr("%1 is at %2; the pull request's %3 has commits it lacks. Bring them in before a fix: pull in your worktree, then press Check Again. "
										   "No run starts until then.")
								   .arg(branch, mine, theirs) };
		case core::feedback_head_state::diverged:
			return { .State  = QObject::tr("Apart from the pull request"),
					 .Detail = QObject::tr("%1 (%2) and the pull request (%3) each have commits the other lacks. A fast-forward cannot join them, and BetterPullReview makes no "
										   "merge commit and forces nothing: merge the pull request's branch into yours in your worktree, then press Check Again. No run starts until then.")
								   .arg(branch, mine, theirs) };
		case core::feedback_head_state::head_missing:
			if (aUpdateOffered) {
				return { .State  = QObject::tr("The pull request's head is not here"),
						 .Detail = QObject::tr("%1 is at %2 and does not have the pull request's %3. Fetch and Update fetches it and fast-forwards your branch when it only lacks "
											   "commits, and needs a clean tree. No run starts until then.")
									   .arg(branch, mine, theirs) };
			}
			return { .State  = QObject::tr("The pull request's head is not here"),
					 .Detail = QObject::tr("%1 is at %2 and does not have the pull request's %3. Bring it in before a fix: pull in your worktree, then press Check Again. No run "
										   "starts until then.")
								   .arg(branch, mine, theirs) };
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

		const auto folderRow = [this, column](QLabel*& aLabel, QLineEdit*& aField, const QString& aName, const QString& aAccessible) -> QPushButton* {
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
		// [[BPR-2510]]. How the clone was found, when the host found it.
		Found = wrapped(QStringLiteral("authorWorktreeFound"), this);
		Found->hide();
		column->addWidget(Found);
		CloneState = wrapped(QStringLiteral("authorWorktreeCloneState"), this);
		column->addWidget(CloneState);
		// The clone's worktrees already on the pull request: one choice each.
		Candidates = new QWidget{ this };
		Candidates->setObjectName(QStringLiteral("authorWorktreeCandidates"));
		Candidates->setAccessibleName(QObject::tr("Worktrees already on this pull request"));
		auto* const candidateColumn = new QVBoxLayout{ Candidates };
		candidateColumn->setContentsMargins(0, 0, 0, 0);
		candidateColumn->setSpacing(4);
		Choices = new QButtonGroup{ this };
		Choices->setExclusive(true);
		Candidates->hide();
		column->addWidget(Candidates);
		column->addSpacing(8);

		ParentPick = folderRow(ParentLabel, Parent, QStringLiteral("authorWorktreeParent"), QObject::tr("The folder the worktree goes in"));
		ParentLabel->setText(QObject::tr("Put the worktree &in"));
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
		Use = new QPushButton{ QObject::tr("Use This Worktree"), this };
		Use->setObjectName(QStringLiteral("authorWorktreeUse"));
		Use->setEnabled(false);
		Use->hide();
		buttons->addWidget(Cancel);
		buttons->addWidget(SetUp);
		buttons->addWidget(Use);
		column->addLayout(buttons);

		connect(chooseClone, &QPushButton::clicked, this, [this] { choose(*Clone, QObject::tr("Choose Your Clone")); });
		connect(ParentPick, &QPushButton::clicked, this, [this] { choose(*Parent, QObject::tr("Choose Where the Worktree Goes")); });
		connect(Use, &QPushButton::clicked, this, [this] { use_chosen(); });
		connect(Choices, &QButtonGroup::idClicked, this, [this](int) { present(Projection); });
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
			if (Projection.Activity != core::worktree_activity::idle) {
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
		Projection = aProjection;
		// [[BPR-2510]]. The clone the host found, as agent setup finds it,
		// is filled in and planned at once; the author can name another.
		if (aProjection.Discovery && !aProjection.Discovery->Clone.empty()) {
			Clone->setText(text_of(aProjection.Discovery->Clone));
			ask_plan();
		}
		present(aProjection);
		Clone->setFocus();
	}

	void author_worktree_dialog::present_existing(const core::worktree_selection& aExisting)
	{
		auto shown = std::vector<std::string>{ };
		for (const auto& candidate : aExisting.Candidates) {
			shown.push_back(candidate.Path);
		}
		if (shown == Listed) {
			return;
		}
		for (auto* const button : Choices->buttons()) {
			Choices->removeButton(button);
			delete button;
		}
		Listed             = std::move(shown);
		auto* const column = static_cast<QVBoxLayout*>(Candidates->layout());
		for (std::size_t index = 0U; index < aExisting.Candidates.size(); ++index) {
			const auto& candidate = aExisting.Candidates[index];
			const auto  why       = candidate.Basis == core::worktree_match_basis::head_commit ? QObject::tr("on %1, at the pull request's latest commit")
				: candidate.Basis == core::worktree_match_basis::tracking_branch               ? QObject::tr("on %1, which tracks the pull request's branch")
																							   : QObject::tr("on %1");
			auto* const choice    = new QRadioButton{ author_worktree_wrappable(QObject::tr("%1, %2").arg(text_of(candidate.Path), why.arg(text_of(candidate.Branch)))), Candidates };
			choice->setObjectName(QStringLiteral("authorWorktreeCandidate"));
			choice->setToolTip(text_of(candidate.Path));
			Choices->addButton(choice, static_cast<int>(index));
			column->addWidget(choice);
		}
		// A list that changed is chosen from afresh: the only one is chosen,
		// and of several none is chosen for the author.
		if (aExisting.State == core::worktree_selection_state::found && !Choices->buttons().isEmpty()) {
			Choices->button(0)->setChecked(true);
		}
	}

	void author_worktree_dialog::use_chosen()
	{
		const auto chosen = Choices->checkedId();
		if (!Dispatch.ChooseExisting || chosen < 0 || chosen >= static_cast<int>(Listed.size())) {
			return;
		}
		RunningPath = text_of(Listed[static_cast<std::size_t>(chosen)]);
		Dispatch.ChooseExisting(Listed[static_cast<std::size_t>(chosen)]);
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
		const auto        busy     = Projection.Activity != core::worktree_activity::idle;
		// [[BPR-2510]]. How the clone in the field was found, while it is that one.
		const auto* const discovery = Projection.Discovery && !Projection.Discovery->Clone.empty() && text_of(Projection.Discovery->Clone) == Clone->text().trimmed() ? &*Projection.Discovery : nullptr;
		Found->setText(discovery != nullptr ? author_worktree_found_text(*discovery) : QString{ });
		Found->setVisible(discovery != nullptr);
		wear(*Found, false);
		// The clone already has a worktree on the pull request: that one is
		// used, and nothing is set up beside it.
		const auto existing = planning != nullptr && planning->Existing.State != core::worktree_selection_state::none;
		present_existing(existing ? planning->Existing : core::worktree_selection{ });
		Candidates->setVisible(existing);
		for (auto* const part : std::initializer_list<QWidget*>{ ParentLabel, Parent, ParentPick, Destination, RunsCaption, Commands, RunsNote, SetUp }) {
			part->setVisible(!existing);
		}
		Use->setVisible(existing);
		Use->setDefault(existing);
		SetUp->setDefault(!existing);
		if (existing) {
			CloneState->setText(planning->Existing.State == core::worktree_selection_state::found
									? QObject::tr("This clone already has a worktree on this pull request. Use it: no second one is set up.")
									: QObject::tr("This clone has %1 worktrees on this pull request. Choose the one to use.").arg(planning->Existing.Candidates.size()));
			wear(*CloneState, false);
			Commands->clear();
		} else if (plan != nullptr) {
			CloneState->setText(plan->FromPullRef ? QObject::tr("Its remote %1 is %2. The pull request's branch is fetched from there, as pull request #%3.")
														.arg(text_of(plan->HeadRemote), repository_words(pullRequest.Repository))
														.arg(pullRequest.Number)
												  : QObject::tr("Its remote %1 is %2.").arg(text_of(plan->HeadRemote), repository));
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
			Result->setText(Projection.Activity == core::worktree_activity::reading ? QObject::tr("Reading the worktree…") : QObject::tr("Setting up the worktree…"));
			wear(*Result, false);
			Result->show();
		} else {
			Result->hide();
		}
		Clone->setEnabled(!busy);
		Parent->setEnabled(!busy);
		SetUp->setText(busy ? QObject::tr("Setting Up…") : QObject::tr("Set Up Worktree"));
		// [[BPR-2510]]. The row offers no Set Up while a worktree was found;
		// a clone the author names here instead is theirs to set up from.
		SetUp->setEnabled(plan != nullptr && !busy && Projection.GitAvailable);
		Use->setEnabled(existing && !busy && Choices->checkedId() >= 0);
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
		auto lines = QStringList{ Intro->text(), CloneLabel->text(), Clone->text() };
		if (!Found->isHidden()) {
			lines << Found->text();
		}
		lines << CloneState->text();
		for (auto* const choice : Choices->buttons()) {
			lines << choice->text();
		}
		lines << Parent->text() << Destination->text() << Commands->toPlainText() << RunsNote->text();
		if (!Result->isHidden()) {
			lines << Result->text();
		}
		return lines.join(QLatin1Char{ '\n' });
	}
} // namespace bpr::qt
