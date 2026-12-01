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

		/// An absolute POSIX path with no `.` or `..` component and no control byte.
		[[nodiscard]] auto plain_absolute_path(const std::string_view aPath) -> bool
		{
			if (aPath.size() < 2U || aPath.size() > 4096U || aPath.front() != '/' || !utf8::valid(aPath)
				|| std::ranges::any_of(aPath, [](const char aByte) { return static_cast<unsigned char>(aByte) < 0x20U || aByte == 0x7F; })) {
				return false;
			}
			for (const auto part : std::views::split(aPath.substr(1U), '/')) {
				const auto segment = std::string_view{ part.begin(), part.end() };
				if (segment == "." || segment == "..") {
					return false;
				}
			}
			return true;
		}

		[[nodiscard]] auto without_trailing_slashes(std::string_view aPath) -> std::string_view
		{
			while (aPath.size() > 1U && aPath.back() == '/') {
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
		if (!head) {
			return refuse(worktree_refusal::other_repository);
		}
		verdict.HeadRemote = std::move(*head);
		auto base          = destination_naming(aFacts.Remotes, aPullRequest.Repository);
		if (!base) {
			return refuse(worktree_refusal::base_repository_missing);
		}
		verdict.BaseRemote = std::move(*base);
		if (aFacts.Source != source_state::branch || !aFacts.Head) {
			return refuse(worktree_refusal::no_branch);
		}
		if (aFacts.Branch != aPullRequest.HeadRef) {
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

	auto make_worktree_fetch_command(const std::string_view aDirectory, const std::string_view aRemote, const std::span<const std::string> aBranches) -> std::optional<worktree_fetch_command>
	{
		if (!plain_absolute_path(aDirectory) || !plain_remote(aRemote) || aBranches.empty() || aBranches.size() > 2U || !std::ranges::all_of(aBranches, plain_branch)) {
			return std::nullopt;
		}
		auto command = worktree_fetch_command{
			.Directory = std::string{ aDirectory },
			.Remote    = std::string{ aRemote },
			.Branches  = { aBranches.begin(), aBranches.end() },
			.Arguments = { "-c", std::string{ no_hooks }, "fetch", "--no-tags", "--no-recurse-submodules", std::string{ aRemote } },
			.Text      = { },
		};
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

	auto make_worktree_add_command(const std::string_view aDirectory, const std::string_view aPath, const std::string_view aBranch, const std::string_view aRemote, const bool aCreate)
		-> std::optional<worktree_add_command>
	{
		if (!plain_absolute_path(aDirectory) || !plain_absolute_path(aPath) || aPath.back() == '/' || !plain_branch(aBranch) || !plain_remote(aRemote)) {
			return std::nullopt;
		}
		auto command = worktree_add_command{
			.Directory = std::string{ aDirectory },
			.Path      = std::string{ aPath },
			.Branch    = std::string{ aBranch },
			.Remote    = std::string{ aRemote },
			.Create    = aCreate,
			.Arguments = { "-c", std::string{ no_hooks }, "worktree", "add" },
			.Text      = { },
		};
		if (aCreate) {
			command.Arguments.insert(command.Arguments.end(), { "-b", std::string{ aBranch }, std::string{ aPath }, "refs/remotes/" + std::string{ aRemote } + "/" + std::string{ aBranch } });
		} else {
			command.Arguments.insert(command.Arguments.end(), { std::string{ aPath }, std::string{ aBranch } });
		}
		command.Text = command_text(command.Arguments);
		return command;
	}

	auto worktree_folder_name(const std::string_view aClone, const std::uint64_t aNumber) -> std::string
	{
		const auto clone = without_trailing_slashes(aClone);
		const auto slash = clone.find_last_of('/');
		auto       name  = std::string{ slash == std::string_view::npos ? clone : clone.substr(slash + 1U) };
		if (name.empty() || name == "." || name == "..") {
			name = "worktree";
		}
		return name + "-pr-" + std::to_string(aNumber);
	}

	auto default_worktree_parent(const std::string_view aClone) -> std::string
	{
		const auto clone = without_trailing_slashes(aClone);
		const auto slash = clone.find_last_of('/');
		if (slash == std::string_view::npos || clone.size() < 2U) {
			return { };
		}
		return slash == 0U ? std::string{ "/" } : std::string{ clone.substr(0U, slash) };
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
		if (!head) {
			return std::unexpected{ worktree_refusal::other_repository };
		}
		auto base = remote_naming(aRemotes, aPullRequest.Repository);
		if (!base) {
			return std::unexpected{ worktree_refusal::base_repository_missing };
		}
		const auto parent = without_trailing_slashes(aParent);
		if (parent != "/" && !plain_absolute_path(parent)) {
			return std::unexpected{ worktree_refusal::invalid_destination };
		}
		auto plan = worktree_setup_plan{
			.Clone      = std::string{ clone },
			.Path       = (parent == "/" ? std::string{ } : std::string{ parent }) + "/" + worktree_folder_name(clone, aPullRequest.Number),
			.Branch     = aPullRequest.HeadRef,
			.HeadRemote = *head,
			.BaseRemote = *base,
			.Fetches    = { },
			.Add        = { },
		};
		auto fetched = std::vector<std::string>{ aPullRequest.HeadRef };
		if (*head == *base && aPullRequest.BaseRef != aPullRequest.HeadRef) {
			fetched.push_back(aPullRequest.BaseRef);
		}
		auto first = make_worktree_fetch_command(plan.Clone, *head, fetched);
		auto add   = make_worktree_add_command(plan.Clone, plan.Path, plan.Branch, *head, true);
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
			return offer;
		}
		offer.ChooseExisting = aFacts.PullRequest;
		offer.SetUp          = aFacts.PullRequest && aFacts.GitAvailable;
		return offer;
	}
} // namespace bpr::core
