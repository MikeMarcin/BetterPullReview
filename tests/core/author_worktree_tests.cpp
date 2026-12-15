/// \file
/// \brief [[BPR-2460]]. Author's worktree for a pull request read from
/// GitHub, without Qt, Git or a provider: what the row offers, the verdict on
/// a chosen checkout (repository, branch, head), the folder a new worktree is
/// named, and exactly what its fetch and `worktree add` run. The pull
/// request is on a GHES host throughout: nothing here assumes github.com.

#include "bpr/core/author_worktree.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using core::head_relation;
	using core::worktree_refusal;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	auto commit(const char aDigit) -> core::git_commit_oid { return *core::parse_git_commit_oid(std::string(40U, aDigit)); }

	constexpr auto ghes = std::string_view{ "ghe.example.test" };

	auto pull_request() -> core::pull_request_checkout
	{
		auto request             = core::pull_request_checkout{ };
		request.Repository.Host  = std::string{ ghes };
		request.Repository.Owner = "acme";
		request.Repository.Name  = "engine";
		request.HeadRepository   = request.Repository;
		request.Number           = 128U;
		request.HeadRef          = "agent/search-ranking";
		request.BaseRef          = "main";
		request.Head             = commit('a');
		return request;
	}

	auto hosted(std::string aRemote, std::string aHost, std::string aOwner, std::string aName) -> core::hosted_destination
	{
		auto destination             = core::hosted_destination{ };
		destination.Remote           = std::move(aRemote);
		destination.Repository.Host  = std::move(aHost);
		destination.Repository.Owner = std::move(aOwner);
		destination.Repository.Name  = std::move(aName);
		return destination;
	}

	auto checkout(const head_relation aRelation = head_relation::same) -> core::checkout_facts
	{
		auto facts     = core::checkout_facts{ };
		facts.Source   = core::source_state::branch;
		facts.Branch   = "agent/search-ranking";
		facts.Head     = commit('a');
		facts.Remotes  = { hosted("origin", std::string{ ghes }, "acme", "engine") };
		facts.Relation = aRelation;
		return facts;
	}

	void test_the_pull_request_must_be_read()
	{
		expect(core::valid(pull_request()), "a read pull request is valid");
		auto unread = pull_request();
		unread.Head.reset();
		expect(!core::valid(unread), "without its head it is not");
		auto option    = pull_request();
		option.HeadRef = "--upload-pack=x";
		expect(!core::valid(option), "a head branch that reads as an option is refused");
		expect(core::decide_worktree_choice(unread, checkout()).Refusal == worktree_refusal::pull_request_unknown, "nothing is judged against an unread pull request");
	}

	void test_the_same_repository_on_any_host()
	{
		const auto request = pull_request();
		auto       upper   = request.Repository;
		upper.Host         = "GHE.Example.Test";
		upper.Owner        = "Acme";
		expect(core::same_hosted_repository(request.Repository, upper), "host, owner and name compare without regard to case");
		auto dotcom = request.Repository;
		dotcom.Host = "github.com";
		expect(!core::same_hosted_repository(request.Repository, dotcom), "the same owner and name on github.com is another repository");
	}

	void test_head_relations()
	{
		const auto local = commit('1');
		const auto pull  = commit('2');
		expect(core::relate_heads(local, local, std::nullopt) == head_relation::same, "the same commit");
		expect(core::relate_heads(local, pull, std::nullopt) == head_relation::unknown, "the pull request's head is not among the objects");
		expect(core::relate_heads(local, pull, std::vector{ pull }) == head_relation::ahead, "the base is the pull request's head: ahead");
		expect(core::relate_heads(local, pull, std::vector{ local }) == head_relation::behind, "the base is the checkout's head: behind");
		expect(core::relate_heads(local, pull, std::vector{ commit('3') }) == head_relation::diverged, "another base: diverged");
		expect(core::relate_heads(local, pull, std::vector<core::git_commit_oid>{ }) == head_relation::diverged, "no shared history: diverged");
		expect(core::relate_counts(0U, 0U) == head_relation::same && core::relate_counts(2U, 0U) == head_relation::ahead && core::relate_counts(0U, 3U) == head_relation::behind
				   && core::relate_counts(1U, 1U) == head_relation::diverged,
			   "counted commits say the same");
	}

	void test_the_verdict_on_a_chosen_checkout()
	{
		const auto request = pull_request();
		auto       verdict = core::decide_worktree_choice(request, checkout());
		expect(verdict.accepted() && verdict.Relation == head_relation::same && verdict.HeadRemote == "origin" && verdict.BaseRemote == "origin", "the pull request's own checkout is accepted");
		expect(core::decide_worktree_choice(request, checkout(head_relation::ahead)).accepted(), "a checkout ahead of the pull request is accepted");
		expect(core::decide_worktree_choice(request, checkout(head_relation::behind)).Refusal == worktree_refusal::behind, "behind is refused by name");
		expect(core::decide_worktree_choice(request, checkout(head_relation::diverged)).Refusal == worktree_refusal::diverged, "diverged is refused by name");
		expect(core::decide_worktree_choice(request, checkout(head_relation::unknown)).Refusal == worktree_refusal::head_missing, "a checkout without the pull request's commit");

		auto other    = checkout();
		other.Remotes = { hosted("origin", "github.com", "acme", "engine") };
		expect(core::decide_worktree_choice(request, other).Refusal == worktree_refusal::other_repository, "the same name on github.com is not the GHES repository");
		other.Remotes = { hosted("origin", std::string{ ghes }, "acme", "docs") };
		expect(core::decide_worktree_choice(request, other).Refusal == worktree_refusal::other_repository, "another repository is refused");

		auto branch   = checkout();
		branch.Branch = "main";
		expect(core::decide_worktree_choice(request, branch).Refusal == worktree_refusal::other_branch, "another branch is refused");
		auto detached   = checkout();
		detached.Source = core::source_state::detached;
		detached.Branch.clear();
		expect(core::decide_worktree_choice(request, detached).Refusal == worktree_refusal::no_branch, "a detached head is on no branch");
		auto unreadable   = checkout();
		unreadable.Source = core::source_state::unreadable;
		expect(core::decide_worktree_choice(request, unreadable).Refusal == worktree_refusal::unreadable, "an unreadable head");
		// The repository is named before the branch: a checkout of something
		// else is not told to switch branches.
		auto both    = other;
		both.Branch  = "main";
		both.Remotes = { hosted("origin", std::string{ ghes }, "acme", "docs") };
		expect(core::decide_worktree_choice(request, both).Refusal == worktree_refusal::other_repository, "the repository is judged first");

		// A fork: the head branch is in the author's fork, the base upstream.
		auto fork                 = pull_request();
		fork.HeadRepository.Owner = "octo";
		auto forked               = checkout();
		forked.Remotes            = { hosted("origin", std::string{ ghes }, "octo", "engine") };
		expect(core::decide_worktree_choice(fork, forked).Refusal == worktree_refusal::base_repository_missing, "a fork's checkout with no remote for the base");
		forked.Remotes.push_back(hosted("upstream", std::string{ ghes }, "acme", "engine"));
		verdict = core::decide_worktree_choice(fork, forked);
		expect(verdict.accepted() && verdict.HeadRemote == "origin" && verdict.BaseRemote == "upstream", "with both remotes it is accepted, each named");
	}

	void test_the_commands_exactly()
	{
		const auto branches = std::vector<std::string>{ "agent/search-ranking", "main" };
		const auto fetch    = core::make_worktree_fetch_command("/work/engine", "origin", branches);
		expect(fetch.has_value(), "the fetch is made");
		expect(fetch->Arguments
				   == std::vector<std::string>{ "-c", "core.hooksPath=/dev/null", "fetch", "--no-tags", "--no-recurse-submodules", "origin",
												"+refs/heads/agent/search-ranking:refs/remotes/origin/agent/search-ranking", "+refs/heads/main:refs/remotes/origin/main" },
			   "no hook, no tags, no submodules, and only origin's own tracking refs");
		expect(fetch->Text
				   == "git -c core.hooksPath=/dev/null fetch --no-tags --no-recurse-submodules origin +refs/heads/agent/search-ranking:refs/remotes/origin/agent/search-ranking "
					  "+refs/heads/main:refs/remotes/origin/main",
			   "the fetch reads as it runs");
		expect(!core::make_worktree_fetch_command("/work/engine", "--upload-pack=x", branches), "a remote that reads as an option is refused");
		expect(!core::make_worktree_fetch_command("/work/engine", "origin", std::vector<std::string>{ "-f" }), "a branch that reads as an option is refused");
		expect(!core::make_worktree_fetch_command("engine", "origin", branches), "a relative clone is refused");
		expect(!core::make_worktree_fetch_command("/work/engine", "origin", std::vector<std::string>{ }), "a fetch of nothing is refused");
		expect(!core::make_worktree_fetch_command("/work/engine", "ori gin", branches), "a remote with a space is refused");

		const auto created = core::make_worktree_add_command("/work/engine", "/work/engine-pr-128", "agent/search-ranking", "origin", true);
		expect(created.has_value(), "the add is made");
		expect(created->Arguments
				   == std::vector<std::string>{ "-c", "core.hooksPath=/dev/null", "worktree", "add", "-b", "agent/search-ranking", "/work/engine-pr-128",
												"refs/remotes/origin/agent/search-ranking" },
			   "a new branch from the remote's, in the new folder, with no hook");
		const auto existing = core::make_worktree_add_command("/work/engine", "/work/engine-pr-128", "agent/search-ranking", "origin", false);
		expect(existing.has_value()
				   && existing->Arguments == std::vector<std::string>{ "-c", "core.hooksPath=/dev/null", "worktree", "add", "/work/engine-pr-128", "agent/search-ranking" },
			   "the clone's own branch when it has one");
		expect(std::ranges::none_of(created->Arguments, [](const std::string& aArgument) { return aArgument == "--force" || aArgument == "-f" || aArgument == "-B"; })
				   && std::ranges::none_of(existing->Arguments, [](const std::string& aArgument) { return aArgument == "--force" || aArgument == "-f" || aArgument == "-B"; }),
			   "nothing is forced and no branch is reset");
		expect(!core::make_worktree_add_command("/work/engine", "engine-pr-128", "agent/search-ranking", "origin", true), "a relative destination is refused");
		expect(!core::make_worktree_add_command("/work/engine", "/work/../etc/x", "agent/search-ranking", "origin", true), "a destination with .. is refused");
		expect(!core::make_worktree_add_command("/work/engine", "/work/engine-pr-128", "-b", "origin", true), "a branch that reads as an option is refused");
		const auto spaced = core::make_worktree_add_command("/work/my engine", "/work/my engine-pr-128", "agent/search-ranking", "origin", true);
		expect(spaced.has_value() && spaced->Text.find("'/work/my engine-pr-128'") != std::string::npos, "a folder with a space is one quoted word in the text and one argument");
	}

	void test_the_plan()
	{
		const auto request = pull_request();
		const auto remotes = std::vector<core::git_remote>{ { .Name = "origin", .Url = "git@ghe.example.test:acme/engine.git" } };
		expect(core::worktree_folder_name("/work/engine", 128U) == "engine-pr-128" && core::worktree_folder_name("/work/engine/", 128U) == "engine-pr-128", "named for the clone and the number");
		expect(core::default_worktree_parent("/work/engine") == "/work" && core::default_worktree_parent("/engine") == "/" && core::default_worktree_parent("engine").empty(),
			   "beside the clone by default");

		const auto plan = core::plan_worktree_setup(request, "/work/engine", remotes, "/work");
		expect(plan.has_value(), "a clone of the repository can be planned from");
		expect(plan->Clone == "/work/engine" && plan->Path == "/work/engine-pr-128" && plan->Branch == "agent/search-ranking" && plan->HeadRemote == "origin" && plan->BaseRemote == "origin",
			   "where, on which branch, from which remote");
		expect(plan->Fetches.size() == 1U && plan->Fetches.front().Branches == std::vector<std::string>{ "agent/search-ranking", "main" }, "one fetch: the head branch and the base");
		expect(plan->Fetches.front() == *core::make_worktree_fetch_command("/work/engine", "origin", plan->Fetches.front().Branches)
				   && plan->Add == *core::make_worktree_add_command("/work/engine", "/work/engine-pr-128", "agent/search-ranking", "origin", true),
			   "the plan's commands are the ones the core rebuilds");
		expect(core::plan_worktree_setup(request, "/work/engine", remotes, "/")->Path == "/engine-pr-128", "the root as a parent joins once");

		const auto dotcom = std::vector<core::git_remote>{ { .Name = "origin", .Url = "https://github.com/acme/engine.git" } };
		expect(core::plan_worktree_setup(request, "/work/engine", dotcom, "/work").error() == worktree_refusal::other_repository, "a github.com clone is not the GHES repository's");
		expect(core::plan_worktree_setup(request, "/work/engine", std::vector<core::git_remote>{ }, "/work").error() == worktree_refusal::other_repository, "a clone with no remote");
		expect(core::plan_worktree_setup(request, "/work/engine", remotes, "work").error() == worktree_refusal::invalid_destination, "a relative parent is refused");
		expect(core::plan_worktree_setup(request, "engine", remotes, "/work").error() == worktree_refusal::not_a_checkout, "a relative clone is refused");
		const auto hostile = std::vector<core::git_remote>{ { .Name = "--upload-pack=x", .Url = "git@ghe.example.test:acme/engine.git" } };
		expect(core::plan_worktree_setup(request, "/work/engine", hostile, "/work").error() == worktree_refusal::other_repository, "a remote named like an option names nothing");

		auto fork                 = pull_request();
		fork.HeadRepository.Owner = "octo";
		const auto both           = std::vector<core::git_remote>{ { .Name = "origin", .Url = "https://ghe.example.test/octo/engine" },
																   { .Name = "upstream", .Url = "https://ghe.example.test/acme/engine.git" } };
		const auto forked         = core::plan_worktree_setup(fork, "/work/engine", both, "/work");
		expect(forked.has_value() && forked->Fetches.size() == 2U && forked->Fetches[0].Remote == "origin" && forked->Fetches[0].Branches == std::vector<std::string>{ "agent/search-ranking" }
				   && forked->Fetches[1].Remote == "upstream" && forked->Fetches[1].Branches == std::vector<std::string>{ "main" },
			   "a fork fetches its head from the fork and its base from upstream");
		expect(core::plan_worktree_setup(fork, "/work/engine", std::vector{ both.front() }, "/work").error() == worktree_refusal::base_repository_missing, "a fork's clone with no upstream");
	}

	/// [[BPR-2603]]. A clone on a Windows drive: Git for Windows lists it as
	/// `C:/…`, a folder chooser may name it `C:\…`, and both plan, build and
	/// read the same way a POSIX path does.
	void test_windows_drive_paths()
	{
		const auto request = pull_request();
		const auto remotes = std::vector<core::git_remote>{ { .Name = "origin", .Url = "git@ghe.example.test:acme/engine.git" } };
		expect(core::default_worktree_parent("C:/work/engine") == "C:/work" && core::default_worktree_parent("C:\\work\\engine\\") == "C:\\work"
				   && core::default_worktree_parent("D:/engine") == "D:/" && core::worktree_folder_name("C:\\work\\engine", 128U) == "engine-pr-128",
			   "beside the clone, named for it, on a drive");
		const auto plan = core::plan_worktree_setup(request, "C:/work/engine", remotes, "C:/work");
		expect(plan.has_value() && plan->Path == "C:/work/engine-pr-128" && plan->Add.Arguments.back() == "refs/remotes/origin/agent/search-ranking"
				   && plan->Add == *core::make_worktree_add_command("C:/work/engine", "C:/work/engine-pr-128", "agent/search-ranking", "origin", true),
			   "a drive clone is planned from, and the core rebuilds its commands");
		expect(core::plan_worktree_setup(request, "C:\\work\\engine", remotes, "C:\\work")->Path == "C:\\work\\engine-pr-128", "a backslashed parent joins with a backslash, once");
		expect(core::plan_worktree_setup(request, "D:/engine", remotes, "D:/")->Path == "D:/engine-pr-128", "the drive's root as a parent joins once");
		expect(!core::make_worktree_add_command("C:/work/engine", "C:\\work\\..\\x", "agent/search-ranking", "origin", true), "a backslashed .. is refused");
		expect(!core::make_worktree_add_command("C:/work/engine", "C:/work/x\\", "agent/search-ranking", "origin", true), "a destination ending in a separator is refused");
		expect(!core::make_worktree_add_command("C:/work/engine", "C:work", "agent/search-ranking", "origin", true), "a drive-relative destination is refused");
		expect(!core::make_worktree_add_command("C:/work/engine", "\\\\server\\share\\x", "agent/search-ranking", "origin", true), "a network share is not a drive path");
		const auto listed = core::parse_worktree_list("worktree C:/work/engine\nHEAD " + std::string(40U, 'a') + "\nbranch refs/heads/main\n\n");
		expect(listed.has_value() && listed->size() == 1U && listed->front().Path == "C:/work/engine", "Git for Windows' listing is read");
		expect(!core::parse_worktree_list("worktree C:relative\n"), "a drive-relative listing is malformed");
	}

	/// [[BPR-2510]]. What `git worktree list --porcelain` and the branch
	/// listing say, read as data.
	void test_the_listings_are_read()
	{
		const auto head   = std::string(40U, 'a');
		const auto other  = std::string(40U, 'b');
		const auto listed = core::parse_worktree_list("worktree /work/engine\nHEAD " + other + "\nbranch refs/heads/main\n\nworktree /work/engine-pr-128\nHEAD " + head
													  + "\nbranch refs/heads/agent/search-ranking\nlocked\n\nworktree /work/loose\nHEAD " + head + "\ndetached\n\nworktree /gone\nHEAD " + head
													  + "\nbranch refs/heads/old\nprunable gitdir file points to non-existent location\n\n");
		expect(listed.has_value() && listed->size() == 4U, "four worktrees are listed");
		expect((*listed)[0].Path == "/work/engine" && (*listed)[0].Branch == "main" && (*listed)[0].Head == commit('b'), "the clone's own, on main");
		expect((*listed)[1].Branch == "agent/search-ranking" && !(*listed)[1].Prunable, "a locked one is read past its lock");
		expect((*listed)[2].Detached && (*listed)[2].Branch.empty(), "a detached one");
		expect((*listed)[3].Prunable, "one whose folder is gone");
		expect(core::parse_worktree_list("worktree /bare.git\nbare\n")->front().Bare, "a bare repository's entry");
		expect(!core::parse_worktree_list("HEAD " + head + "\n"), "an attribute outside a record is malformed");
		expect(!core::parse_worktree_list("worktree relative\n"), "a relative path is malformed");
		expect(!core::parse_worktree_list("worktree /a\nHEAD nothex\n"), "a head that is no commit is malformed");
		expect(core::parse_worktree_list("")->empty(), "nothing listed is nothing");

		const auto line = [](const std::string& aRef, const std::string& aOid, const std::string& aRemote, const std::string& aMerge) {
			return aRef + std::string(1U, '\0') + aOid + std::string(1U, '\0') + aRemote + std::string(1U, '\0') + aMerge + "\n";
		};
		const auto branches = core::parse_branch_upstreams(line("refs/heads/main", other, "origin", "refs/heads/main") + line("refs/heads/mine", head, "", ""));
		expect(branches.has_value() && branches->size() == 2U && (*branches)[0].Name == "main" && (*branches)[0].Remote == "origin" && (*branches)[0].Merge == "refs/heads/main"
				   && (*branches)[1].Name == "mine" && (*branches)[1].Remote.empty() && (*branches)[1].Tip == commit('a'),
			   "each branch, its tip and its upstream");
		expect(!core::parse_branch_upstreams("refs/heads/x\n"), "a line without its fields is malformed");
		expect(!core::parse_branch_upstreams(line("refs/tags/v1", head, "", "")), "only branches are read");
	}

	/// [[BPR-2510]]. The worktree a clone already has for the pull request.
	void test_the_worktree_is_selected()
	{
		const auto request = pull_request();
		const auto remotes = std::vector<core::git_remote>{ { .Name = "origin", .Url = "git@ghe.example.test:acme/engine.git" } };
		const auto tree    = [](std::string aPath, std::string aBranch, const char aHead) {
			return core::listed_worktree{ .Path = std::move(aPath), .Head = commit(aHead), .Branch = std::move(aBranch) };
		};
		const auto tracks = [](std::string aName, std::string aRemote, std::string aMerge) {
			return core::local_branch_upstream{ .Name = std::move(aName), .Tip = std::nullopt, .Remote = std::move(aRemote), .Merge = std::move(aMerge) };
		};
		auto clone      = core::clone_worktree_facts{ };
		clone.Clone     = "/work/engine";
		clone.Remotes   = remotes;
		clone.Worktrees = { tree("/work/engine", "main", 'b'), tree("/work/engine-pr-128", "agent/search-ranking", 'c') };
		clone.Branches  = { tracks("main", "origin", "refs/heads/main"), tracks("agent/search-ranking", "origin", "refs/heads/agent/search-ranking") };

		// On the head branch by name, even behind GitHub's head.
		auto selection = core::select_pull_request_worktree(request, std::vector{ clone });
		expect(selection.State == core::worktree_selection_state::found && selection.Candidates.size() == 1U && selection.Candidates.front().Path == "/work/engine-pr-128"
				   && selection.Candidates.front().Basis == core::worktree_match_basis::head_branch && selection.Candidates.front().Clone == "/work/engine",
			   "the worktree on the pull request's branch is found");

		// A renamed local branch that tracks the head.
		auto renamed      = clone;
		renamed.Worktrees = { tree("/work/engine", "main", 'b'), tree("/work/ranking", "ranking-local", 'c') };
		renamed.Branches  = { tracks("main", "origin", "refs/heads/main"), tracks("ranking-local", "origin", "refs/heads/agent/search-ranking") };
		selection         = core::select_pull_request_worktree(request, std::vector{ renamed });
		expect(selection.State == core::worktree_selection_state::found && selection.Candidates.front().Path == "/work/ranking"
				   && selection.Candidates.front().Basis == core::worktree_match_basis::tracking_branch,
			   "a branch tracking the head under another name is found");
		// The same tracking written as the remote's URL.
		renamed.Branches.back().Remote = "https://ghe.example.test/acme/engine.git";
		expect(core::select_pull_request_worktree(request, std::vector{ renamed }).State == core::worktree_selection_state::found, "an upstream named by URL tracks the same");

		// The head branch's name tracking something else is not it.
		auto impostor     = clone;
		impostor.Branches = { tracks("agent/search-ranking", "origin", "refs/heads/elsewhere") };
		expect(core::select_pull_request_worktree(request, std::vector{ impostor }).State == core::worktree_selection_state::none, "a branch of that name tracking another branch is not found");

		// Exactly at the head, on an untracked branch of another name.
		auto atHead      = clone;
		atHead.Worktrees = { tree("/work/engine", "main", 'b'), tree("/work/try", "try-it", 'a') };
		atHead.Branches  = { tracks("main", "origin", "refs/heads/main") };
		selection        = core::select_pull_request_worktree(request, std::vector{ atHead });
		expect(selection.State == core::worktree_selection_state::found && selection.Candidates.front().Path == "/work/try"
				   && selection.Candidates.front().Basis == core::worktree_match_basis::head_commit,
			   "a branch exactly at the pull request's head is found when none is on its branch");
		auto mainAtHead      = clone;
		mainAtHead.Worktrees = { tree("/work/engine", "main", 'a') };
		mainAtHead.Branches  = { };
		expect(core::select_pull_request_worktree(request, std::vector{ mainAtHead }).State == core::worktree_selection_state::none,
			   "the base branch at the head (a pull request with no commits yet) is never its worktree");
		auto both      = atHead;
		both.Worktrees = { tree("/work/try", "try-it", 'a'), tree("/work/engine-pr-128", "agent/search-ranking", 'c') };
		both.Branches  = { };
		selection      = core::select_pull_request_worktree(request, std::vector{ both });
		expect(selection.State == core::worktree_selection_state::found && selection.Candidates.front().Path == "/work/engine-pr-128", "a branch match outranks a commit match");

		// Two equally good: the author chooses.
		auto twice      = clone;
		twice.Worktrees = { tree("/work/a", "agent/search-ranking", 'a'), tree("/work/b", "ranking-local", 'a') };
		twice.Branches  = { tracks("ranking-local", "origin", "refs/heads/agent/search-ranking") };
		selection       = core::select_pull_request_worktree(request, std::vector{ twice });
		expect(selection.State == core::worktree_selection_state::ambiguous && selection.Candidates.size() == 2U && selection.Candidates[0].Path == "/work/a"
				   && selection.Candidates[1].Path == "/work/b",
			   "two worktrees on the pull request's branches are ambiguous, in the listing's order, never guessed between");

		// None usable.
		auto none      = clone;
		none.Worktrees = { tree("/work/engine", "main", 'b'), core::listed_worktree{ .Path = "/work/loose", .Head = commit('a'), .Detached = true },
						   core::listed_worktree{ .Path = "/gone", .Head = commit('a'), .Branch = "agent/search-ranking", .Prunable = true } };
		none.Branches  = { };
		expect(core::select_pull_request_worktree(request, std::vector{ none }).State == core::worktree_selection_state::none,
			   "no worktree on its branch or at its head (detached and gone ones are never used): none");
		expect(core::select_pull_request_worktree(request, std::vector<core::clone_worktree_facts>{ }).State == core::worktree_selection_state::none, "no clone, none");

		// The linked clone first; the same worktree listed by two clones once.
		auto second      = clone;
		second.Clone     = "/work/engine-2";
		second.Worktrees = { tree("/work/engine-pr-128", "agent/search-ranking", 'c'), tree("/work/engine-2-pr", "agent/search-ranking", 'c') };
		selection        = core::select_pull_request_worktree(request, std::vector{ clone, second });
		expect(selection.State == core::worktree_selection_state::ambiguous && selection.Candidates.size() == 2U && selection.Candidates[0].Clone == "/work/engine"
				   && selection.Candidates[1].Path == "/work/engine-2-pr",
			   "clones in the order given, each worktree once");

		// A fork: the clone has only the base remote, and a branch tracking refs/pull/N/head.
		auto fork                 = request;
		fork.HeadRepository.Owner = "octo";
		auto forked               = clone;
		forked.Worktrees          = { tree("/work/engine", "main", 'b'), tree("/work/pr-128", "pr-128", 'c') };
		forked.Branches           = { tracks("pr-128", "origin", "refs/pull/128/head") };
		selection                 = core::select_pull_request_worktree(fork, std::vector{ forked });
		expect(selection.State == core::worktree_selection_state::found && selection.Candidates.front().Path == "/work/pr-128"
				   && selection.Candidates.front().Basis == core::worktree_match_basis::tracking_branch,
			   "a fork's pull request checked out from the base's refs/pull/N/head is found");
		forked.Branches = { tracks("pr-128", "origin", "refs/pull/129/head") };
		expect(core::select_pull_request_worktree(fork, std::vector{ forked }).State == core::worktree_selection_state::none, "another pull request's ref is not it");
	}

	/// [[BPR-2510]]. The verdict follows the same branch rule, and a fork
	/// needs only its base remote.
	void test_the_verdict_on_found_worktrees()
	{
		const auto request = pull_request();
		auto       renamed = checkout(head_relation::behind);
		renamed.Branch     = "ranking-local";
		expect(core::decide_worktree_choice(request, renamed).Refusal == worktree_refusal::other_branch, "a branch of another name that tracks nothing is another branch");
		renamed.Tracking = core::branch_tracking::pull_request;
		expect(core::decide_worktree_choice(request, renamed).Refusal == worktree_refusal::behind, "tracking the head, it is the pull request's, and behind is still refused by name");
		renamed.Relation = head_relation::ahead;
		expect(core::decide_worktree_choice(request, renamed).accepted(), "tracking the head and ahead of it: accepted");
		auto atHead   = checkout(head_relation::same);
		atHead.Branch = "try-it";
		expect(core::decide_worktree_choice(request, atHead).accepted(), "an untracked branch exactly at the head is accepted");
		atHead.Tracking = core::branch_tracking::other;
		expect(core::decide_worktree_choice(request, atHead).Refusal == worktree_refusal::other_branch, "unless it tracks something else");
		auto named     = checkout(head_relation::same);
		named.Tracking = core::branch_tracking::other;
		expect(core::decide_worktree_choice(request, named).Refusal == worktree_refusal::other_branch, "the head branch's name tracking another branch is another branch");

		auto fork                 = request;
		fork.HeadRepository.Owner = "octo";
		auto       onlyBase       = checkout();
		const auto verdict        = core::decide_worktree_choice(fork, onlyBase);
		expect(verdict.accepted() && verdict.HeadRemote.empty() && verdict.BaseRemote == "origin", "a fork's checkout with only the base remote is accepted: the head is fetched from the base");
		auto diverged = checkout(head_relation::diverged);
		expect(core::decide_worktree_choice(fork, diverged).Refusal == worktree_refusal::diverged, "and diverged is still refused by name");

		// The plan for such a clone fetches refs/pull/N/head from the base.
		const auto baseOnly = std::vector<core::git_remote>{ { .Name = "upstream", .Url = "https://ghe.example.test/acme/engine.git" } };
		const auto plan     = core::plan_worktree_setup(fork, "/work/engine", baseOnly, "/work");
		expect(plan.has_value() && plan->FromPullRef && plan->HeadRemote == "upstream" && plan->BaseRemote == "upstream" && plan->HeadTracking == "refs/remotes/upstream/pull/128/head",
			   "a fork's clone with only the base remote fetches the head from the base");
		expect(plan->Fetches.size() == 1U
				   && plan->Fetches.front().Arguments
					   == std::vector<std::string>{ "-c", "core.hooksPath=/dev/null", "fetch", "--no-tags", "--no-recurse-submodules", "upstream",
													"+refs/pull/128/head:refs/remotes/upstream/pull/128/head", "+refs/heads/main:refs/remotes/upstream/main" },
			   "one fetch: the pull request's head ref, then the base branch");
		expect(plan->Add.Arguments
				   == std::vector<std::string>{ "-c", "core.hooksPath=/dev/null", "worktree", "add", "--no-track", "-b", "agent/search-ranking", "/work/engine-pr-128", "refs/remotes/upstream/pull/128/head" },
			   "the worktree starts on the head's branch name from the fetched pull ref, with no guessed upstream: " + plan->Add.Text);
		const auto rebuilt = core::make_worktree_fetch_command("/work/engine", "upstream", plan->Fetches.front().Branches, 128U);
		expect(rebuilt == plan->Fetches.front(), "the runner can rebuild it exactly");
		expect(!core::make_worktree_add_command("/work/engine", "/work/x", "b", "upstream", true, "refs/heads/main"), "a start that is not a remote-tracking ref is refused");
	}

	void test_the_offer()
	{
		auto offer = core::decide_worktree_offer({ .PullRequest = true, .GitAvailable = true });
		expect(offer.SetUp && offer.ChooseExisting && !offer.Open, "not checked out here: set one up, or choose one");
		offer = core::decide_worktree_offer({ .PullRequest = true, .GitAvailable = false });
		expect(!offer.SetUp && offer.ChooseExisting, "where the author's Git cannot run, an existing checkout can still be chosen");
		offer = core::decide_worktree_offer({ .PullRequest = true, .Associated = true, .GitAvailable = true });
		expect(offer.Open && !offer.SetUp && !offer.ChooseExisting, "one already set up is opened, not made again");
		offer = core::decide_worktree_offer({ .PullRequest = true, .GitAvailable = true, .Activity = core::worktree_activity::setting_up });
		expect(offer == core::worktree_offer{ }, "nothing is offered while it is busy");
		offer = core::decide_worktree_offer({ .PullRequest = false, .GitAvailable = true });
		expect(offer == core::worktree_offer{ }, "nothing is offered before the pull request is read");
		// [[BPR-2510]]. A worktree found in a clone is used, never duplicated.
		offer = core::decide_worktree_offer({ .PullRequest = true, .GitAvailable = true, .Found = true });
		expect(offer.UseFound && !offer.UseFoundAtOnce && !offer.SetUp && offer.ChooseExisting && !offer.Open, "found among several: Use Found and Choose Existing, and no Set Up");
		// Owner, 2026-12-08: "it finds my worktree but then it's a bunch of
		// clicks to use it". The only one is used on the one press.
		offer = core::decide_worktree_offer({ .PullRequest = true, .GitAvailable = true, .Found = true, .FoundOne = true });
		expect(offer.UseFound && offer.UseFoundAtOnce && !offer.SetUp && offer.ChooseExisting, "exactly one found: Use Found uses it at once");
		offer = core::decide_worktree_offer({ .PullRequest = true, .GitAvailable = true, .Activity = core::worktree_activity::reading, .Found = true, .FoundOne = true });
		expect(!offer.UseFound && !offer.UseFoundAtOnce, "nothing is offered while one is being chosen");
		offer = core::decide_worktree_offer({ .PullRequest = true, .Associated = true, .GitAvailable = true, .Found = true, .FoundOne = true });
		expect(offer.Open && !offer.UseFoundAtOnce, "one already set up is opened, not used again");
		offer = core::decide_worktree_offer({ .PullRequest = true, .Associated = true, .GitAvailable = true, .Found = true });
		expect(offer.Open && !offer.UseFound, "one already set up is opened");
	}

	/// [[BPR-2633]]. Fetch and Update. Owner, 2026-12-15: a merge made on
	/// GitHub left the checkout without the pull request's head, and nothing
	/// offered to bring it up to it.
	void test_fetch_and_update()
	{
		const auto request = pull_request();
		// Only a missing head or a branch behind the pull request is planned for.
		auto verdict = core::decide_worktree_choice(request, checkout(head_relation::unknown));
		expect(verdict.Refusal == worktree_refusal::head_missing && verdict.HeadRemote == "origin" && verdict.BaseRemote == "origin", "a missing head is refused with its remotes");
		const auto plan = core::plan_worktree_update(request, "/work/engine/", "agent/search-ranking", verdict);
		expect(plan.has_value() && plan->Worktree == "/work/engine" && plan->Branch == "agent/search-ranking" && plan->Head == commit('a'), "the update is planned for that worktree and branch");
		expect(plan->Fetch.Directory == "/work/engine" && plan->Fetch.Remote == "origin" && plan->Fetch.Branches == std::vector<std::string>{ "agent/search-ranking" }
				   && plan->Fetch.PullRequest == 0U
				   && plan->Fetch.Text
					   == "git -c core.hooksPath=/dev/null fetch --no-tags --no-recurse-submodules origin +refs/heads/agent/search-ranking:refs/remotes/origin/agent/search-ranking",
			   "its fetch is the head branch's, from the head remote, hooks off: " + plan->Fetch.Text);
		expect(plan->FastForward.Directory == "/work/engine" && plan->FastForward.Target == commit('a')
				   && plan->FastForward.Text == "git -c core.hooksPath=/dev/null -c merge.autoStash=false merge --ff-only --no-stat " + std::string(40U, 'a'),
			   "its move is a fast-forward only, to the pull request's head: " + plan->FastForward.Text);
		expect(core::make_worktree_fast_forward_command("relative", commit('a')) == std::nullopt, "a relative worktree runs nothing");
		verdict = core::decide_worktree_choice(request, checkout(head_relation::behind));
		expect(verdict.Refusal == worktree_refusal::behind && core::plan_worktree_update(request, "/work/engine", "agent/search-ranking", verdict).has_value(), "behind is planned for");
		for (const auto relation : { head_relation::diverged, head_relation::same, head_relation::ahead }) {
			const auto other = core::decide_worktree_choice(request, checkout(relation));
			expect(!core::plan_worktree_update(request, "/work/engine", "agent/search-ranking", other), "diverged, at and ahead of the head are not");
		}
		auto elsewhere   = checkout(head_relation::unknown);
		elsewhere.Branch = "main";
		expect(!core::plan_worktree_update(request, "/work/engine", "main", core::decide_worktree_choice(request, elsewhere)), "nor is another branch");
		// A fork's pull request with no remote for the fork: its base's refs/pull/N/head.
		auto fork                 = request;
		fork.HeadRepository.Owner = "contributor";
		const auto forked         = core::decide_worktree_choice(fork, checkout(head_relation::unknown));
		const auto fromBase       = core::plan_worktree_update(fork, "/work/engine", "agent/search-ranking", forked);
		expect(fromBase && fromBase->Fetch.Remote == "origin" && fromBase->Fetch.PullRequest == 128U && fromBase->Fetch.Branches.empty(), "a fork's head is fetched from its base");

		// The refusals it mends, and those it offers again after.
		for (const auto refusal : { worktree_refusal::head_missing, worktree_refusal::behind, worktree_refusal::fetch_failed, worktree_refusal::uncommitted_changes,
									worktree_refusal::operation_in_progress, worktree_refusal::update_failed, worktree_refusal::cancelled }) {
			expect(core::worktree_update_mends(refusal), "mended or offered again: " + std::string{ core::stable_name(refusal) });
		}
		for (const auto refusal : { worktree_refusal::diverged, worktree_refusal::head_not_fetched, worktree_refusal::other_branch, worktree_refusal::none }) {
			expect(!core::worktree_update_mends(refusal), "never offered: " + std::string{ core::stable_name(refusal) });
		}

		// The step after the fetch.
		const auto facts = [](const head_relation aRelation) {
			return core::worktree_update_facts{ .HeadPresent = true, .Branch = "agent/search-ranking", .Local = commit('b'), .Relation = aRelation };
		};
		using core::worktree_update_step;
		const auto step = [&plan](const core::worktree_update_facts& aFacts) { return core::decide_worktree_update(*plan, aFacts); };
		expect(step(facts(head_relation::behind)) == core::worktree_update_decision{ .Step = worktree_update_step::fast_forward, .Refusal = worktree_refusal::none },
			   "behind, clean, nothing in progress: fast-forward");
		expect(step(facts(head_relation::same)).Step == worktree_update_step::judge && step(facts(head_relation::ahead)).Step == worktree_update_step::judge,
			   "at or ahead of the head: nothing moves, it is judged again");
		auto dirty        = facts(head_relation::behind);
		dirty.Uncommitted = true;
		expect(step(dirty) == core::worktree_update_decision{ .Step = worktree_update_step::refuse, .Refusal = worktree_refusal::uncommitted_changes }, "a dirty tree is never moved");
		auto busy        = facts(head_relation::behind);
		busy.InProgress  = true;
		busy.Uncommitted = true;
		expect(step(busy).Refusal == worktree_refusal::operation_in_progress, "an unfinished merge or rebase is named first");
		auto apart        = facts(head_relation::diverged);
		apart.Uncommitted = true;
		expect(step(apart).Refusal == worktree_refusal::diverged, "diverged history is never merged or reset");
		auto absent        = facts(head_relation::unknown);
		absent.HeadPresent = false;
		expect(step(absent).Refusal == worktree_refusal::head_not_fetched, "a fetch that did not bring the head says so");
		auto moved   = facts(head_relation::behind);
		moved.Branch = "main";
		expect(step(moved).Refusal == worktree_refusal::other_branch, "another branch checked out since is not moved");
		auto detached   = facts(head_relation::behind);
		detached.Branch = { };
		expect(step(detached).Refusal == worktree_refusal::no_branch, "nor is a detached head");
		expect(core::stable_name(worktree_update_step::fast_forward) == "fast_forward" && core::stable_name(worktree_refusal::uncommitted_changes) == "uncommitted_changes"
				   && core::stable_name(worktree_refusal::head_not_fetched) == "head_not_fetched",
			   "stable names");

		// Untracked files do not stop it (Git refuses to overwrite one); any other change does.
		auto status = core::local_worktree_status{ };
		status.Unstaged.push_back({ .Path = "notes.txt", .Original = { }, .Status = core::local_file_status::untracked });
		expect(!core::blocks_fast_forward(status), "an untracked file alone");
		status.Unstaged.push_back({ .Path = "src/a.cpp", .Original = { }, .Status = core::local_file_status::modified });
		expect(core::blocks_fast_forward(status), "a modified file");
		status.Unstaged.clear();
		status.Staged.push_back({ .Path = "src/b.cpp", .Original = { }, .Status = core::local_file_status::added });
		expect(core::blocks_fast_forward(status), "a staged file");

		// The offer: beside a refusal it mends, where the author's Git runs.
		expect(core::decide_worktree_offer({ .PullRequest = true, .GitAvailable = true, .Updatable = true }).Update, "offered");
		expect(!core::decide_worktree_offer({ .PullRequest = true, .GitAvailable = false, .Updatable = true }).Update, "not without the author's Git");
		expect(!core::decide_worktree_offer({ .PullRequest = true, .GitAvailable = true, .Activity = core::worktree_activity::updating, .Updatable = true }).Update,
			   "not while it runs");
		expect(!core::decide_worktree_offer({ .PullRequest = true, .GitAvailable = true }).Update, "not without a planned update");
	}
} // namespace

auto main() -> int
{
	test_the_pull_request_must_be_read();
	test_the_same_repository_on_any_host();
	test_head_relations();
	test_the_verdict_on_a_chosen_checkout();
	test_the_commands_exactly();
	test_the_plan();
	test_windows_drive_paths();
	test_the_listings_are_read();
	test_the_worktree_is_selected();
	test_the_verdict_on_found_worktrees();
	test_the_offer();
	test_fetch_and_update();
	std::cout << "author-worktree-tests:pass\n";
	return EXIT_SUCCESS;
}
