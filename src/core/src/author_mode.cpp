#include "bpr/core/author_mode.hpp"

#include "bpr/core/review_role.hpp"

#include <algorithm>
#include <ranges>

namespace bpr::core {
	namespace {
		/// [[BPR-2507]]. The rule the publication and Workflow areas read too.
		[[nodiscard]] auto linked(const local_draft& aDraft) noexcept -> bool { return draft_on_github(aDraft); }

		/// The draft's pull request by number: its association, its
		/// publication's link, or the one the window read.
		[[nodiscard]] auto number_of_pull_request(const local_draft& aDraft, const std::uint64_t aRead) -> std::uint64_t
		{
			if (const auto own = draft_pull_request_number(aDraft); own != 0U) {
				return own;
			}
			return linked(aDraft) ? aRead : 0U;
		}

		[[nodiscard]] auto runner_of(const workflow_action& aAction) noexcept -> checklist_runner
		{
			return aAction.Binding == workflow_binding::agent ? checklist_runner::agent : checklist_runner::companion;
		}

		/// What the action's last answer says. An agent answers in
		/// BetterPullReview's own lane, so its answer is seen, not reported.
		[[nodiscard]] auto answered_mark(const workflow_action& aAction, const workflow_action_record& aRecord) -> checklist_mark
		{
			switch (aRecord.State) {
			case workflow_action_state::idle:
				return checklist_mark::not_yet;
			case workflow_action_state::handed_off:
			case workflow_action_state::awaiting_input:
				return checklist_mark::in_hand;
			case workflow_action_state::reported:
				break;
			case workflow_action_state::failed:
			case workflow_action_state::interrupted:
			case workflow_action_state::uncertain:
				return checklist_mark::reported_unmet;
			}
			if (aAction.Binding == workflow_binding::agent) {
				return checklist_mark::observed;
			}
			const auto unmet = std::ranges::any_of(aRecord.Findings, [](const workflow_finding& aFinding) { return aFinding.State != workflow_finding_state::met; });
			return unmet || !aRecord.Limitations.empty() ? checklist_mark::reported_unmet : checklist_mark::reported;
		}

		[[nodiscard]] auto action_mark(const draft_workflow& aWorkflow, const workflow_action& aAction) -> checklist_mark
		{
			const auto* const record = find_record(aWorkflow, aAction.Id);
			return record == nullptr || record->Invocation == 0U ? checklist_mark::not_yet : answered_mark(aAction, *record);
		}

		/// A required check reported on an earlier candidate, or under an
		/// earlier revision, is not met on this one: it is to run again.
		[[nodiscard]] auto required_mark(const checklist_mark aMark, const std::optional<check_gap> aGap) noexcept -> checklist_mark
		{
			if (!aGap || aMark != checklist_mark::reported) {
				return aMark;
			}
			switch (*aGap) {
			case check_gap::earlier_candidate:
			case check_gap::earlier_configuration:
			case check_gap::never_run:
				return checklist_mark::not_yet;
			case check_gap::pending:
				return checklist_mark::in_hand;
			case check_gap::upstream_changed:
			case check_gap::finding:
			case check_gap::limitation:
				break;
			}
			return checklist_mark::reported_unmet;
		}

		void add_preparation(const local_draft& aDraft, const std::vector<check_status>& aChecks, std::vector<checklist_row>& aRows)
		{
			const auto& workflow = *aDraft.Workflow;
			for (const auto& action : workflow.Workflow.Actions) {
				if (action.Slot == workflow_slot::publish_draft || action.Slot == workflow_slot::finish_publication) {
					continue;
				}
				const auto check = std::ranges::find(aChecks, action.Id, &check_status::Action);
				auto       mark  = action_mark(workflow, action);
				if (check != aChecks.end()) {
					mark = required_mark(mark, check->Gap);
				}
				aRows.push_back({ .Id = action.Id, .Task = action.Task, .Section = checklist_section::prepare, .Runner = runner_of(action), .Mark = mark, .Required = action.Required });
			}
		}

