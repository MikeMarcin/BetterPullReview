#include "bpr/core/author_worktree.hpp"

#include "bpr/core/utf8.hpp"

#include <algorithm>
#include <ranges>
#include <utility>

namespace bpr::core {
	namespace {
		/// No hook of the clone runs for the fetch or the new worktree's
		/// checkout: a hooks path that holds none.
		constexpr auto no_hooks = std::string_view{ "core.hooksPath=/dev/null" };

		[[nodiscard]] auto folded(const std::string_view aText) -> std::string
		{
			auto text = std::string{ aText };
			std::ranges::transform(text, text.begin(), [](const char aByte) { return aByte >= 'A' && aByte <= 'Z' ? static_cast<char>(aByte - 'A' + 'a') : aByte; });
			return text;
		}

		/// A branch name Git accepts and a command can carry as one argument.
		[[nodiscard]] auto plain_branch(const std::string_view aBranch) -> bool
		{
			return !aBranch.empty() && aBranch.size() <= 255U && aBranch.front() != '-' && aBranch.front() != '/' && aBranch.back() != '/' && aBranch.find("..") == std::string_view::npos
				&& aBranch.find("//") == std::string_view::npos && !aBranch.ends_with(".lock") && utf8::valid(aBranch) && std::ranges::none_of(aBranch, [](const char aByte) {
					   const auto byte = static_cast<unsigned char>(aByte);
					   return byte <= 0x20U || byte == 0x7FU || aByte == '~' || aByte == '^' || aByte == ':' || aByte == '?' || aByte == '*' || aByte == '[' || aByte == '\\';
				   });
		}

		/// A remote's name as its clone's configuration may write it: one
		/// path component of a ref, and one argument.
		[[nodiscard]] auto plain_remote(const std::string_view aRemote) -> bool
		{
			return plain_branch(aRemote) && aRemote.find('/') == std::string_view::npos && aRemote.find('+') == std::string_view::npos;
		}

		/// [[BPR-2603]]. A drive-absolute Windows path, `C:/…` or `C:\…`, as Git
		/// for Windows lists a worktree and a Windows folder chooser names one.
		[[nodiscard]] auto windows_drive_path(const std::string_view aPath) -> bool
		{
			return aPath.size() >= 3U && ((aPath[0] >= 'A' && aPath[0] <= 'Z') || (aPath[0] >= 'a' && aPath[0] <= 'z')) && aPath[1] == ':' && (aPath[2] == '/' || aPath[2] == '\\');
		}

		/// The bytes that separate a path's folders: `/`, and in a Windows
		/// drive path `\` as well.
		[[nodiscard]] auto separators(const std::string_view aPath) -> std::string_view { return windows_drive_path(aPath) ? std::string_view{ "/\\" } : std::string_view{ "/" }; }

		/// The separator a path joins a folder with: its root's, so `C:\work`
		/// keeps backslashes and `C:/work` and `/work` keep slashes.
		[[nodiscard]] auto joiner(const std::string_view aPath) -> char { return windows_drive_path(aPath) ? aPath[2] : '/'; }

		/// The length of a path's root: `/`, or `C:/` in a Windows drive path.
		[[nodiscard]] auto root_length(const std::string_view aPath) -> std::size_t { return windows_drive_path(aPath) ? 3U : 1U; }

		/// An absolute POSIX path, or ([[BPR-2603]]) a drive-absolute Windows
		/// path, with no `.` or `..` component and no control byte.
		[[nodiscard]] auto plain_absolute_path(const std::string_view aPath) -> bool
		{
			if (aPath.size() < 2U || aPath.size() > 4096U || (aPath.front() != '/' && !windows_drive_path(aPath)) || !utf8::valid(aPath)
				|| std::ranges::any_of(aPath, [](const char aByte) { return static_cast<unsigned char>(aByte) < 0x20U || aByte == 0x7F; })) {
				return false;
			}
			const auto separator = separators(aPath);
			auto       rest      = aPath.substr(root_length(aPath));
			while (true) {
				const auto end     = rest.find_first_of(separator);
				const auto segment = rest.substr(0U, end);
				if (segment == "." || segment == "..") {
					return false;
				}
				if (end == std::string_view::npos) {
					return true;
				}
				rest.remove_prefix(end + 1U);
			}
		}

		[[nodiscard]] auto without_trailing_slashes(std::string_view aPath) -> std::string_view
		{
			const auto separator = separators(aPath);
			while (aPath.size() > root_length(aPath) && separator.find(aPath.back()) != std::string_view::npos) {
				aPath.remove_suffix(1U);
			}
			return aPath;
		}

