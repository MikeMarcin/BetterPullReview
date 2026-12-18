#include "../git_contract/windows_system_root.hpp"
#include "../sqlite_contract/scratch_root.hpp"
#include "../support/test_expectation.hpp"
#include "bpr/adapters/git/installed_author_git.hpp"
#include "bpr/adapters/git/installed_git_publication.hpp"
#include "bpr/adapters/sqlite/local_draft_store.hpp"
#include "bpr/adapters/sqlite/storage_root.hpp"
#include "bpr/adapters/workspace/clone_folder_scan.hpp"
#include "bpr/adapters/workspace/local_workspace_source.hpp"
#include "bpr/application/author_worktree.hpp"
#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/core/diff_line_matcher.hpp"
#include "counting_workspace_source.hpp"
#include "workspace_fixture.hpp"

#include <algorithm>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <functional>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-2460]] on real repositories made by the build's Git, in a
/// scratch root: a pull request a remote agent opened on a GHES host, whose
/// branch no local clone has. Through the product's workspace source, its
/// isolated reader, its SQLite store and the author-Git runner: the plan a
/// clone gives; a clone on another branch refused with nothing changed; the
/// fetch and the `worktree add` exactly as the core builds them, with the
/// clone's hooks off and no tag fetched; the new worktree accepted and
/// recorded as the pull request's (one draft, associated, targeting its
/// base); a head the checkout lacks, then one it is behind; a clone's own
/// stale branch never moved; a command the core did not build refused before
/// it runs; and the host's projection from Set Up to the adopted draft.
/// \details `origin` names `ghe.example.test`; each clone's own configuration
/// rewrites that URL to a local bare repository, so nothing reaches a network
/// and no real repository is touched.

namespace {
	using namespace bpr;
	using tests::expect;
	using tests::workspace_contract::git_runner;
	using tests::workspace_contract::read_file;
	using tests::workspace_contract::write_file;

	constexpr auto hosted_url = std::string_view{ "https://ghe.example.test/acme/engine.git" };

	/// [[BPR-2603]]. A worktree's path as the author's Git lists it names the
	/// folder; on Windows Git writes `/` where the folder was made with `\`.
	[[nodiscard]] bool same_folder(const std::string& aListed, const std::filesystem::path& aFolder)
	{
		return std::filesystem::path{ aListed }.lexically_normal() == aFolder.lexically_normal();
	}

	struct fixture
	{
		const git_runner&                                   Git;
		std::filesystem::path                               Root;
		std::filesystem::path                               Hosted;
		std::filesystem::path                               Agent;
		std::filesystem::path                               Profile;
		std::unique_ptr<application::workspace_source_port> Source;
		std::unique_ptr<application::local_draft_git_port>  Reader;
		std::unique_ptr<application::local_draft_store>     Store;
		std::unique_ptr<application::author_git_port>       Author;
		std::uint64_t                                       NextId = 1U;

		[[nodiscard]] auto out(const std::filesystem::path& aDirectory, std::initializer_list<std::string_view> aArguments) const -> std::string
		{
			return Git.output(aDirectory, aArguments, Root / "out.txt");
		}

		[[nodiscard]] auto new_id() -> core::local_draft_id
		{
			auto text = std::to_string(NextId++);
			return { std::string(32U - text.size(), '0') + text };
		}

