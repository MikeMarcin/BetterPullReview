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
		auto request                = core::pull_request_checkout{ };
		request.Repository.Host     = std::string{ ghes };
		request.Repository.Owner    = "acme";
		request.Repository.Name     = "engine";
		request.HeadRepository      = request.Repository;
		request.Number              = 128U;
		request.HeadRef             = "agent/search-ranking";
		request.BaseRef             = "main";
		request.Head                = commit('a');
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
	test_the_offer();
	std::cout << "author-worktree-tests:pass\n";
	return EXIT_SUCCESS;
}