		[[nodiscard]] auto shell_word(const std::string_view aText) -> std::string
		{
			const auto safe = !aText.empty() && std::ranges::all_of(aText, [](const char aByte) {
				return (aByte >= 'a' && aByte <= 'z') || (aByte >= 'A' && aByte <= 'Z') || (aByte >= '0' && aByte <= '9') || aByte == '/' || aByte == '.' || aByte == '_' || aByte == '-'
					|| aByte == '+' || aByte == ':' || aByte == '@' || aByte == ',' || aByte == '=';
			});
			if (safe) {
				return std::string{ aText };
			}
			auto out = std::string{ "'" };
			for (const auto byte : aText) {
				if (byte == '\'') {
					out += "'\\''";
				} else {
					out += byte;
				}
			}
			return out + "'";
		}

		[[nodiscard]] auto command_text(const std::span<const std::string> aArguments) -> std::string
		{
			auto text = std::string{ "git" };
			for (const auto& argument : aArguments) {
				text += ' ';
				text += shell_word(argument);
			}
			return text;
		}

		/// The first remote of a clone's configuration that names a repository.
		[[nodiscard]] auto remote_naming(const std::span<const git_remote> aRemotes, const remote_location& aRepository) -> std::optional<std::string>
		{
			for (const auto& remote : aRemotes) {
				const auto location = normalize_remote_url(remote.Url);
				if (location && same_hosted_repository(*location, aRepository) && plain_remote(remote.Name)) {
					return remote.Name;
				}
			}
			return std::nullopt;
		}

		[[nodiscard]] auto destination_naming(const std::span<const hosted_destination> aRemotes, const remote_location& aRepository) -> std::optional<std::string>
		{
			const auto found = std::ranges::find_if(aRemotes, [&aRepository](const hosted_destination& aRemote) { return same_hosted_repository(aRemote.Repository, aRepository); });
			return found == aRemotes.end() ? std::nullopt : std::optional{ found->Remote };
		}

		[[nodiscard]] auto named(const remote_location& aRepository) noexcept -> bool
		{
			return !aRepository.Host.empty() && !aRepository.Owner.empty() && !aRepository.Name.empty();
		}
	} // namespace

	auto valid(const pull_request_checkout& aPullRequest) noexcept -> bool
	{
		return aPullRequest.Number != 0U && named(aPullRequest.Repository) && named(aPullRequest.HeadRepository) && plain_branch(aPullRequest.HeadRef) && plain_branch(aPullRequest.BaseRef)
			&& aPullRequest.Head.has_value();
	}

	auto same_hosted_repository(const remote_location& aLeft, const remote_location& aRight) noexcept -> bool
	{
		return folded(aLeft.Host) == folded(aRight.Host) && folded(aLeft.Owner) == folded(aRight.Owner) && folded(aLeft.Name) == folded(aRight.Name);
	}

	auto stable_name(const head_relation aRelation) noexcept -> std::string_view
	{
		switch (aRelation) {
		case head_relation::same:     return "same";
		case head_relation::ahead:    return "ahead";
		case head_relation::behind:   return "behind";
		case head_relation::diverged: return "diverged";
		case head_relation::unknown:  return "unknown";
		}
		return "unknown";
	}

	auto relate_heads(const git_commit_oid& aLocal, const git_commit_oid& aPullRequest, const std::optional<std::vector<git_commit_oid>>& aBases) -> head_relation
	{
		if (aLocal == aPullRequest) {
			return head_relation::same;
		}
		if (!aBases) {
			return head_relation::unknown;
		}
		if (std::ranges::find(*aBases, aPullRequest) != aBases->end()) {
			return head_relation::ahead;
		}
		if (std::ranges::find(*aBases, aLocal) != aBases->end()) {
			return head_relation::behind;
		}
		return head_relation::diverged;
	}

	auto relate_counts(const std::uint32_t aAhead, const std::uint32_t aBehind) noexcept -> head_relation
	{
		if (aAhead != 0U && aBehind != 0U) {
			return head_relation::diverged;
		}
		if (aBehind != 0U) {
			return head_relation::behind;
		}
		return aAhead != 0U ? head_relation::ahead : head_relation::same;
	}

