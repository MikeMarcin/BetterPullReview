// RFC-BPR-0138 ([[BPR-2552]]). The babysitting host over a manual scheduler
// and recorded provider answers: nothing sent on Babysit, one batched request
// per account per cycle at 60 or 300 seconds, the rate floor, Pause, raises
// told once in the Babysat pull requests category with metadata only and
// opening their pull request, catch-up after the application was not running,
// the end on a merge and a session that changed while a read ran.
#include "bpr/application/babysitting_host.hpp"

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

	struct rig
	{
		fixture_provider                             Provider;
		memory_store                                 Store;
		manual_executor                              Lane;
		one_timer                                    Timer;
		posted                                       Sink;
		std::int64_t                                 Now = start;
		std::optional<application::babysitting_host> Host;

		explicit rig(core::babysitting_state aLoaded = { })
		{
			Host.emplace(Provider, Store, Lane, Lane, Timer, Sink, [this] { return Now; }, std::move(aLoaded));
		}

		void tick(const std::int64_t aSeconds)
		{
			Now += aSeconds;
			Host->tick();
			Lane.drain();
		}
	};

	void test_babysit_sends_nothing_and_the_cycle_reads_all_at_once()
	{
		auto test = rig{ };
		test.Host->adopt(session());
		expect(test.Provider.Requests.empty(), "nothing babysat, nothing read");
		expect(!test.Timer.Armed, "and no timer");
		expect(!test.Host->start(ref(1), true, true), "Babysit starts");
		expect(!test.Host->start(ref(7, "octo/gears"), true, true), "a second, in another repository");
		test.Lane.drain();
		expect(test.Provider.Requests.empty(), "starting sends nothing to GitHub");
		expect(test.Timer.Armed == core::babysat_active_cycle_seconds, "the next cycle reads it");
		expect(test.Store.Stored && core::babysat(*test.Store.Stored, ref(1)), "the state is written");
		expect(test.Host->start(ref(2), false, true) == core::babysit_refusal::not_authored, "only my own");

		auto running = quiet_read(babysat_check_conclusion::running);
		test.Provider.Script.push_back(answer({ { ref(1), running }, { ref(7, "octo/gears"), quiet_read() } }));
		test.tick(60);
		expect(test.Provider.Requests.size() == 1U, "one batched request per account per cycle");
		expect((test.Provider.Requests.front().PullRequests == std::vector{ ref(7, "octo/gears"), ref(1) }), "naming every babysat pull request of the account, across repositories");
		expect(test.Timer.Armed == 60U, "60 seconds while a check runs");
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read() }, { ref(7, "octo/gears"), quiet_read() } }));
		test.tick(60);
		expect(test.Provider.Requests.size() == 2U, "one more request");
		expect(test.Timer.Armed == 300U, "300 seconds otherwise");
		expect(test.Sink.Posts.empty(), "the baseline and quiet notes tell nothing");
	}

	void test_a_raise_is_told_once_with_metadata_and_opens_its_pull_request()
	{
		auto test = rig{ };
		test.Host->adopt(session());
		static_cast<void>(test.Host->start(ref(1), true, true));
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read() } }));
		test.tick(60);
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read(babysat_check_conclusion::failed) } }));
		test.tick(300);
		expect(test.Sink.Posts.size() == 1U, "a raise is one notification");
		expect(test.Sink.Posts.front().first == "Babysat pull requests: octo/widgets #1", "in its own category, naming repository and number only");
		expect(test.Sink.Posts.front().second == "Failing: build-linux", "its words are the decision's: a check name, no source or comment text");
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
		expect(test.Sink.Posts.back().second == "Returned: 6 comments from alice", "counted, by login, without their text");
	}

	void test_rate_floor_and_pause_stop_every_read()
	{
		auto test = rig{ };
		test.Host->adopt(session());
		static_cast<void>(test.Host->start(ref(1), true, true));
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read() } }, 499U));
		test.tick(60);
		expect(test.Host->rate_floor_until() == start + 3'600, "under 500 remaining, reads stop until the reset, and Home can say so");
		test.tick(300);
		expect(test.Provider.Requests.size() == 1U, "none sent under the floor");
		expect(test.Timer.Armed == static_cast<std::uint32_t>(start + 3'600 - test.Now), "it waits for the reset");
		expect(test.Host->statistics().Floored == 1U, "the held cycle is counted");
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
		static_cast<void>(before.Host->start(ref(1), true, true));
		before.Provider.Script.push_back(answer({ { ref(1), quiet_read() } }));
		before.tick(60);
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
		static_cast<void>(test.Host->start(ref(1), true, true));
		test.Provider.Script.push_back(answer({ { ref(1), quiet_read() } }));
		test.tick(60);
		auto merged  = quiet_read();
		merged.State = core::babysat_pull_request_state::merged;
		test.Provider.Script.push_back(answer({ { ref(1), merged } }));
		test.tick(300);
		expect(!core::babysat(test.Host->state(), ref(1)), "a merged pull request stops being babysat");
		expect(test.Sink.Posts.size() == 1U && test.Sink.Posts.front().second == "Merged; babysitting ended", "a merge is said once");
		expect(!test.Timer.Armed, "nothing is left to read");
		test.tick(300);
		expect(test.Provider.Requests.size() == 2U, "and nothing is read");
		expect(!test.Host->state().PullRequests.empty() && !test.Host->state().PullRequests.front().Log.empty(), "its log stays readable");
	}

	void test_lost_access_and_a_failed_read()
	{
		auto test = rig{ };
		test.Host->adopt(session());
		static_cast<void>(test.Host->start(ref(1), true, true));
		auto failed    = application::babysat_read_answer{ };
		failed.Failure = core::babysat_read_failure::unreachable;
		test.Provider.Script.push_back(failed);
		test.tick(60);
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
		test.tick(60);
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
} // namespace

auto main() -> int
{
	test_babysit_sends_nothing_and_the_cycle_reads_all_at_once();
	test_a_raise_is_told_once_with_metadata_and_opens_its_pull_request();
	test_rate_floor_and_pause_stop_every_read();
	test_catch_up_after_the_application_was_not_running();
	test_merge_ends_once_and_the_log_is_kept();
	test_lost_access_and_a_failed_read();
	test_a_read_from_an_earlier_session_is_refused();
	return EXIT_SUCCESS;
}
