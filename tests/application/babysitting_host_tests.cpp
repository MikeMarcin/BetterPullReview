// RFC-BPR-0138 ([[BPR-2552]]). The babysitting host over a manual scheduler
// and recorded provider answers: nothing sent on Babysit, one batched request
// per account per cycle at 60 or 300 seconds, the rate floor, Pause, raises
// told once, titled by its number and title, with metadata only and
// opening their pull request, catch-up after the application was not running,
// the end on a merge and a session that changed while a read ran.
// RFC-BPR-0139 ([[BPR-2555]], [[BPR-2556]]): an act is read for just before
// it is sent, recorded before it is sent and sent once; a lost answer is read
// back and never resent; none is sent paused, stopped, turned off or under
// another account; and its grant ends with it.
// RFC-BPR-0144 ([[BPR-2567]]): Rerun, Merge the base in and Ask again, pressed
// on the status, are each read for, recorded and sent once under a one-shot
// grant of their own; a lost answer is never followed by a second write; a
// pressed merge the status said would dismiss an approval is sent; Check now
// reads at once.
#include "bpr/application/babysitting_host.hpp"
#include "bpr/core/babysat_status.hpp"

#include <algorithm>
#include <cstdlib>
#include <deque>
#include <functional>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;
	using core::babysat_check_conclusion;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	constexpr std::int64_t start = 1'800'000'000;

	class manual_executor final : public application::decision_executor, public application::effect_executor
	{
	public:
		void post(std::function<void()> aTask) override { Tasks.push_back(std::move(aTask)); }
		void drain()
		{
			while (!Tasks.empty()) {
				auto task = std::move(Tasks.front());
				Tasks.pop_front();
				task();
			}
		}
		std::deque<std::function<void()>> Tasks;
	};

	/// Answers each read with the next scripted answer; holds the completion
	/// when the script is empty, as a slow network would.
	class fixture_provider final : public application::babysat_read_port
	{
	public:
		void read_babysat(application::babysat_read_request aRequest, application::babysat_read_completion aCompletion) override
		{
			Requests.push_back(aRequest);
			if (Script.empty()) {
				Held = std::move(aCompletion);
				return;
			}
			auto answer = std::move(Script.front());
			Script.pop_front();
			aCompletion(std::move(answer));
		}
		std::vector<application::babysat_read_request> Requests;
		std::deque<application::babysat_read_answer>   Script;
		application::babysat_read_completion           Held;
	};

	class memory_store final : public application::babysitting_store_port
	{
	public:
		auto store(const core::babysitting_state& aState) -> bool override
		{
			Stored = aState;
			++Writes;
			return true;
		}
		std::optional<core::babysitting_state> Stored;
		std::size_t                            Writes = 0U;
	};

	class one_timer final : public application::babysitting_timer_port
	{
	public:
		void                         schedule(const std::uint32_t aSeconds) override { Armed = aSeconds; }
		void                         cancel() override { Armed.reset(); }
		std::optional<std::uint32_t> Armed;
	};

	class posted final : public application::babysitting_sink_port
	{
	public:
		auto post(const std::string& aTitle, const std::string& aBody) -> bool override
		{
			Posts.emplace_back(aTitle, aBody);
			return true;
		}
		std::vector<std::pair<std::string, std::string>> Posts;
	};

	auto session(const std::uint64_t aGeneration = 3U) -> application::personal_discovery_session
	{
		auto value                       = application::personal_discovery_session{ };
		value.Queue                      = { .Host = "github.com", .Account = "me", .Generation = aGeneration, .ViewerAccount = core::github_account_id{ 42U } };
		value.Context.ApplicationSession = core::application_session_id{ 1U };
		value.Context.Profile            = core::host_profile_id{ 2U };
		value.Context.Host               = core::git_host_id{ 5U };
		value.Context.Account            = core::github_account_id{ 42U };
		value.Context.IdentityGeneration = core::github_identity_generation{ aGeneration };
		return value;
	}

	auto ref(const std::int64_t aNumber, std::string aRepository = "octo/widgets") -> core::pull_request_ref
	{
		return { .Host = "github.com", .Account = "me", .Repository = std::move(aRepository), .Number = aNumber };
	}

	auto check(std::string aName, const babysat_check_conclusion aConclusion, const std::optional<bool> aRequired = true) -> core::babysat_check
	{
		return { .Name = std::move(aName), .Required = aRequired, .Conclusion = aConclusion, .OnBase = std::nullopt };
	}

	auto quiet_read(const babysat_check_conclusion aBuild = babysat_check_conclusion::passed) -> core::babysat_read
	{
		auto read          = core::babysat_read{ };
		read.Head          = "aaaaaaa1111111111111111111111111111111111";
		read.Base          = "main";
		read.HeadPushedAt  = start;
		read.Checks        = { check("build-linux", aBuild), check("lint", babysat_check_conclusion::passed, false) };
		read.Merge         = core::queue_merge_state::blocked;
		read.Decision      = core::queue_review_decision::review_required;
		read.AwaitingReply = 0U;
		return read;
	}

	auto answer(std::vector<std::pair<core::pull_request_ref, core::babysat_read>> aReads, const std::uint32_t aRemaining = 4'000U) -> application::babysat_read_answer
	{
		auto result          = application::babysat_read_answer{ };
		result.RateRemaining = aRemaining;
		result.RateReset     = start + 3'600;
		result.Requests      = 1U;
		for (auto& [key, read] : aReads) {
			result.Results.push_back({ .Ref = key, .Read = std::move(read) });
		}
		return result;
	}

	/// Records each act and answers it with the next scripted answer; holds
	/// the completion when the script is empty.
	class fixture_acts final : public application::babysat_act_port
	{
	public:
		explicit fixture_acts(const memory_store& aStore)
			: Store{ aStore }
		{ }
		void act_babysat(application::babysat_act_request aRequest, application::babysat_act_completion aCompletion) override
		{
			// Recorded before it is sent: the store already holds it.
			RecordedFirst.push_back(Store.Stored && !Store.Stored->PullRequests.empty() && !Store.Stored->PullRequests.front().Memory.Acts.empty());
			Requests.push_back(std::move(aRequest));
			if (Script.empty()) {
				Held = std::move(aCompletion);
				return;
			}
			const auto answer = Script.front();
			Script.pop_front();
			aCompletion(answer);
		}
		const memory_store&                           Store;
		std::vector<application::babysat_act_request> Requests;
		std::vector<bool>                             RecordedFirst;
		std::deque<application::babysat_act_answer>   Script;
		application::babysat_act_completion           Held;
	};

	class fixture_local final : public application::babysat_local_port
	{
	public:
		void                        associated_draft(const core::pull_request_ref&, std::function<void(bool)> aDone) override { aDone(false); }
		void                        local_commits(const core::pull_request_ref&, const std::string&, std::function<void(core::babysat_local_commits)> aCompletion) override { aCompletion(Answer); }
		core::babysat_local_commits Answer = core::babysat_local_commits::none;
	};

	struct rig
	{
		fixture_provider                             Provider;
		memory_store                                 Store;
		manual_executor                              Lane;
		one_timer                                    Timer;
		posted                                       Sink;
		fixture_acts                                 Acts{ Store };
		fixture_local                                Local;
		std::int64_t                                 Now = start;
		std::optional<application::babysitting_host> Host;

		explicit rig(core::babysitting_state aLoaded = { })
		{
			Host.emplace(Provider, Store, Lane, Lane, Timer, Sink, [this] { return Now; }, std::move(aLoaded), nullptr, &Acts, &Local);
		}

		void tick(const std::int64_t aSeconds)
		{
			Now += aSeconds;
			Host->tick();
			Lane.drain();
		}
	};

	void test_babysit_reads_at_once_and_the_cycle_reads_all_together()
	{
		auto test = rig{ };
		test.Host->adopt(session());
		expect(test.Provider.Requests.empty(), "nothing babysat, nothing read");
		expect(!test.Timer.Armed, "and no timer");
		// The owner, 2026-12-08: "Read it immediately." The read is the
		// account's one batched read; it writes nothing to GitHub.
		auto running = quiet_read(babysat_check_conclusion::running);
		test.Provider.Script.push_back(answer({ { ref(1), running } }));
		expect(!test.Host->start(ref(1), true, true, "Fix the cache key"), "Babysit starts");
		test.Lane.drain();
		expect(test.Provider.Requests.size() == 1U, "Babysit reads at once");
		expect((test.Provider.Requests.front().PullRequests == std::vector{ ref(1) }), "the account's babysat pull requests");
		expect(test.Store.Stored && core::babysat(*test.Store.Stored, ref(1)), "the state is written");
		expect(test.Store.Stored->PullRequests.front().Title == "Fix the cache key", "with the title Home shows");
		expect(test.Host->start(ref(2), false, true) == core::babysit_refusal::not_authored, "only my own");

		// A second Babysit while a read is in flight reads again as it answers.
		test.tick(60);
		expect(test.Provider.Requests.size() == 2U && test.Host->statistics().Reads == 2U, "the cycle's read is in flight");
		expect(!test.Host->start(ref(7, "octo/gears"), true, true), "a second, in another repository");
		expect(test.Provider.Requests.size() == 2U, "nothing more while one is in flight");
		expect(static_cast<bool>(test.Provider.Held), "held by the network");
		test.Provider.Script.push_back(answer({ { ref(1), running }, { ref(7, "octo/gears"), quiet_read() } }));
		std::exchange(test.Provider.Held, { })(answer({ { ref(1), running } }));
		test.Lane.drain();
		expect(test.Provider.Requests.size() == 3U, "then reads again at once");
		const auto& second = std::ranges::find(test.Host->state().PullRequests, ref(7, "octo/gears"), &core::babysat_pull_request::Ref)->Memory;
		expect(second.Baseline, "the second's first read is the one that asked about it, not the read in flight");
		expect((test.Provider.Requests.back().PullRequests == std::vector{ ref(7, "octo/gears"), ref(1) }), "naming every babysat pull request of the account, across repositories");
		expect(test.Timer.Armed == 60U, "60 seconds while a check runs");
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read() }, { ref(7, "octo/gears"), quiet_read() } }));
		test.tick(60);
		expect(test.Provider.Requests.size() == 4U, "one batched request per account per cycle");
		expect(test.Timer.Armed == 300U, "300 seconds otherwise");
		expect(test.Sink.Posts.empty(), "the baseline and quiet notes tell nothing");
	}

	void test_workflow_observations_never_start_an_act()
	{
		auto test = rig{ };
		test.Host->adopt(session());
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read() } }));
		static_cast<void>(test.Host->start(ref(1), true, true, "Fix the cache key"));
		test.Lane.drain();
		auto       seen = core::babysat_workflow{ .Ref = ref(1), .Head = quiet_read().Head };
		const auto send = [&](const bool aRunning, const bool aLooking) {
			seen.Running = aRunning;
			static_cast<void>(test.Host->apply({ .Gesture = application::babysitting_gesture::workflow, .Ref = seen.Ref, .Workflow = seen, .Looking = aLooking }));
		};
		send(true, false);
		seen.Response.Stage = core::babysat_response_stage::proposal_ready;
		send(false, true);
		send(false, false);
		expect(test.Sink.Posts.empty(), "looking at completion stays quiet when leaving later");
		send(true, true);
		seen.Response = { .Stage = core::babysat_response_stage::result_ready, .Files = 2U, .Replies = 3U };
		send(false, false);
		send(false, false);
		test.Lane.drain();
		expect(test.Sink.Posts.size() == 1U && test.Sink.Posts.front().second.find("2 files changed and 3 replies drafted") != std::string::npos, "one notification for the decision");
		expect(test.Host->activate() == ref(1) && test.Host->projection().Workflows.front() == seen, "activation reaches the recorded workflow");
		send(true, false);
		seen.Response.Stage = core::babysat_response_stage::published;
		send(false, false);
		test.Host->stop(ref(1));
		send(true, false);
		send(false, false);
		expect(test.Host->projection().Workflows.empty() && test.Sink.Posts.size() == 1U, "publishing and stopping stay quiet");
		expect(test.Provider.Requests.size() == 1U && test.Acts.Requests.empty(), "observation neither asks for another read nor performs an act");
	}

	void test_a_raise_is_told_once_with_metadata_and_opens_its_pull_request()
	{
		auto test = rig{ };
		test.Host->adopt(session());
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read() } }));
		static_cast<void>(test.Host->start(ref(1), true, true, "Fix the cache key"));
		test.Lane.drain();
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read(babysat_check_conclusion::failed) } }));
		test.tick(300);
		expect(test.Sink.Posts.size() == 1U, "a raise is one notification");
		expect(test.Sink.Posts.front().first == "#1 Fix the cache key", "titled by number and title, with no category prefix: " + test.Sink.Posts.front().first);
		expect(test.Sink.Posts.front().second == "build-linux failed \u00B7 octo/widgets", "what happened, then the repository; no source or comment text: " + test.Sink.Posts.front().second);
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read(babysat_check_conclusion::failed) } }));
		test.tick(300);
		expect(test.Sink.Posts.size() == 1U, "the same standing reason does not notify again");
		expect(test.Host->activate() == ref(1), "activating it opens that pull request");
		const auto& pullRequest = test.Host->state().PullRequests.front();
		expect(pullRequest.LastLookedAt == test.Now, "and counts as looking");

		auto comments          = quiet_read(babysat_check_conclusion::failed);
		comments.AwaitingReply = 2U;
		for (int index = 0; index < 6; ++index) {
			comments.Activity.push_back({ .Id = "c" + std::to_string(index), .Login = "alice", .Kind = core::babysat_activity_kind::conversation_comment, .At = test.Now + 10 + index });
		}
		test.Provider.Script.push_back(answer({ { ref(1), comments } }));
		test.tick(300);
		expect(test.Sink.Posts.size() == 2U, "six comments in one round raise once");
		expect(test.Sink.Posts.back().second == "6 comments from alice \u00B7 octo/widgets", "counted, by login, without their text");
	}

	void test_rate_floor_and_pause_stop_every_read()
	{
		auto test = rig{ };
		test.Host->adopt(session());
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read() } }, 499U));
		static_cast<void>(test.Host->start(ref(1), true, true));
		test.Lane.drain();
		expect(test.Host->rate_floor_until() == start + 3'600, "under 500 remaining, reads stop until the reset, and Home can say so");
		test.tick(300);
		expect(test.Provider.Requests.size() == 1U, "none sent under the floor");
		expect(test.Timer.Armed == static_cast<std::uint32_t>(start + 3'600 - test.Now), "it waits for the reset");
		expect(test.Host->statistics().Floored == 1U, "the held cycle is counted");
		expect(!test.Host->start(ref(3), true, true), "Babysit under the floor");
		test.Lane.drain();
		expect(test.Provider.Requests.size() == 1U, "waits for the reset too: reading at once never passes the floor");
		test.Now = start + 3'600;
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read() } }));
		test.Host->tick();
		test.Lane.drain();
		expect(test.Provider.Requests.size() == 2U, "after the reset it reads again");
		expect(!test.Host->rate_floor_until(), "and the row no longer says so");

		test.Host->pause(true);
		test.Lane.drain();
		expect(!test.Timer.Armed, "Pause disarms the cycle");
		test.tick(300);
		expect(test.Provider.Requests.size() == 2U, "Pause babysitting stops every babysat read");
		expect(test.Store.Stored && test.Store.Stored->Paused, "and is kept");
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read() } }));
		test.Host->pause(false);
		test.Lane.drain();
		expect(test.Provider.Requests.size() == 3U, "resuming reads at once");
	}

	void test_catch_up_after_the_application_was_not_running()
	{
		auto before = rig{ };
		before.Host->adopt(session());
		before.Provider.Script.push_back(answer({ { ref(1), quiet_read() } }));
		static_cast<void>(before.Host->start(ref(1), true, true));
		before.Lane.drain();
		before.Host->shutdown();
		before.Lane.drain();
		const auto saved = *before.Store.Stored;

		auto after         = rig{ saved };
		after.Now          = before.Now + 7'200;
		auto read          = quiet_read(babysat_check_conclusion::failed);
		read.AwaitingReply = 1U;
		read.Activity      = { { .Id = "r1", .Login = "alice", .Kind = core::babysat_activity_kind::review, .At = before.Now + 3'600 } };
		after.Provider.Script.push_back(answer({ { ref(1), read } }));
		after.Host->adopt(session());
		after.Lane.drain();
		expect(after.Provider.Requests.size() == 1U, "the first read after a start");
		expect(after.Sink.Posts.size() == 2U, "raises the failure and the review once each");
		const auto& log = after.Host->state().PullRequests.front().Log;
		expect(std::ranges::any_of(log, [](const core::babysat_log_entry& aEntry) { return aEntry.Text == "Not watched for 2 h 0 min"; }), "the log says how long nothing was watched");
	}

	void test_merge_ends_once_and_the_log_is_kept()
	{
		auto test = rig{ };
		test.Host->adopt(session());
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read() } }));
		static_cast<void>(test.Host->start(ref(1), true, true));
		test.Lane.drain();
		auto merged  = quiet_read();
		merged.State = core::babysat_pull_request_state::merged;
		test.Provider.Script.push_back(answer({ { ref(1), merged } }));
		test.tick(300);
		expect(!core::babysat(test.Host->state(), ref(1)), "a merged pull request stops being babysat");
		expect(test.Sink.Posts.size() == 1U && test.Sink.Posts.front().second == "Merged; babysitting ended \u00B7 octo/widgets", "a merge is said once");
		expect(!test.Timer.Armed, "nothing is left to read");
		test.tick(300);
		expect(test.Provider.Requests.size() == 2U, "and nothing is read");
		expect(!test.Host->state().PullRequests.empty() && !test.Host->state().PullRequests.front().Log.empty(), "its log stays readable");
	}

	// The owner, 2026-12-17: "I should be able to remove something from
	// babysitting once it's merged." Remove from Babysitting takes the ended
	// pull request and its log off the profile, the store is written, and a
	// profile started from that store holds none of it.
	void test_remove_a_merged_pull_request_and_it_stays_removed()
	{
		auto test = rig{ };
		test.Host->adopt(session());
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read() } }));
		static_cast<void>(test.Host->start(ref(1), true, true, "Fix the cache key"));
		test.Lane.drain();
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read() }, { ref(2), quiet_read() } }));
		static_cast<void>(test.Host->start(ref(2), true, true, "Keep me"));
		test.Lane.drain();
		expect(core::babysat_count(test.Host->state()) == 2U && test.Provider.Script.empty(), "both are babysat and read");
		auto merged  = quiet_read();
		merged.State = core::babysat_pull_request_state::merged;
		test.Provider.Script.push_back(answer({ { ref(1), merged }, { ref(2), quiet_read() } }));
		test.tick(300);
		expect(!core::babysat(test.Host->state(), ref(1)) && core::babysitting_removable(test.Host->state(), ref(1)), "the merge ends it and leaves it removable");
		expect(!core::babysitting_removable(test.Host->state(), ref(2)), "the one still babysat is not removable");

		test.Host->remove(ref(2));
		expect(core::babysat(test.Host->state(), ref(2)), "removing a babysat pull request does nothing");
		const auto writes  = test.Store.Writes;
		const auto removed = test.Host->apply({ .Gesture = application::babysitting_gesture::remove, .Ref = ref(1) });
		expect(!removed, "Remove from Babysitting is a window gesture");
		test.Lane.drain();
		const auto held = [](const core::babysitting_state& aState, const core::pull_request_ref& aRef) {
			return std::ranges::any_of(aState.PullRequests, [&aRef](const core::babysat_pull_request& aPullRequest) { return aPullRequest.Ref == aRef; });
		};
		expect(!held(test.Host->state(), ref(1)) && !held(test.Host->projection().State, ref(1)), "the merged pull request and its log leave the profile");
		expect(test.Store.Writes > writes && test.Store.Stored && !held(*test.Store.Stored, ref(1)) && held(*test.Store.Stored, ref(2)), "the store is written without it");

		auto restarted = rig{ *test.Store.Stored };
		restarted.Host->adopt(session());
		restarted.Provider.Script.push_back(answer({ { ref(2), quiet_read() } }));
		restarted.Lane.drain();
		expect(!held(restarted.Host->state(), ref(1)) && core::babysat(restarted.Host->state(), ref(2)), "after a restart it is still gone");
		expect(std::ranges::none_of(restarted.Provider.Requests, [](const application::babysat_read_request& aRequest) { return std::ranges::contains(aRequest.PullRequests, ref(1)); }),
			   "and is never read again");
	}

	void test_lost_access_and_a_failed_read()
	{
		auto test = rig{ };
		test.Host->adopt(session());
		auto failed    = application::babysat_read_answer{ };
		failed.Failure = core::babysat_read_failure::unreachable;
		test.Provider.Script.push_back(failed);
		static_cast<void>(test.Host->start(ref(1), true, true));
		test.Lane.drain();
		expect(test.Host->statistics().Failed == 1U, "a failed read is counted");
		expect(test.Timer.Armed > 60U, "and backs off");
		auto gone = application::babysat_read_answer{ };
		gone.Results.push_back({ .Ref = ref(1), .Read = std::nullopt, .Failure = core::babysat_read_failure::no_access });
		test.Provider.Script.push_back(gone);
		test.tick(*test.Timer.Armed);
		expect(!core::babysat(test.Host->state(), ref(1)), "lost access ends babysitting");
	}

	void test_a_read_from_an_earlier_session_is_refused()
	{
		auto test = rig{ };
		test.Host->adopt(session());
		static_cast<void>(test.Host->start(ref(1), true, true));
		test.Lane.drain();
		expect(static_cast<bool>(test.Provider.Held), "the read is in flight");
		auto held = std::move(test.Provider.Held);
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read() } }));
		test.Host->adopt(session(4U));
		test.Lane.drain();
		held(answer({ { ref(1), quiet_read(babysat_check_conclusion::failed) } }));
		test.Lane.drain();
		expect(test.Host->statistics().Stale == 1U, "the earlier session's answer is refused");
		expect(test.Sink.Posts.empty(), "and tells nothing");
		test.Host->adopt(std::nullopt);
		test.tick(300);
		expect(test.Provider.Requests.size() == 2U, "signed out, nothing is read");
		expect(core::babysat(test.Host->state(), ref(1)), "and babysitting is kept");
	}

	// --- RFC-BPR-0139 -------------------------------------------------------

	auto failing_read() -> core::babysat_read
	{
		auto read                 = quiet_read(babysat_check_conclusion::failed);
		read.Checks.front().Rerun = "4242";
		read.MayRerun             = true;
		read.BaseHead             = "bbbbbbb1111111111111111111111111111111111";
		read.DismissesApprovals   = false;
		return read;
	}

	auto behind_read(std::string aBaseHead = "bbbbbbb1111111111111111111111111111111111") -> core::babysat_read
	{
		auto read               = quiet_read();
		read.Merge              = core::queue_merge_state::behind;
		read.Decision           = core::queue_review_decision::approved;
		read.BaseHead           = std::move(aBaseHead);
		read.MayRerun           = true;
		read.DismissesApprovals = false;
		return read;
	}

	auto acts_of(const application::babysitting_host& aHost) -> const std::vector<core::babysat_act_record>&
	{
		return aHost.state().PullRequests.front().Memory.Acts;
	}

	/// Babysitting ref(1) with its baseline read taken.
	auto babysitting(rig& aTest, const core::babysat_options& aOptions) -> void
	{
		aTest.Host->adopt(session());
		aTest.Provider.Script.push_back(answer({ { ref(1), quiet_read() } }));
		static_cast<void>(aTest.Host->start(ref(1), true, true, "Fix the cache key"));
		aTest.Lane.drain();
		aTest.Host->set_options(ref(1), aOptions);
		aTest.Lane.drain();
	}

	void test_a_rerun_is_read_for_recorded_and_sent_once()
	{
		auto test    = rig{ };
		auto options = core::babysat_options{ };
		expect(test.Host->grant(ref(1), core::babysat_act_kind::rerun_check) == nullptr, "nothing babysat, no grant");
		options.Rerun = core::babysat_rerun::any_failed;
		babysitting(test, options);
		const auto grant = test.Host->grant(ref(1), core::babysat_act_kind::rerun_check);
		expect(application::babysitting_grant_permits(grant, ref(1), core::babysat_act_kind::rerun_check), "turning Rerun checks on gives its grant");
		expect(!application::babysitting_grant_permits(grant, ref(1), core::babysat_act_kind::merge_base), "for that act only");
		expect(test.Host->grant(ref(1), core::babysat_act_kind::merge_base) == nullptr, "Merge the base in, off, holds none");

		// The cycle's read finds build-linux failed; the read just before the
		// rerun confirms it.
		test.Provider.Script.push_back(answer({ { ref(1), failing_read() } }));
		test.Provider.Script.push_back(answer({ { ref(1), failing_read() } }));
		test.Acts.Script.push_back({ .Kind = application::babysat_act_answer_kind::done, .HttpStatus = 201U });
		test.tick(60);
		expect(test.Provider.Requests.size() == 3U, "GitHub is read immediately before the act");
		expect(test.Acts.Requests.size() == 1U && test.Acts.Requests.front().Act.Kind == core::babysat_act_kind::rerun_check && test.Acts.Requests.front().Act.Rerun == "4242",
			   "one rerun of that check's failed jobs is sent");
		expect(test.Acts.RecordedFirst == std::vector{ true }, "recorded and written before it is sent");
		expect(acts_of(*test.Host).size() == 1U && acts_of(*test.Host).front().Outcome == core::babysat_act_outcome::sent, "the act is remembered as sent");
		expect(test.Host->statistics().ActsSent == 1U && test.Sink.Posts.empty(), "and nothing is raised while it reruns");

		// The rerun fails again: never rerun a second time, raised.
		test.Provider.Script.push_back(answer({ { ref(1), failing_read() } }));
		test.tick(60);
		expect(test.Acts.Requests.size() == 1U, "once per check per commit");
		expect(test.Host->quiescent(), "nothing left in flight");

		// Turning it off ends the grant for every holder.
		options.Rerun = core::babysat_rerun::never;
		test.Host->set_options(ref(1), options);
		expect(!application::babysitting_grant_permits(grant, ref(1), core::babysat_act_kind::rerun_check), "turning it off ends the grant");
	}

	void test_a_lost_answer_is_read_back_and_never_resent()
	{
		auto test         = rig{ };
		auto options      = core::babysat_options{ };
		options.MergeBase = true;
		babysitting(test, options);
		test.Provider.Script.push_back(answer({ { ref(1), behind_read() } }));
		test.Provider.Script.push_back(answer({ { ref(1), behind_read() } }));
		test.Provider.Script.push_back(answer({ { ref(1), behind_read() } }));
		test.Acts.Script.push_back({ .Kind = application::babysat_act_answer_kind::lost });
		test.tick(60);
		expect(test.Acts.Requests.size() == 1U && test.Acts.Requests.front().Act.Kind == core::babysat_act_kind::merge_base
				   && test.Acts.Requests.front().Act.Head == quiet_read().Head && test.Acts.Requests.front().Act.BaseHead == behind_read().BaseHead,
			   "one merge of the base naming the head it expects");
		expect(test.Provider.Requests.size() == 4U, "a lost answer is followed by a read-back");
		expect(acts_of(*test.Host).front().Outcome == core::babysat_act_outcome::lost, "remembered as unknown");
		test.Provider.Script.push_back(answer({ { ref(1), behind_read() } }));
		test.tick(60);
		expect(test.Acts.Requests.size() == 1U, "and never sent again");
	}

	void test_no_act_when_paused_stopped_or_under_another_account()
	{
		{
			auto test     = rig{ };
			auto options  = core::babysat_options{ };
			options.Rerun = core::babysat_rerun::any_failed;
			babysitting(test, options);
			test.Host->pause(true);
			test.Provider.Script.push_back(answer({ { ref(1), failing_read() } }));
			test.tick(300);
			expect(test.Acts.Requests.empty(), "paused, nothing is sent");
		}
		{
			// Paused between the read before and the send: nothing is sent.
			auto test     = rig{ };
			auto options  = core::babysat_options{ };
			options.Rerun = core::babysat_rerun::any_failed;
			babysitting(test, options);
			test.Provider.Script.push_back(answer({ { ref(1), failing_read() } }));
			test.tick(60);
			expect(static_cast<bool>(test.Provider.Held), "the read before the act is in flight");
			test.Host->pause(true);
			std::exchange(test.Provider.Held, { })(answer({ { ref(1), failing_read() } }));
			test.Lane.drain();
			expect(test.Acts.Requests.empty(), "paused while it was read for, nothing is sent");
		}
		{
			auto test     = rig{ };
			auto options  = core::babysat_options{ };
			options.Rerun = core::babysat_rerun::any_failed;
			babysitting(test, options);
			const auto grant = test.Host->grant(ref(1), core::babysat_act_kind::rerun_check);
			test.Host->stop(ref(1));
			expect(!application::babysitting_grant_permits(grant, ref(1), core::babysat_act_kind::rerun_check), "stopping ends the grant");
		}
		{
			auto test     = rig{ };
			auto options  = core::babysat_options{ };
			options.Rerun = core::babysat_rerun::any_failed;
			babysitting(test, options);
			const auto grant    = test.Host->grant(ref(1), core::babysat_act_kind::rerun_check);
			auto       other    = session(4U);
			other.Queue.Account = "someone-else";
			test.Host->adopt(other);
			test.Lane.drain();
			expect(!application::babysitting_grant_permits(grant, ref(1), core::babysat_act_kind::rerun_check), "another account ends the grant");
			expect(test.Host->state().PullRequests.front().Options.Rerun == core::babysat_rerun::never, "and turns the act off");
			test.Host->adopt(session(5U));
			test.Provider.Script.push_back(answer({ { ref(1), failing_read() } }));
			test.tick(300);
			expect(test.Acts.Requests.empty(), "signed back in, it stays off until turned on again");
		}
	}

	void test_grants_after_sign_out()
	{
		auto test         = rig{ };
		auto options      = core::babysat_options{ };
		options.Rerun     = core::babysat_rerun::any_failed;
		options.MergeBase = true;
		babysitting(test, options);
		test.Host->adopt(std::nullopt);
		test.Host->adopt(session(3U));
		test.Lane.drain();
		expect(test.Host->grant(ref(1), core::babysat_act_kind::rerun_check) != nullptr, "signing straight back in keeps permission");
		test.Host->adopt(std::nullopt);
		auto other                = session(4U);
		other.Queue.Account       = "someone-else";
		other.Queue.ViewerAccount = core::github_account_id{ 79U };
		other.Context.Account     = core::github_account_id{ 79U };
		test.Host->adopt(other);
		test.Lane.drain();
		const auto& saved = test.Host->state().PullRequests.front().Options;
		expect(!saved.MergeBase && saved.Rerun == core::babysat_rerun::never, "a different account retires both saved permissions");
		test.Host->adopt(std::nullopt);
		test.Provider.Script.push_back(answer({ { ref(1), failing_read() } }));
		test.Host->adopt(session(5U));
		test.Lane.drain();
		expect(test.Host->grant(ref(1), core::babysat_act_kind::rerun_check) == nullptr && test.Acts.Requests.empty(), "returning after a switch issues no new grant or action");
	}

	void test_merges_are_limited_per_base_head_and_per_day()
	{
		auto test         = rig{ };
		auto options      = core::babysat_options{ };
		options.MergeBase = true;
		babysitting(test, options);
		auto       base   = 0;
		const auto headOf = [](const int aN) { return std::string(40U, static_cast<char>('a' + (aN % 6))) + std::to_string(aN); };
		for (; base < 8; ++base) {
			auto read = behind_read(headOf(base));
			read.Head = "c" + std::to_string(base);
			test.Provider.Script.push_back(answer({ { ref(1), read } }));
			test.Provider.Script.push_back(answer({ { ref(1), read } }));
			test.Acts.Script.push_back({ .Kind = application::babysat_act_answer_kind::done, .HttpStatus = 202U });
			test.tick(300);
			// The same base head again: not merged twice.
			test.Provider.Script.push_back(answer({ { ref(1), read } }));
			test.tick(300);
		}
		expect(test.Acts.Requests.size() == core::maximum_babysat_merges, "at most 6 merges in 24 hours");
		expect(std::ranges::any_of(test.Sink.Posts, [](const auto& aPost) { return aPost.second.find("6 times in 24 hours") != std::string::npos; }), "the limit is raised");
	}

	void test_a_declined_act_raises_why()
	{
		auto test         = rig{ };
		auto options      = core::babysat_options{ };
		options.MergeBase = true;
		babysitting(test, options);
		test.Local.Answer = core::babysat_local_commits::unpushed;
		test.Provider.Script.push_back(answer({ { ref(1), behind_read() } }));
		test.Provider.Script.push_back(answer({ { ref(1), behind_read() } }));
		test.tick(60);
		expect(test.Acts.Requests.empty() && test.Host->statistics().ActsDeclined == 1U, "a local draft's unpushed commits decline the merge");
		expect(std::ranges::any_of(test.Sink.Posts, [](const auto& aPost) { return aPost.second.find("not pushed") != std::string::npos; }), "and what it would have prevented is raised, saying why");
	}
	/// RFC-BPR-0140 ([[BPR-2559]]). A reviewed pull request: the setting
	/// babysits it on my review, its new head is due an update, the decided
	/// update asks for a Seen and is written, and Show as new names the Seen
	/// to restore. Nothing is sent to GitHub but the read.
	void test_a_reviewed_pull_request_decides_its_update()
	{
		auto test = rig{ };
		test.Host->adopt(session());
		test.Host->reviewed(ref(3), "Tidy the parser");
		test.Lane.drain();
		expect(!core::babysat(test.Host->state(), ref(3)), "with the setting off, my review babysits nothing");
		test.Host->set_babysit_reviewed(true);
		test.Lane.drain();
		expect(test.Store.Stored && test.Store.Stored->BabysitReviewed, "the setting is written");
		test.Provider.Script.push_back(answer({ { ref(3), quiet_read() } }));
		test.Host->reviewed(ref(3), "Tidy the parser");
		test.Lane.drain();
		expect(core::babysat(test.Host->state(), ref(3)) && test.Host->state().PullRequests.front().Role == core::babysat_role::reviewed, "with it on, my review babysits it as reviewed");
		expect(test.Host->updates_due() == std::vector{ ref(3) }, "the head read is due its update");

		auto item                      = core::queue_item{ };
		item.Ref                       = ref(3);
		item.Bucket                    = core::attention_bucket::changed_since_my_review;
		item.Facts.MyReview.Verdict    = core::my_review_verdict::approved;
		item.Facts.MyReview.NewCommits = true;
		item.Facts.Waiting.Head        = quiet_read().Head;
		auto uninteresting             = core::update_classification{ };
		uninteresting.Changed          = 2U;
		const auto writes              = test.Store.Writes;
		expect(test.Host->decide_update(item, uninteresting, { .Returning = "bbbbbbb", .Commits = 1U, .OnlyMergedBase = true }), "every file uninteresting: the head is to be marked Seen");
		test.Lane.drain();
		expect(test.Store.Writes > writes && test.Store.Stored->PullRequests.front().Memory.Update.has_value(), "the update is written");
		expect(test.Host->updates_due().empty(), "and is no longer due");
		expect(test.Host->show_as_new(ref(3)) == std::optional<std::string>{ "" }, "Show as new names the Seen to restore");
		expect(!test.Host->show_as_new(ref(3)), "once");
		expect(test.Acts.Requests.empty(), "nothing is sent to GitHub");
		expect(test.Sink.Posts.empty(), "and nothing is told");
	}

	// --- RFC-BPR-0144: pressed writes -----------------------------------------

	/// The status the window would show for ref(1), from the host's projection.
	auto status_of(const application::babysitting_host& aHost, const std::int64_t aNow) -> core::babysat_status
	{
		const auto projection = aHost.projection();
		const auto found      = std::ranges::find(projection.Reads, ref(1), &application::babysat_last_read::Ref);
		const auto read       = found == projection.Reads.end() ? std::optional<core::babysat_read>{ } : std::optional{ found->Read };
		return core::babysat_status_of(projection.State.PullRequests.front(), read, { }, { }, std::nullopt, aNow);
	}

	auto newest_log(const application::babysitting_host& aHost) -> std::string
	{
		return aHost.state().PullRequests.front().Log.back().Text;
	}

	void test_a_pressed_rerun_is_read_for_recorded_and_sent_once_under_its_own_grant()
	{
		auto test = rig{ };
		babysitting(test, { });
		auto timedOut                      = failing_read();
		timedOut.Checks.front().Conclusion = babysat_check_conclusion::did_not_finish;
		test.Provider.Script.push_back(answer({ { ref(1), timedOut } }));
		test.tick(60);
		const auto shown = status_of(*test.Host, test.Now);
		expect(shown.Button == core::babysat_button::rerun && shown.Act && shown.Act->Pressed, "the status offers Rerun from the host's last read");
		expect(test.Acts.Requests.empty() && test.Host->grant(ref(1), core::babysat_act_kind::rerun_check) == nullptr, "babysitting reruns nothing by itself with Rerun checks off");

		// The press: a fresh read, then one write recorded before it is sent.
		test.Provider.Script.push_back(answer({ { ref(1), timedOut } }));
		const auto reads = test.Provider.Requests.size();
		expect(test.Host->press(ref(1), *shown.Act), "the press is taken");
		expect(test.Host->projection().Pressing == std::optional{ ref(1) }, "the window sees the press under way");
		test.Lane.drain();
		expect(test.Provider.Requests.size() == reads + 1U && test.Provider.Requests[reads].PullRequests == std::vector{ ref(1) }, "AC03: GitHub is read just before the write");
		expect(test.Acts.Requests.size() == 1U && test.Acts.Requests.front().Act == *shown.Act, "AC03: one rerun is sent");
		expect(test.Acts.RecordedFirst == std::vector{ true }, "recorded and written before it is sent");
		expect(!test.Host->press(ref(1), *shown.Act), "a second press while the first is on its way is not taken");
		test.Provider.Script.push_back(answer({ { ref(1), timedOut } }));
		test.Acts.Held({ .Kind = application::babysat_act_answer_kind::done, .HttpStatus = 201U });
		test.Lane.drain();
		expect(test.Host->statistics().PressesSent == 1U && test.Acts.Requests.size() == 1U, "sent once");
		expect(!test.Host->projection().Pressing, "the press is over");
		expect(std::ranges::any_of(test.Host->state().PullRequests.front().Log, [](const core::babysat_log_entry& aEntry) { return aEntry.Text == "You pressed Rerun: build-linux"; }),
			   "the log says I pressed it");
		expect(test.Provider.Requests.size() == reads + 2U, "and the status follows what GitHub says next");
	}

	void test_a_pressed_write_after_a_lost_answer_is_never_sent_again()
	{
		auto test = rig{ };
		babysitting(test, { });
		auto waiting             = quiet_read();
		waiting.AwaitedReviewers = { "bob" };
		test.Provider.Script.push_back(answer({ { ref(1), waiting } }));
		test.tick(4 * 24 * 60 * 60);
		const auto shown = status_of(*test.Host, test.Now);
		expect(shown.Button == core::babysat_button::ask_again && shown.Act && shown.Act->Reviewers == std::vector<std::string>{ "bob" }, "Still waiting offers Ask again");
		auto       fresh            = answer({ { ref(1), waiting } });
		const auto user             = application::babysat_reviewer_identity{ .Login = "bob", .PullRequestNode = "PR_1", .UserNode = "U_bob" };
		fresh.Results.front().Users = { { .Login = "other", .PullRequestNode = "PR_1", .UserNode = "U_other" }, user };
		test.Provider.Script.push_back(std::move(fresh));
		test.Provider.Script.push_back(answer({ { ref(1), waiting } }));
		test.Acts.Script.push_back({ .Kind = application::babysat_act_answer_kind::lost });
		expect(test.Host->press(ref(1), *shown.Act), "Ask again is pressed");
		test.Lane.drain();
		expect(test.Acts.Requests.size() == 1U && test.Acts.Requests.front().Act.Kind == core::babysat_act_kind::ask_again, "AC03: one request of bob's review is sent");
		expect(test.Acts.Requests.front().Reviewer == user, "Ask again carries just the named user's identity from the fresh read");
		expect(acts_of(*test.Host).back().Outcome == core::babysat_act_outcome::lost, "its answer was lost");
		test.Provider.Script.push_back(answer({ { ref(1), waiting } }));
		expect(test.Host->press(ref(1), *shown.Act), "pressed again");
		test.Lane.drain();
		expect(test.Acts.Requests.size() == 1U, "AC03: never sent twice after a lost answer");
		expect(newest_log(*test.Host) == "Ask again: bob not sent: it was done once already", "and the log says why");
	}

	void test_a_pressed_merge_that_dismisses_an_approval_is_sent()
	{
		auto test = rig{ };
		babysitting(test, { });
		auto behind               = behind_read();
		behind.DismissesApprovals = true;
		behind.Activity           = { { .Id = "r1", .Login = "alice", .Kind = core::babysat_activity_kind::approval, .Mine = false, .Bot = false, .At = start } };
		test.Provider.Script.push_back(answer({ { ref(1), behind } }));
		test.tick(60);
		const auto shown = status_of(*test.Host, test.Now);
		expect(shown.Button == core::babysat_button::merge_base && shown.Will.ends_with("alice's approval will be dismissed."), "the status says the approval will be dismissed");
		test.Provider.Script.push_back(answer({ { ref(1), behind } }));
		test.Provider.Script.push_back(answer({ { ref(1), behind } }));
		test.Acts.Script.push_back({ .Kind = application::babysat_act_answer_kind::done, .HttpStatus = 202U });
		expect(test.Host->press(ref(1), *shown.Act), "Merge the base in is pressed");
		test.Lane.drain();
		expect(test.Acts.Requests.size() == 1U && test.Acts.Requests.front().Act.Kind == core::babysat_act_kind::merge_base && test.Acts.Requests.front().Act.BaseHead == behind.BaseHead,
			   "AC03: the pressed merge is sent though an approval will be dismissed");
		expect(test.Host->grant(ref(1), core::babysat_act_kind::merge_base) == nullptr, "with no babysitting grant: the press was the grant");
	}

	void test_a_press_is_refused_where_it_has_no_standing()
	{
		auto test = rig{ };
		babysitting(test, { });
		const auto act = core::babysat_act{ .Kind = core::babysat_act_kind::rerun_check, .Head = quiet_read().Head, .Check = "build-linux", .Rerun = "4242", .Pressed = true };
		auto       own = act;
		own.Pressed    = false;
		expect(!test.Host->press(ref(1), own), "an act that was not pressed is not taken as one");
		expect(!test.Host->press(ref(2), act), "a pull request that is not babysat");
		// The read just before shows the check passed: nothing is sent.
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read() } }));
		expect(test.Host->press(ref(1), act), "taken");
		test.Lane.drain();
		expect(test.Acts.Requests.empty() && newest_log(*test.Host) == "Rerun: build-linux not sent: it changed just before", "a press whose facts changed sends nothing and says why");
		// A failed read sends nothing.
		auto failed    = answer({ });
		failed.Failure = core::babysat_read_failure::unreachable;
		test.Provider.Script.push_back(failed);
		expect(test.Host->press(ref(1), act), "taken");
		test.Lane.drain();
		expect(test.Acts.Requests.empty() && newest_log(*test.Host) == "Rerun: build-linux not sent: GitHub could not be reached", "GitHub could not be read: not sent");
		test.Host->adopt(std::nullopt);
		expect(!test.Host->press(ref(1), act), "signed out: not taken");
	}

	void test_check_now_reads_at_once()
	{
		auto test = rig{ };
		babysitting(test, { });
		const auto reads = test.Provider.Requests.size();
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read() } }));
		expect(!test.Host->apply({ .Gesture = application::babysitting_gesture::check_now }), "Check now is taken");
		test.Lane.drain();
		expect(test.Provider.Requests.size() == reads + 1U, "AC01: Check now reads the pull request at once");
		expect(test.Timer.Armed.has_value(), "and the cycle goes on");
	}
} // namespace

