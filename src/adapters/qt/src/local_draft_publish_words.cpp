#include "local_draft_publish_words.hpp"

#include "bpr/core/git_objects.hpp"
#include "bpr/core/local_draft_publication.hpp"

#include <QObject>

namespace bpr::qt::detail {
	namespace {
		[[nodiscard]] auto text_of(const std::string_view aText) -> QString { return QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size())); }

		[[nodiscard]] auto repository_of(const core::local_draft& aDraft) -> QString
		{
			const auto& repository = aDraft.Target.Target.Repository;
			return text_of(repository.Owner) + QLatin1Char{ '/' } + text_of(repository.Name);
		}

		/// Why the plan was refused, and what to do; the branch's own
		/// refusals are the branch step's.
		[[nodiscard]] auto refusal_words(const core::local_draft& aDraft, const core::local_publication_refusal aRefusal) -> QString
		{
			switch (aRefusal) {
			case core::local_publication_refusal::no_permission:
				return QObject::tr("This account cannot push to %1.").arg(repository_of(aDraft));
			case core::local_publication_refusal::no_account:
				return QObject::tr("Sign in to GitHub to create it.");
			case core::local_publication_refusal::invalid:
				return QObject::tr("The title is empty, or a field is longer than GitHub takes.");
			case core::local_publication_refusal::external_publisher:
				return QObject::tr("This draft's workflow publishes it.");
			case core::local_publication_refusal::stale:
			case core::local_publication_refusal::stale_plan:
			case core::local_publication_refusal::authority_changed:
			case core::local_publication_refusal::unauthorized:
				return QObject::tr("The draft or the account changed. Check again.");
			case core::local_publication_refusal::no_candidate:
			case core::local_publication_refusal::uncommitted:
			case core::local_publication_refusal::branch_missing:
			case core::local_publication_refusal::branch_differs:
			case core::local_publication_refusal::branch_unobserved:
			case core::local_publication_refusal::pull_request_exists:
			case core::local_publication_refusal::unresolved:
			case core::local_publication_refusal::linked:
				break;
			}
			return QObject::tr("The plan was refused (%1). Check again.").arg(text_of(core::name(aRefusal)));
		}
	} // namespace

	auto push_state_words(const std::optional<core::local_push_state> aState) -> QString
	{
		switch (aState.value_or(core::local_push_state::unobserved)) {
		case core::local_push_state::unobserved:  return QObject::tr("Not read from GitHub yet");
		case core::local_push_state::missing:     return QObject::tr("The branch is not on GitHub yet");
		case core::local_push_state::ahead:       return QObject::tr("Commits here to push");
		case core::local_push_state::up_to_date:  return QObject::tr("Seen on GitHub");
		case core::local_push_state::behind:
		case core::local_push_state::diverged:
		case core::local_push_state::unknown_tip: return QObject::tr("GitHub has commits this branch does not");
		}
		return { };
	}

	auto branch_step_words(const application::local_draft_workbench_projection& aProjection, const core::author_checklist& aChecklist, const QString& aFailure) -> QString
	{
		const auto& view   = aProjection.Publishing;
		const auto  pushed = aProjection.Draft && (view.Branch == core::hosted_branch_state::matches || core::draft_on_github(*aProjection.Draft));
		if (aChecklist.PushRun == core::push_run::running) {
			return QObject::tr("Pushing…");
		}
		if (view.Checking) {
			return QObject::tr("Reading GitHub…");
		}
		if (pushed) {
			return QObject::tr("Seen on GitHub");
		}
		if (aChecklist.PushRun == core::push_run::stopped) {
			const auto said = aFailure.trimmed().section(QLatin1Char{ '\n' }, 0, 0);
			return said.isEmpty() ? QObject::tr("The push stopped.") : QObject::tr("The push stopped: %1").arg(said);
		}
		if (view.Checked && view.Branch == core::hosted_branch_state::uncommitted) {
			return QObject::tr("This candidate includes uncommitted files. Commit them and refresh.");
		}
		// GitHub has what the worktree has, and the draft's candidate is older.
		if (aChecklist.CandidateBehind) {
			return QObject::tr("GitHub has newer commits than this candidate.");
		}
		if (aChecklist.PushOffered) {
			return aChecklist.Push != core::local_push_state::ahead || aChecklist.PushAhead == 0U ? QObject::tr("Not on GitHub yet")
				: aChecklist.PushAhead == 1U                                                      ? QObject::tr("1 commit to push")
																								  : QObject::tr("%1 commits to push").arg(aChecklist.PushAhead);
		}
		if (const auto push = aChecklist.Push; push == core::local_push_state::behind || push == core::local_push_state::diverged || push == core::local_push_state::unknown_tip) {
			return push_state_words(push);
		}
		if (!view.Checked) {
			return QObject::tr("Not checked on GitHub yet");
		}
		switch (view.Branch) {
		case core::hosted_branch_state::missing: return QObject::tr("Not on GitHub. Push it, then check again.");
		case core::hosted_branch_state::differs: return QObject::tr("GitHub has another commit. Push this candidate, then check again.");
		case core::hosted_branch_state::unobserved:
			return !view.Failure.empty() ? text_of(view.Failure) : !view.AccountAvailable ? QObject::tr("Sign in to GitHub to check it.")
																						  : QObject::tr("It could not be read on GitHub.");
		case core::hosted_branch_state::uncommitted:
		case core::hosted_branch_state::matches:     break;
		}
		return { };
	}

	auto creation_step_words(const application::local_draft_workbench_projection& aProjection, const core::author_checklist& aChecklist, const core::checklist_row& aRow) -> QString
	{
		if (!aProjection.Draft) {
			return { };
		}
		const auto& draft = *aProjection.Draft;
		const auto& view  = aProjection.Publishing;
		const auto  link  = aRow.Id == core::link_checklist_row_id;
		switch (aRow.Mark) {
		case core::checklist_mark::stopped:  return { };
		case core::checklist_mark::observed: return QObject::tr("Seen on GitHub");
		case core::checklist_mark::in_hand:  return link ? QObject::tr("Linking it…") : QObject::tr("Creating the draft pull request…");
		case core::checklist_mark::waiting:
			// Pushing would not help an account that may not push.
			return view.Refusal == core::local_publication_refusal::no_permission ? refusal_words(draft, *view.Refusal)
				: aChecklist.CandidateBehind                                      ? QObject::tr("After the refresh")
																				  : QObject::tr("After the push");
		case core::checklist_mark::not_yet:
		case core::checklist_mark::reported:
		case core::checklist_mark::reported_unmet: break;
		}
		if (link) {
			return view.AccountAvailable ? QObject::tr("Instead of creating one") : QObject::tr("Sign in to GitHub to link it.");
		}
		if (aChecklist.CreateReady) {
			return QObject::tr("A draft, into %1").arg(text_of(draft.Target.Target.Branch));
		}
		if (view.Refusal) {
			return refusal_words(draft, *view.Refusal);
		}
		return view.Checked && !view.AccountAvailable ? QObject::tr("Sign in to GitHub to create it.") : QObject::tr("Check the branch again first.");
	}

	auto pull_request_step_words(const core::local_draft& aDraft) -> QString
	{
		if (!aDraft.Publication || !aDraft.Publication->Journal.Link) {
			return core::draft_on_github(aDraft) ? QObject::tr("Seen on GitHub") : QObject::tr("Not run");
		}
		const auto& link = *aDraft.Publication->Journal.Link;
		auto        line = link.Adopted ? QObject::tr("It was open already; linked to this draft.") : QObject::tr("Linked to this draft.");
		if (link.Drifted) {
			line += QObject::tr(" Its head is not candidate %1: the stops stay with the candidate.").arg(aDraft.Publication->Plan.Candidate);
		}
		return line;
	}

	auto publication_banner(const core::local_draft& aDraft) -> std::optional<application::tour_publication_banner>
	{
		using remedy = application::tour_publication_remedy;
		if (!aDraft.Publication) {
			return std::nullopt;
		}
		const auto& journal = aDraft.Publication->Journal;
		switch (journal.Phase) {
		case core::local_publication_phase::uncertain:
			return application::tour_publication_banner{ .Title    = "The draft pull request may have been created.",
														 .Why      = journal.Reason,
														 .OnGitHub = "Not known yet. Nothing is sent again until GitHub has been read.",
														 .Actions  = { remedy::check_status } };
		case core::local_publication_phase::refused:
			return application::tour_publication_banner{
				.Title = "GitHub refused the draft pull request.", .Why = journal.Reason, .OnGitHub = "Nothing was created.", .Actions = { remedy::preview_again }
			};
		case core::local_publication_phase::linked:
			for (const auto& step : journal.FollowUps) {
				if (step.State == core::local_step_state::failed) {
					const auto tour = step.Kind == core::local_follow_up::tour;
					return application::tour_publication_banner{ .Title    = tour ? "The tour did not publish." : "The link was not recorded.",
																 .Why      = step.Reason,
																 .OnGitHub = "Draft pull request #" + std::to_string(journal.Link ? journal.Link->Number : 0U) + (tour ? " is on GitHub and linked to this draft." : " is on GitHub."),
																 .Actions  = { } };
				}
			}
			return std::nullopt;
		case core::local_publication_phase::prepared:
			if (journal.Create == core::local_step_state::not_sent && !journal.Reason.empty()) {
				// The reason says what GitHub has; the branch itself is there.
				return application::tour_publication_banner{ .Title = "The draft pull request was not created.", .Why = journal.Reason, .Actions = { remedy::preview_again } };
			}
			return std::nullopt;
		case core::local_publication_phase::authorized:
		case core::local_publication_phase::creating:
		case core::local_publication_phase::cancelled:  return std::nullopt;
		}
		return std::nullopt;
	}

	auto sent_lines(const core::local_draft& aDraft) -> std::vector<sent_line>
	{
		// The plan when one was made, else what the draft would send.
		const auto* const plan       = aDraft.Publication ? &aDraft.Publication->Plan : nullptr;
		const auto        repository = repository_of(aDraft);
		auto              lines      = std::vector<sent_line>{ };
		lines.push_back({ QObject::tr("From"), repository + QLatin1Char{ ' ' } + text_of(aDraft.Branch) });
		lines.push_back({ QObject::tr("Into"), repository + QLatin1Char{ ' ' } + text_of(aDraft.Target.Target.Branch) });
		if (plan != nullptr && !plan->Destination.Login.empty()) {
			lines.push_back({ QObject::tr("As"), text_of(plan->Destination.Login) });
		}
		if (const auto* const latest = core::latest_candidate(aDraft); latest != nullptr) {
			lines.push_back({ QObject::tr("Version"), QObject::tr("Candidate %1, %2").arg(latest->Ordinal).arg(text_of(core::canonical_hex(latest->Head).view()).left(7)) });
		}
		lines.push_back({ QObject::tr("Title"), text_of(aDraft.Title) });
		if (plan != nullptr && !plan->Unaccepted.empty()) {
			lines.push_back({ QObject::tr("Unresolved"), plan->Unaccepted.size() == 1U ? QObject::tr("1 stop not accepted") : QObject::tr("%1 stops not accepted").arg(plan->Unaccepted.size()) });
		}
		lines.push_back({ QObject::tr("Kept here"), QObject::tr("Local comments and conversations") });
		return lines;
	}
} // namespace bpr::qt::detail