		/// [[BPR-2629]]. Where the creation stands, from the draft's journal
		/// and the last read of GitHub.
		[[nodiscard]] auto creation_mark(const local_draft& aDraft, const checklist_facts& aFacts) -> checklist_mark
		{
			if (linked(aDraft)) {
				return checklist_mark::observed;
			}
			const auto* const journal = aDraft.Publication ? &aDraft.Publication->Journal : nullptr;
			const auto        phase   = journal == nullptr ? local_publication_phase::prepared : journal->Phase;
			// A lost answer stands until GitHub was read for it, whatever else is under way.
			if (phase == local_publication_phase::uncertain) {
				return checklist_mark::stopped;
			}
			if (aFacts.Publication.Creating || phase == local_publication_phase::authorized || phase == local_publication_phase::creating) {
				return checklist_mark::in_hand;
			}
			const auto pushed = aFacts.Branch == hosted_branch_state::matches;
			// Once GitHub's branch was read and is not the candidate, the push
			// comes first; the creation is confirmed anew after it.
			const auto pushFirst = !pushed && aFacts.Publication.Checked && aFacts.Branch != hosted_branch_state::unobserved;
			const auto failed    = phase == local_publication_phase::refused || (journal != nullptr && journal->Create == local_step_state::not_sent && !journal->Reason.empty());
			if (failed && !pushFirst) {
				return checklist_mark::stopped;
			}
			return pushed ? checklist_mark::not_yet : checklist_mark::waiting;
		}

		[[nodiscard]] auto publish_stage_of(const local_draft& aDraft, const author_checklist& aChecklist) -> publish_stage
		{
			if (linked(aDraft)) {
				return publish_stage::on_github;
			}
			if (aDraft.Publication && aDraft.Publication->Journal.Phase == local_publication_phase::uncertain) {
				return publish_stage::unknown;
			}
			if (aChecklist.OpenAlready != 0U) {
				return publish_stage::open_already;
			}
			return aChecklist.CreateReady && aChecklist.RequiredUnmet == 0U ? publish_stage::ready : publish_stage::not_on_github;
		}

		/// The tour goes with the pull request and is published from its own
		/// tab afterwards: one row says so while the draft has stops.
		void add_tour_publication(const local_draft& aDraft, std::vector<checklist_row>& aRows)
		{
			if (aDraft.Preparation.Tour.Stops.empty()) {
				return;
			}
			const auto isLinked = linked(aDraft);
			aRows.push_back({
				.Id      = std::string{ publish_tour_checklist_row_id },
				.Task    = "Publish the tour",
				.Section = checklist_section::publish,
				.Runner  = checklist_runner::author,
				.Mark    = isLinked ? checklist_mark::not_yet : checklist_mark::waiting,
				.Wait    = isLinked ? checklist_wait::none : checklist_wait::pull_request,
			});
		}