	auto stable_name(const worktree_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case worktree_refusal::none:                    return "none";
		case worktree_refusal::pull_request_unknown:    return "pull_request_unknown";
		case worktree_refusal::not_a_checkout:          return "not_a_checkout";
		case worktree_refusal::unreadable:              return "unreadable";
		case worktree_refusal::unsupported_repository:  return "unsupported_repository";
		case worktree_refusal::no_branch:               return "no_branch";
		case worktree_refusal::other_repository:        return "other_repository";
		case worktree_refusal::base_repository_missing: return "base_repository_missing";
		case worktree_refusal::other_branch:            return "other_branch";
		case worktree_refusal::behind:                  return "behind";
		case worktree_refusal::diverged:                return "diverged";
		case worktree_refusal::head_missing:            return "head_missing";
		case worktree_refusal::base_branch_missing:     return "base_branch_missing";
		case worktree_refusal::moved:                   return "moved";
		case worktree_refusal::store:                   return "store";
		case worktree_refusal::git_unavailable:         return "git_unavailable";
		case worktree_refusal::invalid_destination:     return "invalid_destination";
		case worktree_refusal::local_branch_behind:     return "local_branch_behind";
		case worktree_refusal::local_branch_diverged:   return "local_branch_diverged";
		case worktree_refusal::fetch_failed:            return "fetch_failed";
		case worktree_refusal::add_failed:              return "add_failed";
		case worktree_refusal::cancelled:               return "cancelled";
		case worktree_refusal::uncommitted_changes:     return "uncommitted_changes";
		case worktree_refusal::operation_in_progress:   return "operation_in_progress";
		case worktree_refusal::head_not_fetched:        return "head_not_fetched";
		case worktree_refusal::update_failed:           return "update_failed";
		}
		return "none";
	}

	auto decide_worktree_choice(const pull_request_checkout& aPullRequest, const checkout_facts& aFacts) -> worktree_verdict
	{
		auto       verdict = worktree_verdict{ .Relation = aFacts.Relation };
		const auto refuse  = [&verdict](const worktree_refusal aRefusal) {
			verdict.Refusal = aRefusal;
			return verdict;
		};
		if (!valid(aPullRequest)) {
			return refuse(worktree_refusal::pull_request_unknown);
		}
		if (aFacts.Source == source_state::unreadable) {
			return refuse(worktree_refusal::unreadable);
		}
		auto head = destination_naming(aFacts.Remotes, aPullRequest.HeadRepository);
		auto base = destination_naming(aFacts.Remotes, aPullRequest.Repository);
		if (!head && !base) {
			return refuse(worktree_refusal::other_repository);
		}
		if (!base) {
			verdict.HeadRemote = std::move(*head);
			return refuse(worktree_refusal::base_repository_missing);
		}
		// [[BPR-2510]]. A fork's pull request needs no remote for the fork:
		// the base has its head as `refs/pull/N/head`.
		verdict.HeadRemote = head ? std::move(*head) : std::string{ };
		verdict.BaseRemote = std::move(*base);
		if (aFacts.Source != source_state::branch || !aFacts.Head) {
			return refuse(worktree_refusal::no_branch);
		}
		if (!pull_request_branch(aPullRequest, aFacts.Branch, aFacts.Tracking, aFacts.Relation == head_relation::same)) {
			return refuse(worktree_refusal::other_branch);
		}
		switch (aFacts.Relation) {
		case head_relation::same:
		case head_relation::ahead:    return verdict;
		case head_relation::behind:   return refuse(worktree_refusal::behind);
		case head_relation::diverged: return refuse(worktree_refusal::diverged);
		case head_relation::unknown:  return refuse(worktree_refusal::head_missing);
		}
		return refuse(worktree_refusal::head_missing);
	}

	auto pull_request_tracking_ref(const std::string_view aRemote, const std::uint64_t aNumber) -> std::string
	{
		return "refs/remotes/" + std::string{ aRemote } + "/pull/" + std::to_string(aNumber) + "/head";
	}

	auto pull_request_branch(const pull_request_checkout& aPullRequest, const std::string_view aBranch, const branch_tracking aTracking, const bool aAtHead) -> bool
	{
		switch (aTracking) {
		case branch_tracking::pull_request: return true;
		case branch_tracking::other:        return false;
		case branch_tracking::none:         break;
		}
		// The base branch's name at the head is a pull request with no
		// commits of its own yet, never its branch.
		return aBranch == aPullRequest.HeadRef || (aAtHead && !aBranch.empty() && aBranch != aPullRequest.BaseRef);
	}

	auto make_worktree_fetch_command(const std::string_view aDirectory, const std::string_view aRemote, const std::span<const std::string> aBranches, const std::uint64_t aPullRequest)
		-> std::optional<worktree_fetch_command>
	{
		if (!plain_absolute_path(aDirectory) || !plain_remote(aRemote) || (aBranches.empty() && aPullRequest == 0U) || aBranches.size() > 2U
			|| !std::ranges::all_of(aBranches, plain_branch)) {
			return std::nullopt;
		}
		auto command = worktree_fetch_command{
			.Directory   = std::string{ aDirectory },
			.Remote      = std::string{ aRemote },
			.Branches    = { aBranches.begin(), aBranches.end() },
			.PullRequest = aPullRequest,
			.Arguments   = { "-c", std::string{ no_hooks }, "fetch", "--no-tags", "--no-recurse-submodules", std::string{ aRemote } },
			.Text        = { },
		};
		if (aPullRequest != 0U) {
			// [[BPR-2510]]. A fork's head, as its base repository keeps it.
			command.Arguments.push_back("+refs/pull/" + std::to_string(aPullRequest) + "/head:" + pull_request_tracking_ref(aRemote, aPullRequest));
		}
		for (const auto& branch : aBranches) {
			// The remote's own tracking ref, as an ordinary fetch writes it;
			// the + follows a branch its author rewrote.
			auto refspec = std::string{ "+refs/heads/" };
			refspec += branch;
			refspec += ":refs/remotes/";
			refspec += aRemote;
			refspec += '/';
			refspec += branch;
			command.Arguments.push_back(std::move(refspec));
		}
		command.Text = command_text(command.Arguments);
		return command;
	}

	auto make_worktree_add_command(const std::string_view aDirectory, const std::string_view aPath, const std::string_view aBranch, const std::string_view aRemote, const bool aCreate,
								   const std::string_view aStart) -> std::optional<worktree_add_command>
	{
		if (!plain_absolute_path(aDirectory) || !plain_absolute_path(aPath) || separators(aPath).find(aPath.back()) != std::string_view::npos || !plain_branch(aBranch) || !plain_remote(aRemote)
			|| (!aStart.empty() && (!aStart.starts_with("refs/remotes/") || !plain_branch(aStart)))) {
			return std::nullopt;
		}
		auto command = worktree_add_command{
			.Directory = std::string{ aDirectory },
			.Path      = std::string{ aPath },
			.Branch    = std::string{ aBranch },
			.Remote    = std::string{ aRemote },
			.Create    = aCreate,
			.Start     = aCreate ? std::string{ aStart } : std::string{ },
			.Arguments = { "-c", std::string{ no_hooks }, "worktree", "add" },
			.Text      = { },
		};
		if (aCreate) {
			if (!command.Start.empty()) {
				// [[BPR-2510]]. A pull request's ref is no branch of the remote:
				// Git would guess an upstream that does not exist. The branch
				// keeps the head's own name instead, which is how it is known.
				command.Arguments.emplace_back("--no-track");
			}
			auto start = command.Start.empty() ? "refs/remotes/" + std::string{ aRemote } + "/" + std::string{ aBranch } : command.Start;
			command.Arguments.insert(command.Arguments.end(), { "-b", std::string{ aBranch }, std::string{ aPath }, std::move(start) });
		} else {
			command.Arguments.insert(command.Arguments.end(), { std::string{ aPath }, std::string{ aBranch } });
		}
		command.Text = command_text(command.Arguments);
		return command;
	}

	auto worktree_folder_name(const std::string_view aClone, const std::uint64_t aNumber) -> std::string
	{
		const auto clone = without_trailing_slashes(aClone);
		const auto slash = clone.find_last_of(separators(clone));
		auto       name  = std::string{ slash == std::string_view::npos ? clone : clone.substr(slash + 1U) };
		if (name.empty() || name == "." || name == "..") {
			name = "worktree";
		}
		return name + "-pr-" + std::to_string(aNumber);
	}

	auto default_worktree_parent(const std::string_view aClone) -> std::string
	{
		const auto clone = without_trailing_slashes(aClone);
		const auto slash = clone.find_last_of(separators(clone));
		if (slash == std::string_view::npos || clone.size() <= root_length(clone)) {
			return { };
		}
		// The root is the parent of a folder directly in it: `/`, or `C:/`.
		return slash + 1U == root_length(clone) ? std::string{ clone.substr(0U, slash + 1U) } : std::string{ clone.substr(0U, slash) };
	}

	auto plan_worktree_setup(const pull_request_checkout& aPullRequest, const std::string_view aClone, const std::span<const git_remote> aRemotes, const std::string_view aParent)
		-> std::expected<worktree_setup_plan, worktree_refusal>
	{
		if (!valid(aPullRequest)) {
			return std::unexpected{ worktree_refusal::pull_request_unknown };
		}
		const auto clone = without_trailing_slashes(aClone);
		if (!plain_absolute_path(clone)) {
			return std::unexpected{ worktree_refusal::not_a_checkout };
		}
		auto head = remote_naming(aRemotes, aPullRequest.HeadRepository);
		auto base = remote_naming(aRemotes, aPullRequest.Repository);
		if (!head && !base) {
			return std::unexpected{ worktree_refusal::other_repository };
		}
		if (!base) {
			return std::unexpected{ worktree_refusal::base_repository_missing };
		}
		// [[BPR-2510]]. A fork's pull request in a clone with no remote for the
		// fork: its head comes from the base, as `refs/pull/N/head`.
		const auto fromPullRef = !head.has_value();
		if (fromPullRef) {
			head = base;
		}
		const auto parent = without_trailing_slashes(aParent);
		if (parent != "/" && !plain_absolute_path(parent)) {
			return std::unexpected{ worktree_refusal::invalid_destination };
		}
		auto plan = worktree_setup_plan{
			.Clone        = std::string{ clone },
			.Path         = std::string{ parent } + (parent.size() == root_length(parent) ? std::string{ } : std::string(1U, joiner(parent))) + worktree_folder_name(clone, aPullRequest.Number),
			.Branch       = aPullRequest.HeadRef,
			.HeadRemote   = *head,
			.BaseRemote   = *base,
			.HeadTracking = fromPullRef ? pull_request_tracking_ref(*base, aPullRequest.Number) : "refs/remotes/" + *head + "/" + aPullRequest.HeadRef,
			.FromPullRef  = fromPullRef,
			.Fetches      = { },
			.Add          = { },
		};
		auto fetched = fromPullRef ? std::vector<std::string>{ } : std::vector<std::string>{ aPullRequest.HeadRef };
		if (*head == *base && (fromPullRef || aPullRequest.BaseRef != aPullRequest.HeadRef)) {
			fetched.push_back(aPullRequest.BaseRef);
		}
		auto first = make_worktree_fetch_command(plan.Clone, *head, fetched, fromPullRef ? aPullRequest.Number : 0U);
		auto add   = make_worktree_add_command(plan.Clone, plan.Path, plan.Branch, *head, true, fromPullRef ? std::string_view{ plan.HeadTracking } : std::string_view{ });
		if (!first || !add) {
			return std::unexpected{ worktree_refusal::invalid_destination };
		}
		plan.Fetches.push_back(std::move(*first));
		if (*head != *base) {
			const auto bases = std::vector<std::string>{ aPullRequest.BaseRef };
			auto       other = make_worktree_fetch_command(plan.Clone, *base, bases);
			if (!other) {
				return std::unexpected{ worktree_refusal::invalid_destination };
			}
			plan.Fetches.push_back(std::move(*other));
		}
		plan.Add = std::move(*add);
		return plan;
	}

	auto decide_worktree_offer(const worktree_row_facts& aFacts) noexcept -> worktree_offer
	{
		auto offer = worktree_offer{ };
		if (aFacts.Activity != worktree_activity::idle) {
			return offer;
		}
		if (aFacts.Associated) {
			offer.Open = true;
			// [[BPR-2664]]. And brought up to the pull request where it is behind.
			offer.Update = aFacts.PullRequest && aFacts.GitAvailable && aFacts.Behind;
			return offer;
		}
		offer.ChooseExisting = aFacts.PullRequest;
		// [[BPR-2510]]. A worktree already on the pull request is used; a
		// second one is never set up beside it.
		offer.UseFound = aFacts.PullRequest && aFacts.Found;
		// Owner, 2026-12-08. The only one found needs no second press.
		offer.UseFoundAtOnce = offer.UseFound && aFacts.FoundOne;
		offer.SetUp          = aFacts.PullRequest && aFacts.GitAvailable && !aFacts.Found;
		// [[BPR-2633]]. Beside a refusal it can mend, run by the author's Git.
		offer.Update = aFacts.PullRequest && aFacts.GitAvailable && aFacts.Updatable;
		return offer;
	}

	auto worktree_update_mends(const worktree_refusal aRefusal) noexcept -> bool
	{
		switch (aRefusal) {
		case worktree_refusal::head_missing:
		case worktree_refusal::behind:
		// An update that stopped for something the author can put right, or
		// that may pass another time, is offered again.
		case worktree_refusal::fetch_failed:
		case worktree_refusal::uncommitted_changes:
		case worktree_refusal::operation_in_progress:
		case worktree_refusal::update_failed:
		case worktree_refusal::cancelled:             return true;
		default:                                      return false;
		}
	}

	auto make_worktree_fast_forward_command(const std::string_view aDirectory, const git_commit_oid& aTarget) -> std::optional<worktree_fast_forward_command>
	{
		if (!plain_absolute_path(aDirectory)) {
			return std::nullopt;
		}
		// No hook runs, no autostash takes the author's changes aside, and
		// `--ff-only` refuses whatever is not a fast-forward: no merge commit.
		auto command = worktree_fast_forward_command{
			.Directory = std::string{ aDirectory },
			.Target    = aTarget,
			.Arguments = { "-c", std::string{ no_hooks }, "-c", "merge.autoStash=false", "merge", "--ff-only", "--no-stat", std::string{ canonical_hex(aTarget).view() } },
			.Text      = { },
		};
		command.Text = command_text(command.Arguments);
		return command;
	}

	auto plan_worktree_update(const pull_request_checkout& aPullRequest, const std::string_view aWorktree, const std::string_view aBranch, const worktree_verdict& aVerdict)
		-> std::optional<worktree_update_plan>
	{
		if (!valid(aPullRequest) || !worktree_update_mends(aVerdict.Refusal) || aVerdict.BaseRemote.empty() || !plain_branch(aBranch)) {
			return std::nullopt;
		}
		const auto worktree = without_trailing_slashes(aWorktree);
		// The head branch from the remote that names the head repository;
		// a fork's with no such remote as the base keeps it, `refs/pull/N/head`.
		const auto branches = aVerdict.HeadRemote.empty() ? std::vector<std::string>{ } : std::vector<std::string>{ aPullRequest.HeadRef };
		auto       fetch    = aVerdict.HeadRemote.empty() ? make_worktree_fetch_command(worktree, aVerdict.BaseRemote, branches, aPullRequest.Number)
														  : make_worktree_fetch_command(worktree, aVerdict.HeadRemote, branches);
		auto       forward  = make_worktree_fast_forward_command(worktree, *aPullRequest.Head);
		if (!fetch || !forward) {
			return std::nullopt;
		}
		return worktree_update_plan{
			.Worktree    = std::string{ worktree },
			.Branch      = std::string{ aBranch },
			.Head        = *aPullRequest.Head,
			.Fetch       = std::move(*fetch),
			.FastForward = std::move(*forward),
		};
	}

	auto blocks_fast_forward(const local_worktree_status& aStatus) noexcept -> bool
	{
		const auto tracked = [](const local_status_entry& aEntry) { return aEntry.Status != local_file_status::untracked; };
		return std::ranges::any_of(aStatus.Staged, tracked) || std::ranges::any_of(aStatus.Unstaged, tracked);
	}

	auto stable_name(const worktree_update_step aStep) noexcept -> std::string_view
	{
		switch (aStep) {
		case worktree_update_step::judge:        return "judge";
		case worktree_update_step::fast_forward: return "fast_forward";
		case worktree_update_step::refuse:       return "refuse";
		}
		return "refuse";
	}

	auto decide_worktree_update(const worktree_update_plan& aPlan, const worktree_update_facts& aFacts) -> worktree_update_decision
	{
		const auto refuse = [](const worktree_refusal aRefusal) { return worktree_update_decision{ .Step = worktree_update_step::refuse, .Refusal = aRefusal }; };
		if (!aFacts.HeadPresent) {
			return refuse(worktree_refusal::head_not_fetched);
		}
		// The checkout changed under the press: what was planned is not it.
		if (aFacts.Branch.empty() || !aFacts.Local) {
			return refuse(worktree_refusal::no_branch);
		}
		if (aFacts.Branch != aPlan.Branch) {
			return refuse(worktree_refusal::other_branch);
		}
		switch (aFacts.Relation) {
		case head_relation::same:
		case head_relation::ahead:    return { .Step = worktree_update_step::judge, .Refusal = worktree_refusal::none };
		case head_relation::diverged: return refuse(worktree_refusal::diverged);
		case head_relation::unknown:  return refuse(worktree_refusal::head_not_fetched);
		case head_relation::behind:   break;
		}
		if (aFacts.InProgress) {
			return refuse(worktree_refusal::operation_in_progress);
		}
		if (aFacts.Uncommitted) {
			return refuse(worktree_refusal::uncommitted_changes);
		}
		return { .Step = worktree_update_step::fast_forward, .Refusal = worktree_refusal::none };
	}

	namespace {
		[[nodiscard]] auto lines_of(std::string_view aText) -> std::vector<std::string_view>
		{
			auto lines = std::vector<std::string_view>{ };
			while (!aText.empty()) {
				const auto end = aText.find('\n');
				lines.push_back(aText.substr(0U, end));
				if (end == std::string_view::npos) {
					break;
				}
				aText.remove_prefix(end + 1U);
			}
			return lines;
		}

		/// One attribute line of a `worktree` record, into the record.
		[[nodiscard]] auto read_worktree_attribute(const std::string_view aLine, listed_worktree& aWorktree) -> bool
		{
			if (aLine.starts_with("HEAD ")) {
				aWorktree.Head = parse_git_commit_oid(aLine.substr(5U));
				return aWorktree.Head.has_value();
			}
			if (aLine.starts_with("branch ")) {
				const auto ref = aLine.substr(7U);
				if (!ref.starts_with("refs/heads/") || ref.size() == 11U) {
					return false;
				}
				aWorktree.Branch = std::string{ ref.substr(11U) };
				return true;
			}
			if (aLine == "bare") {
				aWorktree.Bare = true;
			} else if (aLine == "detached") {
				aWorktree.Detached = true;
			} else if (aLine == "prunable" || aLine.starts_with("prunable ")) {
				aWorktree.Prunable = true;
			}
			// `locked` and any attribute a later Git adds are read past.
			return true;
		}

		[[nodiscard]] auto remote_location_of(const std::span<const hosted_destination> aRemotes, const std::string_view aRemote) -> std::optional<remote_location>
		{
			const auto named = std::ranges::find(aRemotes, aRemote, &hosted_destination::Remote);
			if (named != aRemotes.end()) {
				return named->Repository;
			}
			return normalize_remote_url(aRemote);
		}

		/// Why a worktree is the pull request's, or none: its branch by name
		/// or by upstream first, its head commit only for a branch that
		/// tracks nothing.
		[[nodiscard]] auto basis_of(const pull_request_checkout& aPullRequest, const std::span<const hosted_destination> aRemotes, const std::span<const local_branch_upstream> aBranches,
									const listed_worktree& aWorktree) -> std::optional<worktree_match_basis>
		{
			const auto branch   = std::ranges::find(aBranches, aWorktree.Branch, &local_branch_upstream::Name);
			const auto tracking = branch == aBranches.end() ? branch_tracking::none : branch_tracking_of(aPullRequest, aRemotes, *branch);
			if (pull_request_branch(aPullRequest, aWorktree.Branch, tracking, false)) {
				return aWorktree.Branch == aPullRequest.HeadRef ? worktree_match_basis::head_branch : worktree_match_basis::tracking_branch;
			}
			if (pull_request_branch(aPullRequest, aWorktree.Branch, tracking, aWorktree.Head == aPullRequest.Head)) {
				return worktree_match_basis::head_commit;
			}
			return std::nullopt;
		}

		[[nodiscard]] auto usable(const listed_worktree& aWorktree) noexcept -> bool
		{
			return !aWorktree.Bare && !aWorktree.Detached && !aWorktree.Prunable && !aWorktree.Branch.empty() && aWorktree.Head.has_value();
		}

		[[nodiscard]] auto settle(std::vector<worktree_candidate> aCandidates) -> worktree_selection
		{
			auto selection       = worktree_selection{ };
			selection.State      = aCandidates.size() == 1U ? worktree_selection_state::found : worktree_selection_state::ambiguous;
			selection.Candidates = std::move(aCandidates);
			return selection;
		}
	} // namespace

	auto worktree_list_arguments() -> std::vector<std::string> { return { "worktree", "list", "--porcelain" }; }

	auto parse_worktree_list(const std::string_view aOutput) -> std::optional<std::vector<listed_worktree>>
	{
		auto worktrees = std::vector<listed_worktree>{ };
		auto open      = false;
		for (const auto line : lines_of(aOutput)) {
			if (line.empty()) {
				open = false;
				continue;
			}
			if (line.starts_with("worktree ")) {
				if (worktrees.size() >= maximum_listed_worktrees || line.size() == 9U || (line[9] != '/' && !windows_drive_path(line.substr(9U))) || !utf8::valid(line)) {
					return std::nullopt;
				}
				worktrees.push_back({ .Path = std::string{ line.substr(9U) } });
				open = true;
				continue;
			}
			if (!open || !read_worktree_attribute(line, worktrees.back())) {
				return std::nullopt;
			}
		}
		return worktrees;
	}

	auto parse_branch_upstreams(const std::string_view aOutput) -> std::optional<std::vector<local_branch_upstream>>
	{
		auto branches = std::vector<local_branch_upstream>{ };
		for (const auto line : lines_of(aOutput)) {
			if (line.empty()) {
				continue;
			}
			auto fields = std::vector<std::string_view>{ };
			for (const auto field : std::views::split(line, '\0')) {
				fields.emplace_back(field.begin(), field.end());
			}
			if (fields.size() != 4U || !fields[0].starts_with("refs/heads/") || fields[0].size() == 11U || branches.size() >= maximum_listed_branches || !utf8::valid(line)) {
				return std::nullopt;
			}
			branches.push_back({ .Name = std::string{ fields[0].substr(11U) }, .Tip = parse_git_commit_oid(fields[1]), .Remote = std::string{ fields[2] }, .Merge = std::string{ fields[3] } });
		}
		return branches;
	}

	auto hosted_remotes(const std::span<const git_remote> aRemotes) -> std::vector<hosted_destination>
	{
		auto hosted = std::vector<hosted_destination>{ };
		for (const auto& remote : aRemotes) {
			if (auto location = normalize_remote_url(remote.Url)) {
				hosted.push_back({ .Remote = remote.Name, .Repository = std::move(*location) });
			}
		}
		return hosted;
	}

	auto branch_tracking_of(const pull_request_checkout& aPullRequest, const std::span<const hosted_destination> aRemotes, const local_branch_upstream& aBranch) -> branch_tracking
	{
		if (aBranch.Remote.empty() || aBranch.Merge.empty()) {
			return branch_tracking::none;
		}
		const auto repository = remote_location_of(aRemotes, aBranch.Remote);
		if (!repository) {
			return branch_tracking::other;
		}
		if (same_hosted_repository(*repository, aPullRequest.HeadRepository) && aBranch.Merge == "refs/heads/" + aPullRequest.HeadRef) {
			return branch_tracking::pull_request;
		}
		const auto pullRef = aPullRequest.Number != 0U && same_hosted_repository(*repository, aPullRequest.Repository) && aBranch.Merge == "refs/pull/" + std::to_string(aPullRequest.Number) + "/head";
		return pullRef ? branch_tracking::pull_request : branch_tracking::other;
	}

	auto stable_name(const worktree_match_basis aBasis) noexcept -> std::string_view
	{
		switch (aBasis) {
		case worktree_match_basis::head_branch:     return "head_branch";
		case worktree_match_basis::tracking_branch: return "tracking_branch";
		case worktree_match_basis::head_commit:     return "head_commit";
		}
		return "head_branch";
	}

	auto stable_name(const worktree_selection_state aState) noexcept -> std::string_view
	{
		switch (aState) {
		case worktree_selection_state::none:      return "none";
		case worktree_selection_state::found:     return "found";
		case worktree_selection_state::ambiguous: return "ambiguous";
		}
		return "none";
	}

	auto select_pull_request_worktree(const pull_request_checkout& aPullRequest, const std::span<const clone_worktree_facts> aClones) -> worktree_selection
	{
		if (!valid(aPullRequest)) {
			return { };
		}
		auto onBranch = std::vector<worktree_candidate>{ };
		auto atHead   = std::vector<worktree_candidate>{ };
		auto seen     = std::vector<std::string>{ };
		for (const auto& clone : aClones) {
			const auto remotes = hosted_remotes(clone.Remotes);
			for (const auto& worktree : clone.Worktrees) {
				if (!usable(worktree) || std::ranges::contains(seen, worktree.Path)) {
					continue;
				}
				seen.push_back(worktree.Path);
				const auto basis = basis_of(aPullRequest, remotes, clone.Branches, worktree);
				if (!basis) {
					continue;
				}
				auto candidate = worktree_candidate{ .Path = worktree.Path, .Clone = clone.Clone, .Branch = worktree.Branch, .Head = worktree.Head, .Basis = *basis };
				(*basis == worktree_match_basis::head_commit ? atHead : onBranch).push_back(std::move(candidate));
			}
		}
		if (!onBranch.empty()) {
			return settle(std::move(onBranch));
		}
		if (!atHead.empty()) {
			return settle(std::move(atHead));
		}
		return { };
	}
} // namespace bpr::core
