/// \file
/// \brief [[BPR-2651]]. The server cards' learned facts are read off the
/// decision lane: the turn that asks touches no storage, the storage lane
/// opens and reads, and the answer is presented on the decision lane. One
/// read runs at a time, the newest ask waiting; a store is opened once per
/// root and closed on the storage lane; nothing is presented after shutdown.
#include "bpr/application/off_hunk_server_fact_host.hpp"

#include <cstdlib>
#include <deque>
#include <filesystem>
#include <functional>
#include <iostream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;

	void expect(const bool aCondition, const char* aMessage)
	{
		if (!aCondition) {
			std::cerr << "off-hunk-server-fact-host-tests: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	/// A lane that keeps its tasks until the test runs them, and says while
	/// it does.
	struct held_lane final : application::effect_executor, application::decision_executor
	{
		std::deque<std::function<void()>> Tasks;
		bool                              Running = false;
		bool                              Closed  = false;

		void post(std::function<void()> aTask) override
		{
			if (Closed) {
				throw std::runtime_error{ "closed lane" };
			}
			Tasks.push_back(std::move(aTask));
		}
		void drain()
		{
			Running = true;
			while (!Tasks.empty()) {
				auto task = std::move(Tasks.front());
				Tasks.pop_front();
				task();
			}
			Running = false;
		}
	};

	/// What storage was touched, and whether each touch was on the storage lane.
	struct storage_record
	{
		const held_lane*                   Lane    = nullptr;
		std::size_t                        Opens   = 0U;
		std::size_t                        Reads   = 0U;
		std::size_t                        Closes  = 0U;
		bool                               OffLane = false;
		std::vector<std::filesystem::path> Roots;

		void touch() { OffLane = OffLane || Lane == nullptr || !Lane->Running; }
	};

	constexpr auto day = std::int64_t{ 24 } * 60 * 60 * 1000;

	[[nodiscard]] auto entry_of(const std::uint64_t aProfile, const std::string& aHost, const std::string& aRepository) -> application::off_hunk_fact_entry
	{
		return { .Key  = { .Scope = { .Profile = aProfile, .Host = aHost, .Account = 21U, .RepositoryDatabaseId = 7U }, .Operation = core::off_hunk_fact_operation::single_comment, .ProfileRevision = 1U, .Product = core::github_server_product::github_com, .ServerVersion = "", .ApiVersion = 20221128U, .ClassifierRevision = 2U },
				 .Fact = { .Observation = *core::learn_off_hunk_fact(core::off_hunk_answer::refused_naming_line, 100 * day), .Repository = aRepository, .PullRequest = 125U, .Path = "src/review.cpp", .Line = 13U } };
	}

	/// The kept facts of one root, counting every use.
	class recorded_facts final : public application::off_hunk_fact_port
	{
	public:
		recorded_facts(storage_record& aRecord, std::string aRepository)
			: Record{ aRecord }
			, Repository{ std::move(aRepository) }
		{ }
		~recorded_facts() override
		{
			Record.touch();
			++Record.Closes;
		}
		recorded_facts(const recorded_facts&)                    = delete;
		auto operator=(const recorded_facts&) -> recorded_facts& = delete;
		recorded_facts(recorded_facts&&)                         = delete;
		auto operator=(recorded_facts&&) -> recorded_facts&      = delete;

		auto load(const application::off_hunk_fact_key& /*aKey*/) -> std::expected<std::optional<application::off_hunk_fact>, application::review_mutation_recovery_failure> override { return std::nullopt; }
		auto load_scope(const application::off_hunk_fact_scope& /*aScope*/, const core::off_hunk_fact_operation /*aOperation*/)
			-> std::expected<std::optional<application::off_hunk_fact_entry>, application::review_mutation_recovery_failure> override
		{
			return std::nullopt;
		}
		auto load_server(const std::uint64_t aProfile, const std::string& aHost) -> std::expected<std::vector<application::off_hunk_fact_entry>, application::review_mutation_recovery_failure> override
		{
			Record.touch();
			++Record.Reads;
			// Profile 9 has learned nothing.
			return aProfile == 9U ? std::vector<application::off_hunk_fact_entry>{ } : std::vector{ entry_of(aProfile, aHost, Repository) };
		}
		auto record(const application::off_hunk_fact_key& /*aKey*/, const application::off_hunk_fact& /*aFact*/) -> std::expected<void, application::review_mutation_recovery_failure> override { return { }; }
		auto forget_other_servers(const application::off_hunk_fact_key& /*aKey*/) -> std::expected<void, application::review_mutation_recovery_failure> override { return { }; }

	private:
		storage_record& Record;
		std::string     Repository;
	};
} // namespace

auto main() -> int
{
	held_lane  storage;
	held_lane  decisions;
	auto       record    = storage_record{ .Lane = &storage };
	auto       journal   = false;
	auto       presented = std::vector<application::off_hunk_server_fact_reading>{ };
	const auto source    = [&](const std::filesystem::path& aRoot) -> std::unique_ptr<application::off_hunk_fact_port> {
		record.touch();
		++record.Opens;
		record.Roots.push_back(aRoot);
		return journal ? std::make_unique<recorded_facts>(record, aRoot.filename().string()) : nullptr;
	};
	const auto subjects = std::vector<application::off_hunk_server_fact_subject>{ { .Profile = 1U, .Host = "github.com" }, { .Profile = 9U, .Host = "ghe.example.com" } };
	const auto now      = 101 * day;
	{
		auto host = application::off_hunk_server_fact_host{ static_cast<application::effect_executor&>(storage), static_cast<application::decision_executor&>(decisions), source,
															[&presented](const application::off_hunk_server_fact_reading& aReading) { presented.push_back(aReading); } };
		expect(host.is_quiescent() && record.Opens == 0U, "a host that was asked nothing opens nothing");

		// The turn that asks touches no storage and presents nothing.
		host.read("root-a", subjects, now);
		expect(record.Opens == 0U && record.Reads == 0U && presented.empty() && storage.Tasks.size() == 1U && decisions.Tasks.empty() && !host.is_quiescent(),
			   "asking only queues the read on the storage lane");
		storage.drain();
		expect(record.Opens == 1U && record.Reads == 0U && presented.empty() && decisions.Tasks.size() == 1U, "with no journal the lane asks the source and reads nothing; the answer waits for the decision lane");
		decisions.drain();
		expect(presented.size() == 1U && presented.back().empty() && host.is_quiescent(), "no journal presents no facts");

		// Once a journal exists the source is asked again, and its store kept.
		journal = true;
		host.read("root-a", subjects, now);
		storage.drain();
		decisions.drain();
		expect(record.Opens == 2U && record.Reads == 2U && presented.size() == 2U && presented.back().size() == 1U && presented.back().contains(1U)
				   && presented.back().at(1U) == entry_of(1U, "github.com", "root-a"),
			   "the storage lane opens the journal and reads each profile; a profile with nothing learned has no entry");
		host.read("root-a", subjects, now);
		storage.drain();
		decisions.drain();
		expect(record.Opens == 2U && record.Reads == 4U && record.Closes == 0U && presented.size() == 3U, "the store opened for a root is kept for the next read of it");

		// One read at a time: asks made meanwhile leave the newest waiting.
		host.read("root-a", subjects, now);
		host.read("root-a", { { .Profile = 9U, .Host = "ghe.example.com" } }, now);
		host.read("root-b", { { .Profile = 2U, .Host = "github.com" } }, now);
		expect(storage.Tasks.size() == 1U, "a second read is not queued behind the one running");
		storage.drain();
		expect(storage.Tasks.empty() && record.Reads == 6U, "nor started from the storage lane");
		decisions.drain();
		expect(presented.size() == 4U && presented.back().contains(1U) && storage.Tasks.size() == 1U, "the read running answers, then the newest ask starts");
		storage.drain();
		decisions.drain();
		expect(presented.size() == 5U && presented.back().size() == 1U && presented.back().at(2U) == entry_of(2U, "github.com", "root-b") && record.Reads == 7U,
			   "the ask between them was replaced, never read");
		expect(record.Opens == 3U && record.Closes == 1U && record.Roots.back() == std::filesystem::path{ "root-b" }, "another root closes the first store and opens its own");

		// A read still running at shutdown answers nobody, and the store is
		// closed on the storage lane.
		host.read("root-b", subjects, now);
		host.shutdown();
		host.read("root-b", subjects, now);
		expect(!host.is_quiescent() && record.Closes == 1U, "shutdown itself closes nothing");
		storage.drain();
		expect(record.Closes == 2U, "the storage lane closes the store");
		decisions.drain();
		expect(presented.size() == 5U && host.is_quiescent() && storage.Tasks.empty(), "nothing is presented after shutdown, and an ask after it is dropped");
	}
	expect(!record.OffLane, "the source and its store are only ever used on the storage lane");

	// A storage lane that takes no work leaves no read outstanding.
	{
		held_lane closedStorage;
		closedStorage.Closed = true;
		auto opens           = std::size_t{ 0U };
		auto host            = application::off_hunk_server_fact_host{ static_cast<application::effect_executor&>(closedStorage), static_cast<application::decision_executor&>(decisions),
																	   [&opens](const std::filesystem::path&) -> std::unique_ptr<application::off_hunk_fact_port> {
																++opens;
																return nullptr;
															},
															[&presented](const application::off_hunk_server_fact_reading& aReading) { presented.push_back(aReading); } };
		host.read("root-a", subjects, now);
		expect(host.is_quiescent() && opens == 0U && decisions.Tasks.empty(), "a refused post is no read");
		closedStorage.Closed = false;
		host.read("root-a", subjects, now);
		closedStorage.drain();
		decisions.drain();
		expect(opens == 1U && presented.size() == 6U && host.is_quiescent(), "and a later ask reads");
	}

	std::cout << "off-hunk-server-fact-host-tests:pass\n";
	return EXIT_SUCCESS;
}