		void add_publication(const local_draft& aDraft, const checklist_facts& aFacts, author_checklist& aChecklist)
		{
			auto&      rows        = aChecklist.Rows;
			const auto isLinked    = linked(aDraft);
			const auto pushed      = isLinked || aFacts.Branch == hosted_branch_state::matches;
			const auto creation    = creation_mark(aDraft, aFacts);
			const auto lost        = aDraft.Publication && aDraft.Publication->Journal.Phase == local_publication_phase::uncertain;
			aChecklist.OpenAlready = isLinked || lost ? 0U : aFacts.Publication.OpenAlready;
			aChecklist.CreateReady = !isLinked && pushed && creation == checklist_mark::not_yet && aChecklist.OpenAlready == 0U && aFacts.Publication.Checked && aFacts.Publication.Planned
				&& aFacts.Publication.AccountAvailable && !aFacts.Publication.Refusal;
			rows.push_back({
				.Id      = std::string{ branch_checklist_row_id },
				.Task    = pushed ? "Branch is on GitHub" : aChecklist.CandidateBehind ? "Refresh the candidate"
																					   : "Push " + aDraft.Branch,
				.Section = checklist_section::publish,
				.Runner  = checklist_runner::betterpullreview,
				.Mark    = pushed                         ? checklist_mark::observed
					: aFacts.PushRun == push_run::running ? checklist_mark::in_hand
					: aFacts.PushRun == push_run::stopped ? checklist_mark::stopped
														  : checklist_mark::not_yet,
			});
			const auto addLink = [&rows, &aChecklist, &aFacts] {
				if (aChecklist.OpenAlready != 0U) {
					rows.push_back({
						.Id      = std::string{ link_checklist_row_id },
						.Task    = "Link #" + std::to_string(aChecklist.OpenAlready) + " to this draft",
						.Section = checklist_section::publish,
						.Runner  = checklist_runner::betterpullreview,
						.Mark    = aFacts.Publication.Creating ? checklist_mark::in_hand : checklist_mark::not_yet,
					});
				}
			};
			const auto* const workflow = aDraft.Workflow ? &*aDraft.Workflow : nullptr;
			const auto* const publish  = workflow == nullptr ? nullptr : [workflow]() -> const workflow_action* {
				const auto found = std::ranges::find(workflow->Workflow.Actions, workflow_slot::publish_draft, &workflow_action::Slot);
				return found == workflow->Workflow.Actions.end() ? nullptr : &*found;
			}();
			if (publish != nullptr && workflow->Publisher == workflow_publisher::external) {
				auto mark = isLinked ? checklist_mark::observed : action_mark(*workflow, *publish);
				auto wait = checklist_wait::none;
				if (mark == checklist_mark::not_yet && aChecklist.RequiredUnmet > 0U) {
					mark = checklist_mark::waiting;
					wait = checklist_wait::required_check;
				}
				// The plan is handed off once: in flight or answered, it is not ready again.
				aChecklist.CreateReady = aChecklist.CreateReady && mark == checklist_mark::not_yet;
				rows.push_back({ .Id = publish->Id, .Task = publish->Task, .Section = checklist_section::publish, .Runner = checklist_runner::companion, .Mark = mark, .Wait = wait });
				addLink();
				add_tour_publication(aDraft, rows);
				return;
			}
			if (aChecklist.OpenAlready != 0U) {
				// One is open from this branch: it is linked instead of creating another.
				addLink();
			} else {
				rows.push_back({
					.Id      = std::string{ create_checklist_row_id },
					.Task    = "Create the draft pull request",
					.Section = checklist_section::publish,
					.Runner  = checklist_runner::betterpullreview,
					.Mark    = creation,
					.Wait    = creation == checklist_mark::waiting ? checklist_wait::push : checklist_wait::none,
				});
			}
			add_tour_publication(aDraft, rows);
		}

		void add_follow_up(const local_draft& aDraft, std::vector<checklist_row>& aRows)
		{
			const auto& workflow = *aDraft.Workflow;
			const auto  isLinked = linked(aDraft);
			for (const auto& action : workflow.Workflow.Actions) {
				if (action.Slot != workflow_slot::finish_publication) {
					continue;
				}
				const auto mark = isLinked ? action_mark(workflow, action) : checklist_mark::waiting;
				aRows.push_back({
					.Id      = action.Id,
					.Task    = action.Task,
					.Section = checklist_section::follow_up,
					.Runner  = runner_of(action),
					.Mark    = mark,
					.Wait    = isLinked ? checklist_wait::none : checklist_wait::pull_request,
				});
			}
		}
	} // namespace

	auto stable_name(const author_case aCase) noexcept -> std::string_view
	{
		switch (aCase) {
		case author_case::local_draft:        return "local_draft";
		case author_case::draft_pull_request: return "draft_pull_request";
		case author_case::open_pull_request:  return "open_pull_request";
		}
		return "local_draft";
	}

	auto author_case_of(const author_facts& aFacts) noexcept -> std::optional<author_case>
	{
		if (aFacts.LocalDraft) {
			if (!aFacts.Linked) {
				return author_case::local_draft;
			}
			if (aFacts.PullRequest && !aFacts.Open) {
				return std::nullopt;
			}
			return aFacts.Draft ? author_case::draft_pull_request : author_case::open_pull_request;
		}
		if (!aFacts.PullRequest || !aFacts.Open || aFacts.Author.empty() || !same_login(aFacts.Author, aFacts.Viewer)) {
			return std::nullopt;
		}
		return aFacts.Draft ? author_case::draft_pull_request : author_case::open_pull_request;
	}