		[[nodiscard]] auto adopt(const std::filesystem::path& aLocation, const core::pull_request_checkout& aPullRequest) -> application::author_worktree_outcome
		{
			return application::adopt_pull_request_worktree(*Store, *Source, *Reader, aLocation.string(), aPullRequest, new_id(), 1'000, { });
		}

		/// [[BPR-2510]]. Adopted as the host does: the author's Git reads the
		/// branch's upstream.
		[[nodiscard]] auto adopt_tracked(const std::filesystem::path& aLocation, const core::pull_request_checkout& aPullRequest) -> application::author_worktree_outcome
		{
			return application::adopt_pull_request_worktree(*Store, *Source, *Reader, aLocation.string(), aPullRequest, new_id(), 1'000, { }, Author.get());
		}

		/// A clone of the hosted repository on `main`, its origin named for the GHES host.
		[[nodiscard]] auto clone(const std::string& aName) const -> std::filesystem::path
		{
			const auto path = Root / aName;
			Git(Root, { "clone", "--quiet", Hosted.string(), path.string() });
			Git(path, { "remote", "set-url", "origin", hosted_url });
			Git(path, { "config", "url." + Hosted.string() + ".insteadOf", hosted_url });
			Git(path, { "config", "user.name", "Author" });
			Git(path, { "config", "user.email", "author@example.invalid" });
			return path;
		}

		/// The remote agent pushes one more commit to `aBranch`; its commit.
		[[nodiscard]] auto agent_commit(const std::string& aBranch, const std::string& aPath, const std::string& aText) const -> core::git_commit_oid
		{
			Git(Agent, { "checkout", "--quiet", "-B", aBranch });
			write_file(Agent / aPath, aText);
			Git(Agent, { "add", aPath });
			Git(Agent, { "commit", "--quiet", "-m", "Agent: " + aPath });
			Git(Agent, { "push", "--quiet", "origin", aBranch });
			return *core::parse_git_commit_oid(out(Agent, { "rev-parse", "HEAD" }));
		}
	};

	[[nodiscard]] auto pull_request(const std::uint64_t aNumber, const std::string& aBranch, const core::git_commit_oid& aHead) -> core::pull_request_checkout
	{
		auto request             = core::pull_request_checkout{ };
		request.Repository.Host  = "ghe.example.test";
		request.Repository.Owner = "acme";
		request.Repository.Name  = "engine";
		request.HeadRepository   = request.Repository;
		request.Number           = aNumber;
		request.HeadRef          = aBranch;
		request.BaseRef          = "main";
		request.Head             = aHead;
		return request;
	}

	/// A hook of the clone that would leave a file behind if it ran.
	void plant_hook(const std::filesystem::path& aClone, const std::string& aHook)
	{
		const auto path = aClone / ".git" / "hooks" / aHook;
		write_file(path, "#!/bin/sh\ntouch \"$(git rev-parse --git-common-dir)/hook-ran-" + aHook + "\"\n");
		std::filesystem::permissions(path, std::filesystem::perms::owner_all);
	}

	void test_plan_and_refusals(fixture& aFixture, const std::filesystem::path& aEngine, const core::pull_request_checkout& aPullRequest)
	{
		const auto planning = application::plan_pull_request_worktree(*aFixture.Source, aEngine.string(), { }, aPullRequest, { });
		expect(planning.Refusal == core::worktree_refusal::none && planning.Plan.has_value(), "a clone of the repository gives a plan");
		expect(planning.Plan->Path == (aFixture.Root / "engine-pr-128").string() && planning.Plan->Clone == aEngine.string() && planning.Plan->HeadRemote == "origin"
				   && planning.Plan->Branch == aPullRequest.HeadRef,
			   "beside the clone, named for it and the number, from origin");
		const auto elsewhere = application::plan_pull_request_worktree(*aFixture.Source, aEngine.string(), (aFixture.Root / "trees").string(), aPullRequest, { });
		expect(elsewhere.Plan && elsewhere.Plan->Path == (aFixture.Root / "trees" / "engine-pr-128").string(), "or in the folder the author chose");

		const auto plain = aFixture.Root / "plain";
		std::filesystem::create_directories(plain);
		expect(application::plan_pull_request_worktree(*aFixture.Source, plain.string(), { }, aPullRequest, { }).Refusal == core::worktree_refusal::not_a_checkout, "a folder with no Git");
		expect(application::plan_pull_request_worktree(*aFixture.Source, (aFixture.Root / "absent").string(), { }, aPullRequest, { }).Refusal == core::worktree_refusal::not_a_checkout,
			   "a folder that is not there");
		auto dotcom            = aPullRequest;
		dotcom.Repository.Host = "github.com";
		dotcom.HeadRepository  = dotcom.Repository;
		expect(application::plan_pull_request_worktree(*aFixture.Source, aEngine.string(), { }, dotcom, { }).Refusal == core::worktree_refusal::other_repository,
			   "the GHES clone is not the github.com repository of that name");

		// Choose Existing… on the clone as it stands: on main, without the branch.
		const auto before  = aFixture.out(aEngine, { "status", "--porcelain=v2", "--branch" }) + aFixture.out(aEngine, { "for-each-ref" });
		const auto refused = aFixture.adopt(aEngine, aPullRequest);
		expect(refused.Refusal == core::worktree_refusal::other_branch && refused.Branch == "main" && !refused.Draft, "a clone on main is not the pull request's checkout, and says its branch");
		expect(aFixture.adopt(plain, aPullRequest).Refusal == core::worktree_refusal::not_a_checkout, "a plain folder is not a checkout");
		expect(aFixture.adopt(aEngine, dotcom).Refusal == core::worktree_refusal::other_repository, "nor is the GHES clone github.com's");
		expect(before == aFixture.out(aEngine, { "status", "--porcelain=v2", "--branch" }) + aFixture.out(aEngine, { "for-each-ref" }), "reading it changed no branch, ref or file");
		const auto drafts = aFixture.Store->list();
		expect(drafts && drafts->empty(), "and recorded nothing");
	}

	void test_set_up_and_adopt(fixture& aFixture, const std::filesystem::path& aEngine, const core::pull_request_checkout& aPullRequest)
	{
		const auto plan = *application::plan_pull_request_worktree(*aFixture.Source, aEngine.string(), { }, aPullRequest, { }).Plan;
		plant_hook(aEngine, "post-checkout");
		plant_hook(aEngine, "reference-transaction");
		aFixture.Git(aFixture.Agent, { "tag", "v9-agent" });
		aFixture.Git(aFixture.Agent, { "push", "--quiet", "origin", "v9-agent" });

		// A command the core did not build runs nothing.
		auto forced = plan.Fetches.front();
		forced.Arguments.insert(forced.Arguments.begin() + 3, "--tags");
		expect(!aFixture.Author->fetch(forced, { }) && aFixture.Author->fetch(forced, { }).error().Failure == application::author_git_failure::malformed, "a fetch with an added option is refused");
		auto reset = plan.Add;
		reset.Arguments.insert(reset.Arguments.begin() + 4, "--force");
		expect(!aFixture.Author->add_worktree(reset, { }) && aFixture.Author->add_worktree(reset, { }).error().Failure == application::author_git_failure::malformed,
			   "a worktree add with an added option is refused");
		auto elsewhere = plan.Add;
		elsewhere.Path = (aFixture.Root / "elsewhere").string();
		expect(!aFixture.Author->add_worktree(elsewhere, { }), "a folder that is not the one its arguments name is refused");
		expect(!std::filesystem::exists(plan.Path) && !std::filesystem::exists(aFixture.Root / "elsewhere")
				   && aFixture.Git.status(aEngine, { "rev-parse", "--verify", "-q", "refs/remotes/origin/" + aPullRequest.HeadRef }, std::nullopt, aFixture.Root / "none.txt") != 0,
			   "and nothing was fetched or made");

		const auto made = application::set_up_pull_request_worktree(*aFixture.Author, plan, { });
		expect(made.Refusal == core::worktree_refusal::none && made.Created && made.Location == plan.Path, "the worktree is set up: " + made.Message);
		const auto head = std::string{ core::canonical_hex(*aPullRequest.Head).view() };
		expect(aFixture.out(std::filesystem::path{ plan.Path }, { "rev-parse", "HEAD" }) == head, "at the pull request's head");
		expect(aFixture.out(std::filesystem::path{ plan.Path }, { "symbolic-ref", "--short", "HEAD" }) == aPullRequest.HeadRef, "on the pull request's branch");
		expect(aFixture.out(aEngine, { "rev-parse", "refs/remotes/origin/" + aPullRequest.HeadRef }) == head, "origin's tracking ref is what was fetched");
		expect(aFixture.out(aEngine, { "symbolic-ref", "--short", "HEAD" }) == "main", "the clone itself stays on main");
		expect(aFixture.out(aEngine, { "tag", "--list" }).empty(), "no tag came with the fetch");
		expect(!std::filesystem::exists(aEngine / ".git" / "hook-ran-post-checkout") && !std::filesystem::exists(aEngine / ".git" / "hook-ran-reference-transaction"),
			   "none of the clone's hooks ran");
		expect(read_file(std::filesystem::path{ plan.Path } / "src" / "ranking.cpp") == "int rank = 1;\n", "its files are the branch's");

		const auto adopted = aFixture.adopt(std::filesystem::path{ plan.Path }, aPullRequest);
		expect(adopted.accepted() && adopted.Relation == core::head_relation::same && adopted.Branch == aPullRequest.HeadRef, "the new worktree is the pull request's");
		const auto draft = aFixture.Store->find(*adopted.Draft);
		expect(draft.has_value(), "its draft is stored");
		expect(draft->Association && draft->Association->Number == 128U && draft->Association->Host == "ghe.example.test" && draft->Association->Owner == "acme"
				   && draft->Association->Name == "engine" && draft->Association->HeadRef == aPullRequest.HeadRef,
			   "associated with the pull request on its own host");
		expect(draft->Branch == aPullRequest.HeadRef && draft->Target.Target.Branch == "main" && draft->Target.Target.Repository.Host == "ghe.example.test"
				   && draft->Candidates.size() == 1U && draft->Candidates.front().Head == *aPullRequest.Head,
			   "its branch, the pull request's base as its target, and the head as its first candidate");
		const auto again  = aFixture.adopt(std::filesystem::path{ plan.Path }, aPullRequest);
		const auto drafts = aFixture.Store->list();
		expect(again.accepted() && again.Draft == adopted.Draft && drafts && drafts->size() == 1U, "choosing it again resumes the one draft");

		const auto repeated = application::set_up_pull_request_worktree(*aFixture.Author, plan, { });
		expect(repeated.Refusal == core::worktree_refusal::add_failed && !repeated.Created && !repeated.Message.empty(), "a second set-up at the same folder is refused in Git's own words");
	}

	void test_moved_heads(fixture& aFixture, const std::filesystem::path& aEngine, core::pull_request_checkout aPullRequest)
	{
		const auto worktree = aFixture.Root / "engine-pr-128";
		// The agent pushes again: the read's head is one the worktree lacks.
		aPullRequest.Head = aFixture.agent_commit(aPullRequest.HeadRef, "src/weights.cpp", "int weight = 2;\n");
		const auto before = aFixture.out(worktree, { "rev-parse", "HEAD" });
		const auto absent = aFixture.adopt(worktree, aPullRequest);
		expect(absent.Refusal == core::worktree_refusal::head_missing && !absent.Draft, "the pull request's newest commit is not here");
		// Fetched but not pulled: behind, by name.
		const auto branches = std::vector<std::string>{ aPullRequest.HeadRef };
		expect(aFixture.Author->fetch(*core::make_worktree_fetch_command(aEngine.string(), "origin", branches), { }).has_value(), "the author's Git fetches the branch");
		const auto behind = aFixture.adopt(worktree, aPullRequest);
		expect(behind.Refusal == core::worktree_refusal::behind && behind.Relation == core::head_relation::behind, "behind the pull request is refused by name");
		expect(aFixture.out(worktree, { "rev-parse", "HEAD" }) == before, "and its branch was not moved to agree");
		// The author's own commit on top of the pull request's head: ahead.
		aFixture.Git(worktree, { "merge", "--quiet", "--ff-only", "origin/" + aPullRequest.HeadRef });
		write_file(worktree / "src" / "mine.cpp", "int mine;\n");
		aFixture.Git(worktree, { "add", "src/mine.cpp" });
		aFixture.Git(worktree, { "commit", "--quiet", "-m", "Mine" });
		const auto ahead = aFixture.adopt(worktree, aPullRequest);
		expect(ahead.accepted() && ahead.Relation == core::head_relation::ahead, "a commit on top of the pull request's head is accepted as ahead");
	}

	void test_a_clone_with_the_branch(fixture& aFixture, const core::pull_request_checkout& aPullRequest)
	{
		// A stale local branch of that name: never moved, never checked out.
		const auto stale = aFixture.clone("stale");
		aFixture.Git(stale, { "update-ref", "refs/heads/" + aPullRequest.HeadRef, "refs/remotes/origin/main" });
		const auto stalePlan = *application::plan_pull_request_worktree(*aFixture.Source, stale.string(), { }, aPullRequest, { }).Plan;
		const auto refused   = application::set_up_pull_request_worktree(*aFixture.Author, stalePlan, { });
		expect(refused.Refusal == core::worktree_refusal::local_branch_behind && !refused.Created && !std::filesystem::exists(stalePlan.Path), "a clone's own branch behind GitHub's makes no worktree");
		expect(aFixture.out(stale, { "rev-parse", "refs/heads/" + aPullRequest.HeadRef }) == aFixture.out(stale, { "rev-parse", "refs/remotes/origin/main" }), "and is not moved");

		// The same branch already at GitHub's: the worktree is on that branch.
		const auto current = aFixture.clone("current");
		aFixture.Git(current, { "fetch", "--quiet", "origin", "+refs/heads/" + aPullRequest.HeadRef + ":refs/remotes/origin/" + aPullRequest.HeadRef });
		aFixture.Git(current, { "update-ref", "refs/heads/" + aPullRequest.HeadRef, "refs/remotes/origin/" + aPullRequest.HeadRef });
		const auto currentPlan = *application::plan_pull_request_worktree(*aFixture.Source, current.string(), { }, aPullRequest, { }).Plan;
		const auto made        = application::set_up_pull_request_worktree(*aFixture.Author, currentPlan, { });
		expect(made.Refusal == core::worktree_refusal::none && made.Created
				   && aFixture.out(std::filesystem::path{ currentPlan.Path }, { "symbolic-ref", "--short", "HEAD" }) == aPullRequest.HeadRef,
			   "a clone that has the branch at GitHub's gets a worktree on it: " + made.Message);
	}

	/// [[BPR-2510]]. A clone's worktrees, listed by the author's Git and
	/// picked by the core: on the head branch by name, under another name
	/// tracking it, at its head, and more than one.
	void test_finding_a_worktree(fixture& aFixture, const core::pull_request_checkout& aPullRequest)
	{
		const auto finder = aFixture.clone("finder");
		aFixture.Git(finder, { "fetch", "--quiet", "origin", "+refs/heads/" + aPullRequest.HeadRef + ":refs/remotes/origin/" + aPullRequest.HeadRef });
		const auto candidate = *adapters::workspace::read_clone(finder.string());
		const auto select    = [&] {
			const auto listed = application::list_clone_worktrees(*aFixture.Author, candidate, { });
			expect(listed.has_value(), "the author's Git lists the clone's worktrees and branches");
			return core::select_pull_request_worktree(aPullRequest, std::vector{ *listed });
		};
		expect(select().State == core::worktree_selection_state::none, "a clone with no worktree on the pull request has none to use");

		// A worktree on a branch of another name that tracks the head.
		const auto renamed = aFixture.Root / "finder-ranking";
		aFixture.Git(finder, { "worktree", "add", "--quiet", "--track", "-b", "ranking-local", renamed.string(), "refs/remotes/origin/" + aPullRequest.HeadRef });
		auto selection = select();
		expect(selection.State == core::worktree_selection_state::found && same_folder(selection.Candidates.front().Path, renamed)
				   && selection.Candidates.front().Basis == core::worktree_match_basis::tracking_branch && selection.Candidates.front().Branch == "ranking-local",
			   "the worktree whose branch tracks the head under another name is found");
		const auto untracked = aFixture.adopt(renamed, aPullRequest);
		expect(untracked.Refusal == core::worktree_refusal::other_branch, "ahead of the head under another name, it is not known as the pull request's until its upstream is read: " + std::string{ core::stable_name(untracked.Refusal) });
		const auto adopted = aFixture.adopt_tracked(renamed, aPullRequest);
		expect(adopted.accepted() && adopted.Branch == "ranking-local" && adopted.Relation == core::head_relation::ahead, "with it read: accepted as ahead, its own branch name kept: " + std::string{ core::stable_name(adopted.Refusal) } + " " + std::string{ core::stable_name(adopted.Relation) });
		const auto draft = aFixture.Store->find(*adopted.Draft);
		expect(draft && draft->Branch == "ranking-local" && draft->Association && draft->Association->HeadRef == aPullRequest.HeadRef,
			   "its draft prepares the local branch and is associated with the head branch by its own name");

		// An untracked branch at the head ranks below it.
		const auto atHead = aFixture.Root / "finder-try";
		aFixture.Git(finder, { "worktree", "add", "--quiet", "-b", "try-it", atHead.string(), std::string{ core::canonical_hex(*aPullRequest.Head).view() } });
		selection = select();
		expect(selection.State == core::worktree_selection_state::found && same_folder(selection.Candidates.front().Path, renamed), "a branch match outranks a commit match");

		// A second on the pull request's branch: the author chooses.
		const auto named = aFixture.Root / "finder-named";
		aFixture.Git(finder, { "worktree", "add", "--quiet", "--track", "-b", aPullRequest.HeadRef, named.string(), "refs/remotes/origin/" + aPullRequest.HeadRef });
		selection = select();
		expect(selection.State == core::worktree_selection_state::ambiguous && selection.Candidates.size() == 2U, "two on its branches are ambiguous, never guessed between");

		// A worktree whose folder is gone is never offered.
		std::filesystem::remove_all(named);
		selection = select();
		expect(selection.State == core::worktree_selection_state::found && same_folder(selection.Candidates.front().Path, renamed), "a worktree whose folder is gone is not one");
		aFixture.Git(finder, { "worktree", "prune" });
	}

	/// [[BPR-2510]]. A fork's pull request in a clone with only the base
	/// remote: refs/pull/N/head is fetched from the base and the worktree
	/// starts there, tracking it.
	void test_a_fork_from_its_base(fixture& aFixture, const core::pull_request_checkout& aPullRequest)
	{
		auto fork                 = aPullRequest;
		fork.Number               = 140U;
		fork.HeadRepository.Owner = "octo";
		aFixture.Git(aFixture.Hosted, { "update-ref", "refs/pull/140/head", std::string{ core::canonical_hex(*aPullRequest.Head).view() } });
		const auto base     = aFixture.clone("forked");
		const auto planning = application::plan_pull_request_worktree(*aFixture.Source, base.string(), { }, fork, { });
		expect(planning.Plan && planning.Plan->FromPullRef && planning.Plan->HeadRemote == "origin", "a clone with only the base remote plans the fork's head from the base");
		const auto made = application::set_up_pull_request_worktree(*aFixture.Author, *planning.Plan, { });
		expect(made.Refusal == core::worktree_refusal::none && made.Created, "the fork's head is fetched as refs/pull/140/head and the worktree made: " + made.Message);
		expect(aFixture.out(std::filesystem::path{ planning.Plan->Path }, { "rev-parse", "HEAD" }) == std::string{ core::canonical_hex(*aPullRequest.Head).view() },
			   "at the pull request's head");
		expect(aFixture.Git.status(base, { "config", "--get", "branch." + aPullRequest.HeadRef + ".merge" }, std::nullopt, aFixture.Root / "none.txt") != 0,
			   "its branch has the head's own name and no guessed upstream");
		const auto adopted = aFixture.adopt_tracked(std::filesystem::path{ planning.Plan->Path }, fork);
		expect(adopted.accepted(), "and is accepted as the fork's pull request's worktree with no remote for the fork");
		const auto listed = application::list_clone_worktrees(*aFixture.Author, *adapters::workspace::read_clone(base.string()), { });
		expect(listed && core::select_pull_request_worktree(fork, std::vector{ *listed }).State == core::worktree_selection_state::found, "and found as such again");
	}

	class queue final : public application::effect_executor, public application::decision_executor
	{
	public:
		void                              post(std::function<void()> aTask) override { Tasks.push_back(std::move(aTask)); }
		std::deque<std::function<void()>> Tasks;
	};

	class recorder final : public application::author_worktree_port
	{
	public:
		void publish(const application::author_worktree_projection& aProjection) override
		{
			Last = aProjection;
			Activities.push_back(aProjection.Activity);
		}
		void adopted(const core::local_draft_id& aDraft, std::optional<application::local_draft_discovery> aObserved) override
		{
			Adopted.push_back(aDraft);
			Observed.push_back(std::move(aObserved));
		}
		application::author_worktree_projection                        Last;
		std::vector<core::worktree_activity>                           Activities;
		std::vector<core::local_draft_id>                              Adopted;
		std::vector<std::optional<application::local_draft_discovery>> Observed;
	};

	class workbench_recorder final : public application::local_draft_workbench_port
	{
	public:
		void                                          publish(const application::local_draft_workbench_projection& aProjection) override { Last = aProjection; }
		void                                          publish(const application::local_draft_home_projection&) override { }
		application::local_draft_workbench_projection Last;
	};

	/// [[BPR-2593]]. Opening the draft a found worktree was accepted for
	/// takes what accepting it read: the worktree is not read again. The
	/// controls: a resume with nothing handed on, and one handed what was
	/// read for another target, each read it.
	void test_opening_the_adopted_draft(fixture& aFixture, const std::filesystem::path& aProfile, const std::filesystem::path& aGit, const core::local_draft_id& aDraft,
										const application::local_draft_discovery& aObserved)
	{
		auto effects   = queue{ };
		auto decisions = queue{ };
		auto port      = workbench_recorder{ };
		auto counting  = tests::workspace_contract::counting_workspace_source{ *aFixture.Source };
		auto reader    = [&aFixture, aGit](std::stop_token) -> application::publication_git_result<std::unique_ptr<application::local_draft_git_port>> {
			auto made = adapters::git::make_installed_git_local_draft_reader(
				{ .GitExecutable = aGit, .IsolationRoot = std::filesystem::canonical(aFixture.Root / "host-reader"), .WindowsSystemRoot = tests::git_contract::windows_system_root() });
			if (!made) {
				return std::unexpected{ application::publication_git_error{ .Failure = application::publication_git_failure::unavailable } };
			}
			return std::move(*made);
		};
		auto       workbench = application::local_draft_workbench{ [aProfile] { return adapters::sqlite::open_local_draft_store(aProfile); }, counting, reader, effects, decisions, port, { }, [] { return std::int64_t{ 3'000 }; } };
		const auto drain     = [&] {
			while (!effects.Tasks.empty() || !decisions.Tasks.empty()) {
				for (auto* const lane : { &effects, &decisions }) {
					while (!lane->Tasks.empty()) {
						auto task = std::move(lane->Tasks.front());
						lane->Tasks.pop_front();
						task();
					}
				}
			}
		};

		workbench.resume(aDraft, aObserved);
		drain();
		expect(port.Last.Draft && port.Last.Draft->Id == aDraft && port.Last.Head == aObserved.Head && port.Last.Target && port.Last.Target->Target == aObserved.Target->Target && !port.Last.WorktreeMissing,
			   "the adopted draft opens on what accepting its worktree read");
		expect(counting.Reads.Opens == 0U && counting.Reads.Lists == 0U && counting.Reads.Files.empty(), "and the worktree is not read again: opened " + std::to_string(counting.Reads.Opens));
		const auto shared = port.Last;

		workbench.resume(aDraft);
		drain();
		expect(port.Last.Draft && port.Last.Head == aObserved.Head && counting.Reads.Opens > 0U && counting.Reads.Lists > 0U, "control: a resume with nothing handed on reads the worktree");
		expect(port.Last.Target == shared.Target && port.Last.TargetTip == shared.TargetTip && port.Last.Comparison == shared.Comparison && port.Last.Working == shared.Working
				   && port.Last.Chain == shared.Chain && port.Last.Match == shared.Match && port.Last.Branch == shared.Branch && port.Last.Source == shared.Source,
			   "and shows exactly what the handed-on read showed");

		counting.Reads = { };
		auto elsewhere = aObserved;
		elsewhere.Target->Target.Branch += "-elsewhere";
		workbench.resume(aDraft, elsewhere);
		drain();
		expect(port.Last.Draft && port.Last.Target && port.Last.Target->Target == aObserved.Target->Target && counting.Reads.Opens > 0U && counting.Reads.Lists > 0U,
			   "control: what was read for another target is not taken; the worktree is read for the draft's own");
		workbench.shutdown();
		drain();
		std::cout << "adopted-draft-opens-once:pass\n";
	}

	/// [[BPR-2674]]. The owner, 2026-12-18, in Author on their own pull
	/// request's worktree: "I am currently looking at the diff of a file and
	/// it doesn't match what's on GitHub. It matches an earlier commit and
	/// refreshing doesn't seem to update what I'm seeing in the app." The
	/// draft's captured comparison follows its worktree: a head that moved is
	/// captured with no press and the file in front stays in front; a Refresh
	/// with nothing new captures nothing; a working file the author selected
	/// holds the capture as an offer until the author's own Refresh.
	void test_a_pull_requests_worktree_is_followed(fixture& aFixture, const std::filesystem::path& aProfile, const std::filesystem::path& aGit, const core::local_draft_id& aDraft,
												   const std::filesystem::path& aWorktree)
	{
		auto effects   = queue{ };
		auto decisions = queue{ };
		auto port      = workbench_recorder{ };
		auto reader    = [&aFixture, aGit](std::stop_token) -> application::publication_git_result<std::unique_ptr<application::local_draft_git_port>> {
			auto made = adapters::git::make_installed_git_local_draft_reader(
				{ .GitExecutable = aGit, .IsolationRoot = std::filesystem::canonical(aFixture.Root / "host-reader"), .WindowsSystemRoot = tests::git_contract::windows_system_root() });
			if (!made) {
				return std::unexpected{ application::publication_git_error{ .Failure = application::publication_git_failure::unavailable } };
			}
			return std::move(*made);
		};
		auto       workbench = application::local_draft_workbench{ [aProfile] { return adapters::sqlite::open_local_draft_store(aProfile); }, *aFixture.Source, reader, effects, decisions, port, { }, [] { return std::int64_t{ 5'000 }; }, core::make_xdiff_line_matcher() };
		const auto drain     = [&] {
			while (!effects.Tasks.empty() || !decisions.Tasks.empty()) {
				for (auto* const lane : { &effects, &decisions }) {
					while (!lane->Tasks.empty()) {
						auto task = std::move(lane->Tasks.front());
						lane->Tasks.pop_front();
						task();
					}
				}
			}
		};
		const auto commit = [&](const std::string& aText, const std::string& aMessage) {
			write_file(aWorktree / "src" / "followed.cpp", aText);
			aFixture.Git(aWorktree, { "add", "src/followed.cpp" });
			aFixture.Git(aWorktree, { "commit", "--quiet", "-m", aMessage });
			return *core::parse_git_commit_oid(aFixture.out(aWorktree, { "rev-parse", "HEAD" }));
		};
		const auto captures = [&] { return port.Last.Draft ? port.Last.Draft->Candidates.size() : std::size_t{ 0U }; };
		const auto right    = [&] { return port.Last.File && port.Last.File->Presented && port.Last.File->Presented->Right ? *port.Last.File->Presented->Right : std::string{ }; };

		workbench.resume(aDraft);
		drain();
		expect(port.Last.Draft && core::draft_on_github(*port.Last.Draft) && captures() == 1U, "the adopted draft is its pull request's worktree, with one capture");
		const auto start = port.Last.Draft->Candidates.back().Head;

		// Nothing moved: nothing is read or captured.
		workbench.follow(start);
		expect(effects.Tasks.empty() && decisions.Tasks.empty(), "a head the capture already holds starts no read");
		drain();
		expect(captures() == 1U, "and captures nothing");

		// The owner's steps: a commit in the worktree. No Refresh is pressed.
		const auto first = commit("int followed = 1;\n", "Followed");
		expect(captures() == 1U && port.Last.Draft->Candidates.back().Head == start, "before the worktree is read the draft holds the earlier commit");
		workbench.follow(first);
		drain();
		expect(captures() == 2U && port.Last.Draft->Candidates.back().Head == first && port.Last.Shown == port.Last.Draft->Candidates.back().Ordinal && !port.Last.RefreshOffered,
			   "the moved head is captured with no press, and shown: captures " + std::to_string(captures()));
		expect(port.Last.Draft->Candidates.front().Head == start, "the earlier capture is kept");
		workbench.follow(first);
		expect(effects.Tasks.empty() && decisions.Tasks.empty(), "the same head again starts no read");

		// The file in front stays in front, with the new contents.
		workbench.open_file("src/followed.cpp");
		drain();
		expect(port.Last.File && port.Last.File->Path == "src/followed.cpp" && right() == "int followed = 1;\n", "the committed file's captured after side is its committed text");
		const auto second = commit("int followed = 2;\n", "Followed again");
		workbench.follow(second);
		drain();
		expect(captures() == 3U && port.Last.File && port.Last.File->Path == "src/followed.cpp" && right() == "int followed = 2;\n",
			   "an open diff follows the commit and keeps its file: " + (port.Last.File ? port.Last.File->Path : std::string{ "none" }) + " " + right());

		// The window's Refresh with nothing new keeps what the draft has.
		workbench.refresh();
		drain();
		expect(captures() == 3U && !port.Last.Store && port.Last.File && port.Last.File->Path == "src/followed.cpp", "a Refresh with nothing new captures nothing and keeps the file");

		// A working file the author selected is theirs to capture: offered, not taken.
		write_file(aWorktree / "src" / "working.cpp", "int working = 1;\n");
		workbench.observe_saved("src/working.cpp");
		drain();
		workbench.include("src/working.cpp", true);
		drain();
		const auto third = commit("int followed = 3;\n", "Followed a third time");
		workbench.follow(third);
		drain();
		expect(captures() == 3U && port.Last.RefreshOffered && right() == "int followed = 2;\n", "with a working file selected the capture is offered, not taken: captures " + std::to_string(captures()));
		workbench.refresh();
		drain();
		expect(captures() == 4U && port.Last.Draft->Candidates.back().Head == third && !port.Last.RefreshOffered && port.Last.File && port.Last.File->Path == "src/followed.cpp"
				   && right() == "int followed = 3;\n",
			   "the author's Refresh captures it, and the file stays in front");
		std::filesystem::remove(aWorktree / "src" / "working.cpp");
		// The fixture's worktree goes back to the pull request's head for the checks after this one.
		aFixture.Git(aWorktree, { "reset", "--quiet", "--hard", std::string{ core::canonical_hex(start).view() } });
		workbench.shutdown();
		drain();
		std::cout << "pull-request-worktree-followed:pass\n";
	}

	void test_the_host(fixture& aFixture, const std::filesystem::path& aProfile, const std::filesystem::path& aGit)
	{
		const auto head        = aFixture.agent_commit("agent/second", "src/second.cpp", "int second;\n");
		const auto pullRequest = pull_request(129U, "agent/second", head);
		const auto clone       = aFixture.clone("hosted-clone");
		auto       effects     = queue{ };
		auto       authorLane  = queue{ };
		auto       decisions   = queue{ };
		auto       port        = recorder{ };
		auto       ids         = std::uint64_t{ 900U };
		auto       services    = application::author_worktree_services{ };
		services.Store         = [aProfile] { return adapters::sqlite::open_local_draft_store(aProfile); };
		services.Source        = aFixture.Source.get();
		services.Reader        = [&aFixture, aGit](std::stop_token) -> application::publication_git_result<std::unique_ptr<application::local_draft_git_port>> {
			auto made = adapters::git::make_installed_git_local_draft_reader(
				{ .GitExecutable = aGit, .IsolationRoot = std::filesystem::canonical(aFixture.Root / "host-reader"), .WindowsSystemRoot = tests::git_contract::windows_system_root() });
			if (!made) {
				return std::unexpected{ application::publication_git_error{ .Failure = application::publication_git_failure::unavailable } };
			}
			return std::move(*made);
		};
		services.AuthorGit = aFixture.Author.get();
		services.NewId     = [&ids] { return core::local_draft_id{ std::string(29U, '0') + std::to_string(ids++) }; };
		services.Now       = [] { return std::int64_t{ 2'000 }; };
		auto       host    = application::author_worktree_host{ std::move(services), effects, authorLane, decisions, port };
		const auto drain   = [&] {
			while (!effects.Tasks.empty() || !authorLane.Tasks.empty() || !decisions.Tasks.empty()) {
				for (auto* const lane : { &effects, &authorLane, &decisions }) {
					while (!lane->Tasks.empty()) {
						auto task = std::move(lane->Tasks.front());
						lane->Tasks.pop_front();
						task();
					}
				}
			}
		};

		host.choose_existing(clone.string());
		drain();
		expect(port.Last.Outcome && port.Last.Outcome->Refusal == core::worktree_refusal::pull_request_unknown, "before the pull request is read, a choice says so instead of doing nothing");
		host.set_pull_request(pullRequest);
		expect(port.Last.Offer.SetUp && port.Last.Offer.ChooseExisting && !port.Last.Offer.Open && !port.Last.Outcome, "not checked out here: both ways are offered");

		host.choose_existing(clone.string());
		expect(port.Last.Activity == core::worktree_activity::reading && port.Last.Offer == core::worktree_offer{ }, "while the folder is read nothing else is offered");
		drain();
		expect(port.Last.Activity == core::worktree_activity::idle && port.Last.Outcome && port.Last.Outcome->Refusal == core::worktree_refusal::other_branch
				   && port.Last.Outcome->Branch == "main" && port.Last.Offer.ChooseExisting && port.Adopted.empty(),
			   "a clone on main is refused with its branch, and the row offers again");

		host.set_up();
		expect(port.Last.Activity == core::worktree_activity::idle, "Set Up without a plan runs nothing");
		host.plan(clone.string(), { });
		drain();
		expect(port.Last.Planning && port.Last.Planning->Plan && port.Last.Planning->Plan->Path == (aFixture.Root / "hosted-clone-pr-129").string(), "the dialog's plan for the chosen clone");
		host.set_up();
		expect(port.Last.Activity == core::worktree_activity::setting_up && port.Last.Offer == core::worktree_offer{ }, "setting up");
		drain();
		expect(port.Last.Activity == core::worktree_activity::idle && port.Last.Outcome && port.Last.Outcome->accepted() && port.Last.Outcome->Created
				   && port.Last.Outcome->Location == (aFixture.Root / "hosted-clone-pr-129").string(),
			   "the worktree was made and accepted: " + (port.Last.Outcome ? port.Last.Outcome->Message : std::string{ }));
		expect(port.Adopted.size() == 1U && port.Last.Associated == std::optional{ port.Adopted.front() } && port.Last.Offer.Open && !port.Last.Offer.SetUp,
			   "its draft is handed to the window once, and the row now opens it");
		expect(aFixture.out(aFixture.Root / "hosted-clone-pr-129", { "rev-parse", "HEAD" }) == std::string{ core::canonical_hex(head).view() }, "at the pull request's head");
		expect(host.is_quiescent(), "nothing is left running");

		// Another pull request starts clean.
		host.set_pull_request(pull_request(130U, "agent/third", head));
		expect(!port.Last.Outcome && !port.Last.Associated && !port.Last.Planning && port.Last.Offer.SetUp, "another pull request shows none of the last one's state");
		host.shutdown();
	}

	/// [[BPR-2633]]. Fetch and Update. Owner, 2026-12-15: "When I went to the
	/// author tab and clicked use found worktree it told me that my local
	/// checkout didnt have the commit, that's because i did a merge from
	/// master using the github interface." The base is merged into the pull
	/// request's branch on "GitHub"; the author's worktree lacks that merge.
	/// A failed fetch and a dirty tree are refused with the worktree as it
	/// was; then, through the host, the offer, the fetch, the fast-forward
	/// and the worktree bound; then a diverged branch refused and not moved.
	void test_fetch_and_update(fixture& aFixture, const std::filesystem::path& aProfile, const std::filesystem::path& aGit)
	{
		const auto branch   = std::string{ "agent/update" };
		const auto first    = aFixture.agent_commit(branch, "src/update.cpp", "int update = 1;\n");
		const auto clone    = aFixture.clone("update-clone");
		const auto worktree = aFixture.Root / "update-clone-pr-131";
		aFixture.Git(clone, { "fetch", "--quiet", "origin", "+refs/heads/" + branch + ":refs/remotes/origin/" + branch });
		aFixture.Git(clone, { "worktree", "add", "--quiet", "-b", branch, worktree.string(), "origin/" + branch });
		aFixture.Git(clone, { "branch", "--quiet", "--set-upstream-to=origin/" + branch, branch });
		plant_hook(clone, "post-merge");
		const auto at    = [&aFixture, &worktree] { return aFixture.out(worktree, { "rev-parse", "HEAD" }); };
		const auto hex   = [](const core::git_commit_oid& aCommit) { return std::string{ core::canonical_hex(aCommit).view() }; };
		const auto local = at();
		expect(local == hex(first), "the worktree is at the pull request's first head");

		// GitHub's "Update branch": main moves on and is merged into the branch there.
		aFixture.Git(aFixture.Agent, { "checkout", "--quiet", "main" });
		aFixture.Git(aFixture.Agent, { "pull", "--quiet", "--ff-only", "origin", "main" });
		write_file(aFixture.Agent / "src" / "base.cpp", "int base = 1;\n");
		aFixture.Git(aFixture.Agent, { "add", "src/base.cpp" });
		aFixture.Git(aFixture.Agent, { "commit", "--quiet", "-m", "Base moves on" });
		aFixture.Git(aFixture.Agent, { "push", "--quiet", "origin", "main" });
		aFixture.Git(aFixture.Agent, { "checkout", "--quiet", branch });
		aFixture.Git(aFixture.Agent, { "merge", "--quiet", "--no-ff", "-m", "Merge main into " + branch, "main" });
		aFixture.Git(aFixture.Agent, { "push", "--quiet", "origin", branch });
		const auto merged      = *core::parse_git_commit_oid(aFixture.out(aFixture.Agent, { "rev-parse", "HEAD" }));
		const auto pullRequest = pull_request(131U, branch, merged);

		const auto refused = aFixture.adopt_tracked(worktree, pullRequest);
		expect(refused.Refusal == core::worktree_refusal::head_missing && refused.Update.has_value(), "the merge made on GitHub is not here, and an update is planned");
		const auto& plan = *refused.Update;
		expect(plan.Branch == branch && plan.Head == merged && same_folder(plan.Worktree, worktree) && plan.Fetch.Remote == "origin" && plan.FastForward.Target == merged,
			   "the plan fetches from origin and fast-forwards that branch to the merge: " + plan.Fetch.Text + " / " + plan.FastForward.Text);

		// A command the core did not build runs nothing.
		auto forged = plan.FastForward;
		forged.Arguments.insert(forged.Arguments.begin() + 5, "--no-ff");
		const auto forgedRun = aFixture.Author->fast_forward(forged, { });
		expect(!forgedRun && forgedRun.error().Failure == application::author_git_failure::malformed && at() == local, "a fast-forward with an added option is refused before it runs");

		// The fetch fails: nothing in the worktree changes.
		aFixture.Git(clone, { "config", "--unset", "url." + aFixture.Hosted.string() + ".insteadOf" });
		aFixture.Git(clone, { "config", "url." + (aFixture.Root / "gone.git").string() + ".insteadOf", std::string{ hosted_url } });
		const auto unfetched = application::update_pull_request_worktree(*aFixture.Author, plan, { });
		expect(unfetched.Refusal == core::worktree_refusal::fetch_failed && !unfetched.Message.empty() && at() == local, "a failed fetch is refused in Git's words, the branch not moved");
		expect(core::worktree_update_mends(unfetched.Refusal), "and may be pressed again");
		aFixture.Git(clone, { "config", "--unset", "url." + (aFixture.Root / "gone.git").string() + ".insteadOf" });
		aFixture.Git(clone, { "config", "url." + aFixture.Hosted.string() + ".insteadOf", std::string{ hosted_url } });

		// A dirty tree: fetched, never moved, and the change kept.
		write_file(worktree / "src" / "update.cpp", "int update = 2; // mine\n");
		const auto dirty = application::update_pull_request_worktree(*aFixture.Author, plan, { });
		expect(dirty.Refusal == core::worktree_refusal::uncommitted_changes && dirty.Relation == core::head_relation::behind, "uncommitted changes are refused by name");
		expect(at() == local && read_file(worktree / "src" / "update.cpp") == "int update = 2; // mine\n" && !std::filesystem::exists(worktree / "src" / "base.cpp"),
			   "the branch is not moved and the author's change is as it was");
		expect(aFixture.out(worktree, { "stash", "list" }).empty(), "nothing was stashed");
		aFixture.Git(worktree, { "checkout", "--quiet", "--", "src/update.cpp" });

		// Through the host: the refusal offers Fetch and Update; the press binds it.
		auto       effects       = queue{ };
		auto       authorLane    = queue{ };
		auto       decisions     = queue{ };
		auto       port          = recorder{ };
		auto       ids           = std::uint64_t{ 700U };
		const auto make_services = [&] {
			auto services   = application::author_worktree_services{ };
			services.Store  = [aProfile] { return adapters::sqlite::open_local_draft_store(aProfile); };
			services.Source = aFixture.Source.get();
			services.Reader = [&aFixture, aGit](std::stop_token) -> application::publication_git_result<std::unique_ptr<application::local_draft_git_port>> {
				auto made = adapters::git::make_installed_git_local_draft_reader(
					{ .GitExecutable = aGit, .IsolationRoot = std::filesystem::canonical(aFixture.Root / "host-reader"), .WindowsSystemRoot = tests::git_contract::windows_system_root() });
				if (!made) {
					return std::unexpected{ application::publication_git_error{ .Failure = application::publication_git_failure::unavailable } };
				}
				return std::move(*made);
			};
			services.AuthorGit = aFixture.Author.get();
			services.NewId     = [&ids] { return core::local_draft_id{ std::string(29U, '0') + std::to_string(ids++) }; };
			services.Now       = [] { return std::int64_t{ 4'000 }; };
			return services;
		};
		auto       host  = application::author_worktree_host{ make_services(), effects, authorLane, decisions, port };
		const auto drain = [&] {
			while (!effects.Tasks.empty() || !authorLane.Tasks.empty() || !decisions.Tasks.empty()) {
				for (auto* const lane : { &effects, &authorLane, &decisions }) {
					while (!lane->Tasks.empty()) {
						auto task = std::move(lane->Tasks.front());
						lane->Tasks.pop_front();
						task();
					}
				}
			}
		};
		host.set_pull_request(pullRequest);
		drain();
		expect(!port.Last.Offer.Update, "nothing to update before a folder is refused");
		host.update();
		expect(port.Last.Activity == core::worktree_activity::idle, "an update with none planned runs nothing");
		host.choose_existing(worktree.string());
		drain();
		// The fetch above brought the merge, so the worktree is behind now.
		expect(port.Last.Outcome && port.Last.Outcome->Refusal == core::worktree_refusal::behind && port.Last.Outcome->Update && port.Last.Offer.Update && port.Adopted.empty(),
			   "the refusal offers Fetch and Update");
		host.update();
		expect(port.Last.Activity == core::worktree_activity::updating && port.Last.Offer == core::worktree_offer{ }, "while it updates nothing else is offered");
		drain();
		expect(port.Last.Activity == core::worktree_activity::idle && port.Last.Outcome && port.Last.Outcome->accepted() && port.Last.Outcome->Relation == core::head_relation::same,
			   "fetched, fast-forwarded and bound: " + (port.Last.Outcome ? std::string{ core::stable_name(port.Last.Outcome->Refusal) } + " " + port.Last.Outcome->Message : std::string{ }));
		expect(port.Adopted.size() == 1U && port.Last.Associated == std::optional{ port.Adopted.front() } && port.Last.Offer.Open && !port.Last.Offer.Update,
			   "its draft is handed to the window, and the row opens it");
		expect(at() == hex(merged) && read_file(worktree / "src" / "base.cpp") == "int base = 1;\n", "the worktree is at the merge, with main's file");
		expect(aFixture.out(worktree, { "rev-list", "--count", "--merges", local + ".." + hex(merged) }) == "1" && aFixture.out(worktree, { "rev-list", "--count", hex(merged) + "..HEAD" }) == "0",
			   "a fast-forward: no commit of its own was made");
		expect(!std::filesystem::exists(clone / ".git" / "hook-ran-post-merge"), "no hook ran");
		expect(host.is_quiescent(), "nothing is left running");
		host.shutdown();

		// Diverged: the author's own commit, and GitHub's branch moved again.
		write_file(worktree / "src" / "mine.cpp", "int mine = 1;\n");
		aFixture.Git(worktree, { "add", "src/mine.cpp" });
		aFixture.Git(worktree, { "commit", "--quiet", "-m", "Mine" });
		const auto mine  = at();
		const auto again = aFixture.agent_commit(branch, "src/again.cpp", "int again;\n");
		const auto later = aFixture.adopt_tracked(worktree, pull_request(131U, branch, again));
		expect(later.Refusal == core::worktree_refusal::head_missing && later.Update, "GitHub's newest commit is missing again, and an update is planned");
		const auto apart = application::update_pull_request_worktree(*aFixture.Author, *later.Update, { });
		expect(apart.Refusal == core::worktree_refusal::diverged && apart.Relation == core::head_relation::diverged && !core::worktree_update_mends(apart.Refusal),
			   "diverged history is refused, and not offered again");
		expect(at() == mine && aFixture.out(worktree, { "status", "--porcelain" }).empty(), "the author's commit stays, nothing merged, reset or left behind");

		// [[BPR-2664]]. A worktree already the pull request's, which GitHub
		// moved ahead of: one press judges it, fetches, fast-forwards and
		// judges it again; the row offers it beside Open; and every refusal
		// is by name with the worktree as it was.
		{
			const auto behindBranch = std::string{ "agent/behind" };
			const auto start        = aFixture.agent_commit(behindBranch, "src/behind.cpp", "int behind = 1;\n");
			const auto bound        = aFixture.Root / "update-clone-pr-132";
			aFixture.Git(clone, { "fetch", "--quiet", "origin", "+refs/heads/" + behindBranch + ":refs/remotes/origin/" + behindBranch });
			aFixture.Git(clone, { "worktree", "add", "--quiet", "-b", behindBranch, bound.string(), "origin/" + behindBranch });
			aFixture.Git(clone, { "branch", "--quiet", "--set-upstream-to=origin/" + behindBranch, behindBranch });
			const auto here  = [&aFixture, &bound] { return aFixture.out(bound, { "rev-parse", "HEAD" }); };
			const auto moved = aFixture.agent_commit(behindBranch, "src/behind.cpp", "int behind = 2;\n");
			expect(here() == hex(start), "the bound worktree is at the pull request's earlier head");
			auto port2 = recorder{ };
			auto host2 = application::author_worktree_host{ make_services(), effects, authorLane, decisions, port2 };
			host2.set_pull_request(pull_request(132U, behindBranch, moved));
			drain();
			host2.update_existing(bound.string());
			expect(port2.Last.Activity == core::worktree_activity::updating, "shown as updating from the press");
			drain();
			expect(port2.Last.Activity == core::worktree_activity::idle && port2.Last.Outcome && port2.Last.Outcome->accepted() && port2.Last.Outcome->Relation == core::head_relation::same,
				   "judged, fetched, fast-forwarded and judged again: " + (port2.Last.Outcome ? std::string{ core::stable_name(port2.Last.Outcome->Refusal) } + " " + port2.Last.Outcome->Message : std::string{ }));
			expect(here() == hex(moved) && port2.Adopted.size() == 1U && aFixture.out(bound, { "rev-list", "--count", hex(moved) + "..HEAD" }) == "0", "the worktree is at GitHub's head by a fast-forward, and its draft is handed back");
			// Already at the head: nothing to do, and it is handed back as it is.
			host2.update_existing(bound.string());
			drain();
			expect(port2.Last.Outcome && port2.Last.Outcome->accepted() && here() == hex(moved), "a worktree at the head needs nothing");
			// Beside Open, once it is behind again.
			host2.set_associated({ { .Draft = port2.Adopted.front(), .Location = bound.string(), .Branch = behindBranch } });
			drain();
			expect(port2.Last.Offer.Open && !port2.Last.Offer.Update, "a bound worktree at the head offers Open alone");
			const auto further = aFixture.agent_commit(behindBranch, "src/behind.cpp", "int behind = 3;\n");
			host2.set_pull_request(pull_request(132U, behindBranch, further));
			host2.set_associated({ { .Draft = port2.Adopted.front(), .Location = bound.string(), .Branch = behindBranch } });
			host2.set_behind(bound.string());
			drain();
			expect(port2.Last.Offer.Open && port2.Last.Offer.Update, "behind its pull request, it offers Fetch and Update beside Open");
			// Uncommitted changes: refused by name, nothing moved, nothing stashed.
			write_file(bound / "src" / "behind.cpp", "int behind = 2; // mine\n");
			host2.update();
			drain();
			expect(port2.Last.Outcome && port2.Last.Outcome->Refusal == core::worktree_refusal::uncommitted_changes && here() == hex(moved)
					   && read_file(bound / "src" / "behind.cpp") == "int behind = 2; // mine\n" && aFixture.out(bound, { "stash", "list" }).empty(),
				   "uncommitted changes are refused by name and kept: " + (port2.Last.Outcome ? std::string{ core::stable_name(port2.Last.Outcome->Refusal) } : std::string{ "no outcome" }));
			aFixture.Git(bound, { "checkout", "--quiet", "--", "src/behind.cpp" });
			host2.update();
			drain();
			expect(here() == hex(further) && port2.Last.Outcome && port2.Last.Outcome->accepted(), "the press beside Open brings the clean worktree up to the pull request");
			host2.set_behind(std::nullopt);
			drain();
			expect(!port2.Last.Offer.Update, "and no update is offered once it is not behind");
			// Diverged: the author's own commit, and GitHub's branch moved again.
			write_file(bound / "src" / "own.cpp", "int own = 1;\n");
			aFixture.Git(bound, { "add", "src/own.cpp" });
			aFixture.Git(bound, { "commit", "--quiet", "-m", "Own" });
			const auto own    = here();
			const auto apart2 = aFixture.agent_commit(behindBranch, "src/behind.cpp", "int behind = 4;\n");
			host2.set_pull_request(pull_request(132U, behindBranch, apart2));
			drain();
			host2.update_existing(bound.string());
			drain();
			expect(port2.Last.Outcome && port2.Last.Outcome->Refusal == core::worktree_refusal::diverged && here() == own && aFixture.out(bound, { "status", "--porcelain" }).empty(),
				   "diverged history is refused by name, with the author's commit as it was: " + (port2.Last.Outcome ? std::string{ core::stable_name(port2.Last.Outcome->Refusal) } : std::string{ "no outcome" }));
			expect(host2.is_quiescent(), "nothing is left running");
			host2.shutdown();
		}
		std::cout << "fetch-and-update:pass\n";
	}

	/// [[BPR-2510]]. The host looks for the pull request's worktree the way
	/// agent setup looks for its clone (the linked clone, then the clone
	/// folders), offers the one found instead of a set-up, and checks a
	/// remembered worktree before offering it again.
	/// Owner, 2026-12-08: "slow to load". The isolated reader's batch gives
	/// each blob as reading it alone does (its bytes, or the same failure: a
	/// tree, a missing object, one past the bound) and a total bound ends it
	/// early, never empty.
	void test_batched_blobs(fixture& aFixture, const std::filesystem::path& aClone)
	{
		const auto oid        = [&](const std::string& aName) { return *core::parse_git_entry_oid(aFixture.out(aClone, { "rev-parse", aName })); };
		const auto repository = application::local_draft_repository{ .Checkout = aClone.string(), .Algorithm = core::git_hash_algorithm::sha1 };
		const auto asked      = std::vector<core::git_entry_oid>{ oid("HEAD:src/search.cpp"), oid("HEAD^{tree}"), *core::parse_git_entry_oid(std::string(40U, 'e')), oid("HEAD:src/search.cpp") };
		auto       alone      = std::vector<application::publication_git_result<std::vector<std::uint8_t>>>{ };
		for (const auto& blob : asked) {
			alone.push_back(aFixture.Reader->read_blob(repository, blob, 1024U, { }));
		}
		// The bytes, or a refusal; a capture tells only a refusal as bounds
		// from any other, and the batch names a missing object for what it is.
		const auto bounds = [](const auto& aRead) { return !aRead && aRead.error().Failure == application::publication_git_failure::bounds; };
		const auto same   = [&bounds](const auto& aLeft, const auto& aRight) {
			return aLeft.has_value() == aRight.has_value() && (aLeft ? *aLeft == *aRight : bounds(aLeft) == bounds(aRight));
		};
		const auto batched = aFixture.Reader->read_blobs(repository, asked, 1024U, 1024U * 1024U, { });
		expect(batched.has_value() && batched->size() == asked.size() && std::ranges::equal(*batched, alone, same), "the reader's batch reads each blob as reading it alone does");
		expect(alone[0] && std::string(alone[0]->begin(), alone[0]->end()) == "int search;\n" && !alone[1] && alone[1].error().Failure == application::publication_git_failure::object_unavailable
				   && !alone[2] && batched && !(*batched)[2] && (*batched)[2].error().Failure == application::publication_git_failure::object_unavailable && alone[3],
			   "a blob is read; a tree and a missing object are refused, the missing one as unavailable in the batch");
		const auto bounded = aFixture.Reader->read_blobs(repository, asked, 4U, 1024U * 1024U, { });
		expect(bounded.has_value() && !(*bounded)[0] && (*bounded)[0].error().Failure == application::publication_git_failure::bounds, "a blob past the bound is refused as bounds");
		const auto early = aFixture.Reader->read_blobs(repository, asked, 1024U, 1U, { });
		expect(early.has_value() && early->size() == 1U && same((*early)[0], alone[0]), "a total bound ends the answer after the blob that passes it");
		std::cout << "batched-blobs:pass\n";
	}

	void test_the_host_finds_and_rechecks(fixture& aFixture, const std::filesystem::path& aProfile, const std::filesystem::path& aGit)
	{
		const auto head        = aFixture.agent_commit("agent/fourth", "src/fourth.cpp", "int fourth;\n");
		const auto pullRequest = pull_request(131U, "agent/fourth", head);
		const auto folder      = aFixture.Root / "discover";
		std::filesystem::create_directories(folder);
		const auto first  = aFixture.clone("discover/alpha");
		const auto linked = aFixture.clone("discover/beta");
		aFixture.Git(linked, { "fetch", "--quiet", "origin", "+refs/heads/agent/fourth:refs/remotes/origin/agent/fourth" });
		const auto worktree = aFixture.Root / "beta-fourth";
		aFixture.Git(linked, { "worktree", "add", "--quiet", "--track", "-b", "agent/fourth", worktree.string(), "refs/remotes/origin/agent/fourth" });

		auto effects    = queue{ };
		auto authorLane = queue{ };
		auto decisions  = queue{ };
		auto port       = recorder{ };
		auto ids        = std::uint64_t{ 700U };
		auto services   = application::author_worktree_services{ };
		services.Store  = [aProfile] { return adapters::sqlite::open_local_draft_store(aProfile); };
		services.Source = aFixture.Source.get();
		services.Reader = [&aFixture, aGit](std::stop_token) -> application::publication_git_result<std::unique_ptr<application::local_draft_git_port>> {
			auto made = adapters::git::make_installed_git_local_draft_reader(
				{ .GitExecutable = aGit, .IsolationRoot = std::filesystem::canonical(aFixture.Root / "host-reader"), .WindowsSystemRoot = tests::git_contract::windows_system_root() });
			if (!made) {
				return std::unexpected{ application::publication_git_error{ .Failure = application::publication_git_failure::unavailable } };
			}
			return std::move(*made);
		};
		services.AuthorGit = aFixture.Author.get();
		services.NewId     = [&ids] { return core::local_draft_id{ std::string(29U, '0') + std::to_string(ids++) }; };
		services.Now       = [] { return std::int64_t{ 3'000 }; };
		auto links         = std::vector<application::repository_link>{ };
		services.Clones    = [&links, &folder]() -> std::optional<application::clone_lookup> {
			auto lookup       = application::clone_lookup{ .Links = links, .Folders = { folder.string() }, .Reads = { } };
			lookup.Reads.Scan = [](const std::span<const std::string> aFolders, std::stop_token aStop) { return adapters::workspace::scan_clone_folders(aFolders, std::move(aStop)); };
			lookup.Reads.Read = [](const std::string& aPath) { return adapters::workspace::read_clone(aPath); };
			return lookup;
		};
		auto       host  = application::author_worktree_host{ std::move(services), effects, authorLane, decisions, port };
		const auto drain = [&] {
			while (!effects.Tasks.empty() || !authorLane.Tasks.empty() || !decisions.Tasks.empty()) {
				for (auto* const lane : { &effects, &authorLane, &decisions }) {
					while (!lane->Tasks.empty()) {
						auto task = std::move(lane->Tasks.front());
						lane->Tasks.pop_front();
						task();
					}
				}
			}
		};

		// The clone folders: both clones name the repository; beta's worktree is on the branch.
		host.set_pull_request(pullRequest);
		expect(port.Last.Discovery && port.Last.Discovery->State == application::worktree_discovery_state::looking, "a pull request read starts the look");
		drain();
		expect(port.Last.Discovery && port.Last.Discovery->State == application::worktree_discovery_state::done && same_folder(port.Last.Discovery->Clone, first)
				   && !port.Last.Discovery->Linked,
			   "the first clone in the folders is the dialog's, found in the clone folders: " + (port.Last.Discovery ? port.Last.Discovery->Clone : std::string{ "none" }));
		expect(port.Last.Discovery->Selection.State == core::worktree_selection_state::found && same_folder(port.Last.Discovery->Selection.Candidates.front().Path, worktree)
				   && same_folder(port.Last.Discovery->Selection.Candidates.front().Clone, linked),
			   "the worktree on the pull request's branch is found in whichever clone has it");
		expect(port.Last.Offer.UseFound && !port.Last.Offer.SetUp && port.Last.Offer.ChooseExisting, "found: Use Found Worktree…, and no Set Up");

		// Linked for agent setup: that clone first.
		links = { application::repository_link{ .Host = "ghe.example.test", .Repository = 0U, .Owner = "acme", .Name = "engine", .Path = linked.string(), .Remote = "origin" } };
		host.look_again();
		drain();
		expect(port.Last.Discovery && same_folder(port.Last.Discovery->Clone, linked) && port.Last.Discovery->Linked, "the clone linked for agent setup comes first, and says so");
		links.front().Path = (aFixture.Root / "absent").string();
		host.look_again();
		drain();
		expect(port.Last.Discovery && same_folder(port.Last.Discovery->Clone, first) && !port.Last.Discovery->Linked, "a link that no longer serves is passed over for the folders'");

		// The dialog's clone: its worktree on the pull request, and no plan for a second.
		host.plan(linked.string(), { });
		drain();
		expect(port.Last.Planning && same_folder(port.Last.Planning->Clone, linked) && !port.Last.Planning->Plan
				   && port.Last.Planning->Existing.State == core::worktree_selection_state::found,
			   "a clone that already has the worktree offers it and plans no set-up");
		host.plan(first.string(), { });
		drain();
		expect(port.Last.Planning && port.Last.Planning->Plan && port.Last.Planning->Existing.State == core::worktree_selection_state::none,
			   "another clone the author names still plans one");

		// Use This Worktree: the found folder is adopted.
		host.choose_existing(worktree.string());
		drain();
		expect(port.Last.Outcome && port.Last.Outcome->accepted() && port.Adopted.size() == 1U, "the found worktree is used: " + std::string{ core::stable_name(port.Last.Outcome->Refusal) });
		const auto draft = port.Adopted.front();
		const auto made  = aFixture.Store->find(draft);
		expect(port.Observed.size() == 1U && port.Observed.front() && made && application::worktree_of(*port.Observed.front()) == made->Worktree
				   && port.Observed.front()->Target && port.Observed.front()->Target->Target == made->Target.Target,
			   "what reading the worktree observed is handed on with its draft, of the draft's worktree and target");
		test_opening_the_adopted_draft(aFixture, aProfile, aGit, draft, *port.Observed.front());
		test_a_pull_requests_worktree_is_followed(aFixture, aProfile, aGit, draft, worktree);

		// Remembered: checked before it is offered again.
		host.set_associated({ application::associated_worktree{ .Draft = draft, .Location = worktree.string(), .Branch = "agent/fourth" } });
		drain();
		expect(port.Last.Associated == std::optional{ draft } && !port.Last.Stale && port.Last.Offer.Open, "a remembered worktree still on its branch is opened");
		aFixture.Git(worktree, { "checkout", "--quiet", "-b", "elsewhere" });
		host.set_associated({ application::associated_worktree{ .Draft = draft, .Location = worktree.string(), .Branch = "agent/fourth" },
							  application::associated_worktree{ .Draft = core::local_draft_id{ std::string(32U, '9') }, .Location = (aFixture.Root / "gone").string(), .Branch = "agent/fourth" } });
		drain();
		expect(!port.Last.Associated && port.Last.Stale && port.Last.Stale->Reason == application::stale_worktree_reason::other_branch && port.Last.Stale->Found == "elsewhere"
				   && !port.Last.Offer.Open,
			   "one on another branch now is not offered, and says what it found");
		expect(port.Last.Discovery && port.Last.Discovery->State == application::worktree_discovery_state::done
				   && port.Last.Discovery->Selection.State == core::worktree_selection_state::found && port.Last.Discovery->Selection.Candidates.front().Basis == core::worktree_match_basis::head_commit,
			   "and the worktree is looked for again: still at the pull request's head, on a branch of its own");
		host.set_associated({ application::associated_worktree{ .Draft = draft, .Location = (aFixture.Root / "gone").string(), .Branch = "agent/fourth" } });
		drain();
		expect(port.Last.Stale && port.Last.Stale->Reason == application::stale_worktree_reason::missing, "a remembered folder that is gone is missing");
		expect(host.is_quiescent(), "nothing is left running");
		host.shutdown();
	}
}

auto main(int argc, char** argv) -> int
try {
	const auto git = tests::workspace_contract::git_from(argc, argv);
	if (!git) {
		std::cout << "author-worktree:skipped (no Git)\n";
		return EXIT_SUCCESS;
	}
	auto scratch = tests::sqlite_contract::scratch_root{ "author-worktree" };
	auto root    = std::filesystem::canonical(scratch.path());
	auto profile = root / "profile";
	expect(adapters::sqlite::create_storage_root_owner_private(profile), "the profile root");
	expect(adapters::sqlite::create_storage_root_owner_private(root / "reader") && adapters::sqlite::create_storage_root_owner_private(root / "host-reader"), "the readers' private roots");
	const auto executable = std::filesystem::canonical(std::filesystem::path{ argv[2] });
	auto       reader     = adapters::git::make_installed_git_local_draft_reader(
		{ .GitExecutable = executable, .IsolationRoot = std::filesystem::canonical(root / "reader"), .WindowsSystemRoot = tests::git_contract::windows_system_root() });
	expect(reader.has_value(), "installed Git local draft reader");

	// "GitHub": a bare repository with main, and the remote agent's clone of it.
	const auto seed = root / "seed";
	std::filesystem::create_directories(seed);
	(*git)(seed, { "init", "--quiet", "-b", "main" });
	(*git)(seed, { "config", "user.name", "Seed" });
	(*git)(seed, { "config", "user.email", "seed@example.invalid" });
	write_file(seed / "src" / "search.cpp", "int search;\n");
	(*git)(seed, { "add", "src/search.cpp" });
	(*git)(seed, { "commit", "--quiet", "-m", "Search" });
	const auto hosted = root / "hosted.git";
	(*git)(root, { "clone", "--quiet", "--bare", seed.string(), hosted.string() });
	const auto agent = root / "agent";
	(*git)(root, { "clone", "--quiet", hosted.string(), agent.string() });
	(*git)(agent, { "config", "user.name", "Remote Agent" });
	(*git)(agent, { "config", "user.email", "agent@example.invalid" });

	auto store = adapters::sqlite::open_local_draft_store(profile);
	expect(store != nullptr, "the local draft store");
	auto f = fixture{ .Git     = *git,
					  .Root    = root,
					  .Hosted  = hosted,
					  .Agent   = agent,
					  .Profile = profile,
					  .Source  = adapters::workspace::make_local_workspace_source(),
					  .Reader  = std::move(*reader),
					  .Store   = std::move(store),
					  .Author  = adapters::git::make_installed_author_git(executable) };
	// The author's clone, made before the agent's branch existed.
	const auto engine      = f.clone("engine");
	const auto head        = f.agent_commit("agent/search-ranking", "src/ranking.cpp", "int rank = 1;\n");
	const auto pullRequest = pull_request(128U, "agent/search-ranking", head);

	test_plan_and_refusals(f, engine, pullRequest);
	test_set_up_and_adopt(f, engine, pullRequest);
	test_moved_heads(f, engine, pullRequest);
	test_a_clone_with_the_branch(f, pullRequest);
	test_the_host(f, profile, executable);
	test_finding_a_worktree(f, pullRequest);
	test_a_fork_from_its_base(f, pullRequest);
	test_the_host_finds_and_rechecks(f, profile, executable);
	test_batched_blobs(f, engine);
	test_fetch_and_update(f, profile, executable);
	std::cout << "author-worktree:pass\n";
	return EXIT_SUCCESS;
} catch (...) {
	return bpr::tests::failing_exit();
}
