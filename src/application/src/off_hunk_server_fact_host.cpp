#include "bpr/application/off_hunk_server_fact_host.hpp"

#include <atomic>
#include <optional>
#include <utility>

namespace bpr::application {
	struct off_hunk_server_fact_host::implementation
	{
		struct request
		{
			std::filesystem::path                     Root;
			std::vector<off_hunk_server_fact_subject> Subjects;
			std::int64_t                              NowUtcMs = 0;
		};

		implementation(effect_executor& aStorageLane, decision_executor& aDecisions, off_hunk_server_fact_source aOpen,
					   std::function<void(const off_hunk_server_fact_reading&)> aPresent)
			: StorageLane{ aStorageLane }
			, Decisions{ aDecisions }
			, Open{ std::move(aOpen) }
			, Present{ std::move(aPresent) }
		{ }

		effect_executor&   StorageLane;
		decision_executor& Decisions;
		/// Called on the storage lane only, as Store and StoreRoot are used.
		const off_hunk_server_fact_source                              Open;
		const std::function<void(const off_hunk_server_fact_reading&)> Present;
		// Decision lane.
		std::optional<request> Waiting;
		bool                   Reading = false;
		bool                   Stopped = false;
		std::atomic_size_t     Outstanding{ 0U };
		// Storage lane.
		std::unique_ptr<off_hunk_fact_port> Store;
		std::filesystem::path               StoreRoot;

		/// Storage lane: the store under `aRoot`, opened when there is none.
		[[nodiscard]] auto store(const std::filesystem::path& aRoot) -> off_hunk_fact_port*
		{
			if (Store == nullptr || StoreRoot != aRoot) {
				Store.reset();
				StoreRoot = aRoot;
				Store     = Open ? Open(aRoot) : nullptr;
			}
			return Store.get();
		}

		/// Decision lane: starts the waiting read, when none runs.
		static void start(const std::shared_ptr<implementation>& aHost)
		{
			if (aHost->Stopped || aHost->Reading || !aHost->Waiting) {
				return;
			}
			auto waiting = std::move(*aHost->Waiting);
			aHost->Waiting.reset();
			aHost->Reading = true;
			++aHost->Outstanding;
			try {
				aHost->StorageLane.post([host = aHost, asked = std::move(waiting)] {
					auto        answer = off_hunk_server_fact_reading{ };
					auto* const facts  = host->store(asked.Root);
					for (const auto& subject : asked.Subjects) {
						if (auto entry = presented_server_off_hunk_fact(facts, subject.Profile, subject.Host, asked.NowUtcMs)) {
							answer.insert_or_assign(subject.Profile, std::move(*entry));
						}
					}
					host->Decisions.post([host, reading = std::move(answer)] {
						--host->Outstanding;
						host->Reading = false;
						if (host->Stopped) {
							return;
						}
						if (host->Present) {
							host->Present(reading);
						}
						start(host);
					});
				});
			} catch (...) {
				// The lane took nothing: there is no read, and no answer.
				--aHost->Outstanding;
				aHost->Reading = false;
			}
		}
	};

	off_hunk_server_fact_host::off_hunk_server_fact_host(effect_executor& aStorageLane, decision_executor& aDecisions, off_hunk_server_fact_source aOpen,
														 std::function<void(const off_hunk_server_fact_reading&)> aPresent)
		: Implementation{ std::make_shared<implementation>(aStorageLane, aDecisions, std::move(aOpen), std::move(aPresent)) }
	{ }

	off_hunk_server_fact_host::~off_hunk_server_fact_host() { shutdown(); }

	void off_hunk_server_fact_host::read(std::filesystem::path aRoot, std::vector<off_hunk_server_fact_subject> aSubjects, const std::int64_t aNowUtcMs)
	{
		auto& self = *Implementation;
		if (self.Stopped) {
			return;
		}
		self.Waiting = implementation::request{ .Root = std::move(aRoot), .Subjects = std::move(aSubjects), .NowUtcMs = aNowUtcMs };
		implementation::start(Implementation);
	}

	void off_hunk_server_fact_host::shutdown()
	{
		if (!Implementation || Implementation->Stopped) {
			return;
		}
		auto& self   = *Implementation;
		self.Stopped = true;
		self.Waiting.reset();
		// Closing the store is persistence work too. A lane that takes no
		// more work has run all it took: nothing else uses the store then,
		// and it closes with the last holder of this state.
		++self.Outstanding;
		try {
			self.StorageLane.post([host = Implementation] {
				host->Store.reset();
				--host->Outstanding;
			});
		} catch (...) {
			--self.Outstanding;
		}
	}

	auto off_hunk_server_fact_host::is_quiescent() const noexcept -> bool { return Implementation->Outstanding.load() == 0U; }
} // namespace bpr::application