	auto stable_name(const author_mode aMode) noexcept -> std::string_view
	{
		switch (aMode) {
		case author_mode::overview: return "overview";
		case author_mode::review:   return "review";
		case author_mode::discuss:  return "discuss";
		case author_mode::author:   return "author";
		}
		return "overview";
	}

	auto opening_mode(const std::optional<author_case> aCase, const std::optional<author_mode> aLeftIn, const author_mode aOtherwise) noexcept -> author_mode
	{
		const auto local = aCase == std::optional{ author_case::local_draft };
		if (aLeftIn) {
			const auto absent = (*aLeftIn == author_mode::author && !aCase) || (local && *aLeftIn == author_mode::discuss);
			if (!absent) {
				return *aLeftIn;
			}
		}
		if (local || aCase == std::optional{ author_case::draft_pull_request }) {
			return author_mode::author;
		}
		return aOtherwise == author_mode::author && !aCase ? author_mode::overview : aOtherwise;
	}

	auto pull_request_opening_mode(const std::optional<author_case> aCase, const author_mode aSetting) noexcept -> author_mode
	{
		return aSetting == author_mode::author && !aCase ? author_mode::overview : aSetting;
	}

	auto stable_name(const discuss_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case discuss_refusal::none:                return "none";
		case discuss_refusal::no_pull_request:     return "no_pull_request";
		case discuss_refusal::conversation_unread: return "conversation_unread";
		}
		return "none";
	}

	namespace {
		/// [[BPR-2652]], [[BPR-2684]]. The window has read the pull request the
		/// draft is of: the repository the draft is associated with, or, linked
		/// by its publication, the one it targets, and the same number.
		[[nodiscard]] auto read_pull_request_of(const local_draft& aDraft, const std::string_view aOwner, const std::string_view aRepository, const std::uint64_t aNumber) noexcept -> bool
		{
			const auto& owner      = aDraft.Association ? aDraft.Association->Owner : aDraft.Target.Target.Repository.Owner;
			const auto& repository = aDraft.Association ? aDraft.Association->Name : aDraft.Target.Target.Repository.Name;
			const auto  number     = draft_pull_request_number(aDraft);
			return number != 0U && aNumber == number && !owner.empty() && same_login(owner, aOwner) && !repository.empty() && same_login(repository, aRepository);
		}
	} // namespace

	auto discuss_refusal_of(const discuss_facts& aFacts) noexcept -> discuss_refusal
	{
		if (aFacts.Draft == nullptr) {
			return discuss_refusal::none;
		}
		const auto& draft = *aFacts.Draft;
		if (!linked(draft)) {
			return discuss_refusal::no_pull_request;
		}
		return read_pull_request_of(draft, aFacts.ReadOwner, aFacts.ReadRepository, aFacts.ReadNumber) ? discuss_refusal::none : discuss_refusal::conversation_unread;
	}

	auto stable_name(const window_subject aSubject) noexcept -> std::string_view
	{
		switch (aSubject) {
		case window_subject::pull_request:          return "pull_request";
		case window_subject::local_draft:           return "local_draft";
		case window_subject::pull_request_worktree: return "pull_request_worktree";
		}
		return "pull_request";
	}

	auto window_subject_of(const local_draft* const aDraft) noexcept -> window_subject
	{
		if (aDraft == nullptr) {
			return window_subject::pull_request;
		}
		return linked(*aDraft) ? window_subject::pull_request_worktree : window_subject::local_draft;
	}

	auto stable_name(const title_chip aChip) noexcept -> std::string_view
	{
		switch (aChip) {
		case title_chip::none:  return "none";
		case title_chip::local: return "local";
		case title_chip::draft: return "draft";
		}
		return "none";
	}

	auto decide_title_identity(const title_facts& aFacts) noexcept -> title_identity
	{
		auto identity = title_identity{ .Subject = window_subject_of(aFacts.Draft) };
		switch (identity.Subject) {
		case window_subject::pull_request:
			identity.Read = aFacts.ReadNumber != 0U;
			identity.Chip = identity.Read && aFacts.ReadDraft ? title_chip::draft : title_chip::none;
			break;
		case window_subject::local_draft:
			identity.Chip = title_chip::local;
			break;
		case window_subject::pull_request_worktree:
			identity.Number = draft_pull_request_number(*aFacts.Draft);
			identity.Read   = read_pull_request_of(*aFacts.Draft, aFacts.ReadOwner, aFacts.ReadRepository, aFacts.ReadNumber);
			identity.Chip   = identity.Read && aFacts.ReadDraft ? title_chip::draft : title_chip::none;
			break;
		}
		return identity;
	}

	auto draft_author_case(const title_facts& aFacts) noexcept -> std::optional<author_case>
	{
		if (aFacts.Draft == nullptr) {
			return std::nullopt;
		}
		const auto identity = decide_title_identity(aFacts);
		if (identity.Subject != window_subject::pull_request_worktree) {
			return author_case_of({ .LocalDraft = true, .Linked = false });
		}
		const auto& draft     = *aFacts.Draft;
		const auto  published = draft.Publication && draft.Publication->Journal.Phase == local_publication_phase::linked && draft.Publication->Journal.Link;
		const auto  isDraft   = identity.Read ? aFacts.ReadDraft : published && draft.Publication->Journal.Link->Draft;
		return author_case_of({ .LocalDraft = true, .Linked = true, .Draft = isDraft });
	}

	auto decide_preparation_row(const local_draft& aDraft) -> preparation_row
	{
		const auto identity = decide_title_identity({ .Draft = &aDraft });
		if (identity.Subject != window_subject::pull_request_worktree) {
			return { .Chip = title_chip::local, .Words = "Local", .Description = "Local draft, not on GitHub" };
		}
		const auto named = identity.Number != 0U ? "Pull request #" + std::to_string(identity.Number) : std::string{ "Pull request" };
		return { .Chip = title_chip::none, .Words = named, .Description = named + ", on GitHub" };
	}

	auto stable_name(const progress_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case progress_refusal::none:                return "none";
		case progress_refusal::no_pull_request:     return "no_pull_request";
		case progress_refusal::pull_request_unread: return "pull_request_unread";
		}
		return "none";
	}

	auto progress_refusal_of(const discuss_facts& aFacts) noexcept -> progress_refusal
	{
		if (aFacts.Draft == nullptr) {
			return progress_refusal::none;
		}
		if (!linked(*aFacts.Draft)) {
			return progress_refusal::no_pull_request;
		}
		return read_pull_request_of(*aFacts.Draft, aFacts.ReadOwner, aFacts.ReadRepository, aFacts.ReadNumber) ? progress_refusal::none : progress_refusal::pull_request_unread;
	}

	auto decide_file_progress(const file_progress_facts& aFacts) noexcept -> file_progress
	{
		if (!aFacts.Worktree) {
			// The pull request's own surface: its selected file is in front.
			return { .Shown = true, .Live = true };
		}
		switch (aFacts.Refusal) {
		case progress_refusal::no_pull_request:
			return { };
		case progress_refusal::pull_request_unread:
			return { .Shown = true, .Why = "Review progress waits until the pull request is read." };
		case progress_refusal::none:
			break;
		}
		if (!aFacts.Comparing) {
			return { .Shown = true, .Why = "Select a file's comparison first." };
		}
		if (!aFacts.Listed) {
			return { .Shown = true, .Why = "This file is not in the pull request on GitHub yet: there is no review progress to keep for it." };
		}
		if (!aFacts.Held) {
			return { .Shown = true, .Ask = true, .Why = "Reading this file's review progress." };
		}
		return { .Shown = true, .Live = true };
	}

	auto local_code_mode(const author_mode aShown, const bool aTourInFront) noexcept -> author_mode
	{
		if (aShown == author_mode::author && !aTourInFront) {
			return author_mode::author;
		}
		return author_mode::review;
	}

	auto stable_name(const left_drawer_tab aTab) noexcept -> std::string_view
	{
		switch (aTab) {
		case left_drawer_tab::files:       return "files";
		case left_drawer_tab::search:      return "search";
		case left_drawer_tab::this_update: return "this_update";
		case left_drawer_tab::worktree:    return "worktree";
		}
		return "files";
	}

	auto left_drawer_tabs::holds(const left_drawer_tab aTab) const noexcept -> bool
	{
		switch (aTab) {
		case left_drawer_tab::files:       return Files;
		case left_drawer_tab::search:      return Search;
		case left_drawer_tab::this_update: return ThisUpdate;
		case left_drawer_tab::worktree:    return Worktree;
		}
		return false;
	}

	auto decide_left_drawer_tabs(const left_drawer_facts& aFacts) noexcept -> left_drawer_tabs
	{
		// Author on a pull request with no worktree here: the request for one.
		if (aFacts.Authoring && !aFacts.Draft) {
			return { .Worktree = true, .Entry = left_drawer_tab::worktree };
		}
		// Author's own tab beside the reader's two; Author opens on it.
		if (aFacts.Authoring && aFacts.AuthorGit) {
			return { .Files = true, .Search = true, .ThisUpdate = true, .Entry = left_drawer_tab::this_update };
		}
		return { .Files = true, .Search = true, .Entry = left_drawer_tab::files };
	}

	auto stable_name(const author_handoff aHandoff) noexcept -> std::string_view
	{
		switch (aHandoff) {
		case author_handoff::create_draft_pull_request: return "create_draft_pull_request";
		case author_handoff::hand_off_plan:             return "hand_off_plan";
		case author_handoff::ready_for_review:          return "ready_for_review";
		case author_handoff::publish_update:            return "publish_update";
		}
		return "create_draft_pull_request";
	}

	auto author_handoff_of(const author_case aCase, const workflow_publisher aPublisher) noexcept -> author_handoff
	{
		switch (aCase) {
		case author_case::local_draft:
			return aPublisher == workflow_publisher::external ? author_handoff::hand_off_plan : author_handoff::create_draft_pull_request;
		case author_case::draft_pull_request:
			return author_handoff::ready_for_review;
		case author_case::open_pull_request:
			return author_handoff::publish_update;
		}
		return author_handoff::create_draft_pull_request;
	}

	auto stable_name(const checklist_mark aMark) noexcept -> std::string_view
	{
		switch (aMark) {
		case checklist_mark::not_yet:        return "not_yet";
		case checklist_mark::waiting:        return "waiting";
		case checklist_mark::in_hand:        return "in_hand";
		case checklist_mark::observed:       return "observed";
		case checklist_mark::reported:       return "reported";
		case checklist_mark::reported_unmet: return "reported_unmet";
		case checklist_mark::stopped:        return "stopped";
		}
		return "not_yet";
	}

	auto stable_name(const publish_stage aStage) noexcept -> std::string_view
	{
		switch (aStage) {
		case publish_stage::none:          return "none";
		case publish_stage::not_on_github: return "not_on_github";
		case publish_stage::ready:         return "ready";
		case publish_stage::unknown:       return "unknown";
		case publish_stage::open_already:  return "open_already";
		case publish_stage::on_github:     return "on_github";
		}
		return "none";
	}

	auto decide_author_checklist(const checklist_facts& aFacts) -> author_checklist
	{
		auto checklist = author_checklist{ };
		if (aFacts.Draft == nullptr) {
			// A pull request with no worktree here: the row that stands for
			// it, and where the pull request is. It was read from GitHub, so
			// it is on GitHub whichever host that is, and nothing here offers
			// to create it ([[BPR-2460]]).
			checklist.PullRequest = aFacts.PullRequest;
			checklist.Rows.push_back({
				.Id      = std::string{ worktree_checklist_row_id },
				.Task    = "Your worktree",
				.Section = checklist_section::prepare,
				.Runner  = checklist_runner::author,
				.Mark    = aFacts.WorktreeSetUp ? checklist_mark::observed : checklist_mark::waiting,
				.Wait    = aFacts.WorktreeSetUp ? checklist_wait::none : checklist_wait::worktree,
			});
			if (aFacts.Case != author_case::local_draft) {
				checklist.Rows.push_back({
					.Id      = std::string{ pull_request_checklist_row_id },
					.Task    = aFacts.Case == author_case::draft_pull_request ? "The draft pull request is on GitHub" : "The pull request is on GitHub",
					.Section = checklist_section::publish,
					.Runner  = checklist_runner::betterpullreview,
					.Mark    = checklist_mark::observed,
				});
			}
			return checklist;
		}
		const auto& draft     = *aFacts.Draft;
		checklist.Drafted     = true;
		checklist.Publishable = !draft_associated_only(draft);
		if (aFacts.Push) {
			checklist.Push        = aFacts.Push->State;
			checklist.PushOffered = aFacts.Push->Offered && (aFacts.Push->State == local_push_state::ahead || aFacts.Push->State == local_push_state::missing);
			checklist.PushAhead   = aFacts.PushAhead;
			checklist.PushRun     = aFacts.PushRun;
			checklist.CandidateBehind
				= !linked(draft) && aFacts.Publication.Checked && aFacts.Branch == hosted_branch_state::differs && aFacts.Push->State == local_push_state::up_to_date;
		}
		checklist.PullRequest   = number_of_pull_request(draft, aFacts.PullRequest);
		const auto checks       = draft.Workflow ? required_checks(draft) : std::vector<check_status>{ };
		checklist.RequiredUnmet = static_cast<std::size_t>(std::ranges::count_if(checks, [](const check_status& aCheck) { return aCheck.Gap.has_value(); }));
		if (draft.Workflow) {
			add_preparation(draft, checks, checklist.Rows);
		}
		if (aFacts.Case == author_case::local_draft) {
			add_publication(draft, aFacts, checklist);
			checklist.Stage = publish_stage_of(draft, checklist);
		} else {
			// [[BPR-2508]]. The pull request is on GitHub; what may not be is
			// the author's latest commits. One row says so, and offers Push
			// only while commits wait.
			// [[BPR-2602]]. Update from target with agent, before the push
			// that sends its merge: an agent row, in the author's worktree.
			if (aFacts.UpdateTarget && !aFacts.UpdateTarget->empty()) {
				checklist.Rows.push_back({
					.Id      = std::string{ update_checklist_row_id },
					.Task    = "Update from " + *aFacts.UpdateTarget,
					.Section = checklist_section::publish,
					.Runner  = checklist_runner::agent,
					.Mark    = aFacts.UpdateRunning ? checklist_mark::in_hand : checklist_mark::not_yet,
				});
			}
			if (aFacts.Push) {
				checklist.Rows.push_back({
					.Id      = std::string{ push_checklist_row_id },
					.Task    = "Your commits are on GitHub",
					.Section = checklist_section::publish,
					.Runner  = checklist_runner::betterpullreview,
					.Mark    = aFacts.PushRun == push_run::running           ? checklist_mark::in_hand
						: aFacts.Push->State == local_push_state::up_to_date ? checklist_mark::observed
						: aFacts.PushRun == push_run::stopped                ? checklist_mark::stopped
																			 : checklist_mark::not_yet,
				});
			}
			checklist.Rows.push_back({
				.Id      = std::string{ pull_request_checklist_row_id },
				.Task    = aFacts.Case == author_case::draft_pull_request ? "The draft pull request is on GitHub" : "The pull request is on GitHub",
				.Section = checklist_section::publish,
				.Runner  = checklist_runner::betterpullreview,
				.Mark    = linked(draft) ? checklist_mark::observed : checklist_mark::not_yet,
			});
		}
		if (draft.Workflow) {
			add_follow_up(draft, checklist.Rows);
		}
		checklist.Ready = checklist.RequiredUnmet == 0U
			&& std::ranges::none_of(checklist.Rows, [](const checklist_row& aRow) {
							  return aRow.Section == checklist_section::prepare && (aRow.Mark == checklist_mark::in_hand || aRow.Mark == checklist_mark::reported_unmet);
						  });
		return checklist;
	}
} // namespace bpr::core