auto main() -> int
{
	test_babysit_reads_at_once_and_the_cycle_reads_all_together();
	test_workflow_observations_never_start_an_act();
	test_a_raise_is_told_once_with_metadata_and_opens_its_pull_request();
	test_rate_floor_and_pause_stop_every_read();
	test_catch_up_after_the_application_was_not_running();
	test_merge_ends_once_and_the_log_is_kept();
	test_remove_a_merged_pull_request_and_it_stays_removed();
	test_lost_access_and_a_failed_read();
	test_a_read_from_an_earlier_session_is_refused();
	test_a_rerun_is_read_for_recorded_and_sent_once();
	test_a_lost_answer_is_read_back_and_never_resent();
	test_no_act_when_paused_stopped_or_under_another_account();
	test_grants_after_sign_out();
	test_merges_are_limited_per_base_head_and_per_day();
	test_a_declined_act_raises_why();
	test_a_reviewed_pull_request_decides_its_update();
	test_a_pressed_rerun_is_read_for_recorded_and_sent_once_under_its_own_grant();
	test_a_pressed_write_after_a_lost_answer_is_never_sent_again();
	test_a_pressed_merge_that_dismisses_an_approval_is_sent();
	test_a_press_is_refused_where_it_has_no_standing();
	test_check_now_reads_at_once();
	return EXIT_SUCCESS;
}
