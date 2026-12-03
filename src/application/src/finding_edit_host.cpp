#include "bpr/application/finding_edit_host.hpp"

#include <atomic>
#include <deque>
#include <utility>

namespace bpr::application {
	struct finding_edit_host::implementation final : std::enable_shared_from_this<implementation>
	{
		explicit implementation(finding_edit_dependencies aDependencies)
			: Dependencies{ std::move(aDependencies) }
		{ }

		template <typename Task, typename Settle>
		void off_lane(Task aTask, Settle aSettle)
		{
			if (Closing || Dependencies.Effects == nullptr || Dependencies.Decision == nullptr) {
				return;
			}
			++Outstanding;
			try {
				Dependencies.Effects->post([self = shared_from_this(), task = std::move(aTask), settle = std::move(aSettle)]() mutable {
					if (self->Closing) {
						--self->Outstanding;
						return;
					}
					auto result = std::optional<decltype(task())>{ };
					try {
						result.emplace(task());
					} catch (...) { }
					try {
						self->Dependencies.Decision->post([owner = self, reply = std::move(settle), outcome = std::move(result)]() mutable {
							--owner->Outstanding;
							if (!owner->Closing) {
								reply(std::move(outcome));
							}
						});
					} catch (...) {
						--self->Outstanding;
					}
				});
			} catch (...) {
				--Outstanding;
			}
		}

		/// Writes the oldest change waiting, one at a time and in order.
		void write_next()
		{
			if (Writing || Waiting.empty()) {
				return;
			}
			Writing   = true;
			auto next = std::move(Waiting.front());
			Waiting.pop_front();
			off_lane([store = Dependencies.Store, record = std::move(next)] { return store != nullptr && store->store(record); },
					 [self = shared_from_this()](std::optional<bool> /*aStored*/) {
						 self->Writing = false;
						 self->write_next();
					 });
		}

		finding_edit_dependencies             Dependencies;
		core::finding_edit_memory             Memory;
		std::deque<core::finding_edit_record> Waiting;
		bool                                  Writing = false;
		bool                                  Asked   = false;
		bool                                  Loaded  = false;
		std::atomic_bool                      Closing{ false };
		std::atomic_size_t                    Outstanding{ 0U };
	};

	finding_edit_host::finding_edit_host(finding_edit_dependencies aDependencies)
		: Implementation{ std::make_shared<implementation>(std::move(aDependencies)) }
	{ }

	finding_edit_host::~finding_edit_host() { shutdown(); }

	void finding_edit_host::load()
	{
		auto& host = *Implementation;
		if (host.Asked) {
			return;
		}
		host.Asked = true;
		host.off_lane([store = host.Dependencies.Store] { return store != nullptr ? store->load() : std::nullopt; },
					  [self = Implementation](std::optional<std::optional<std::vector<core::finding_edit_record>>> aRead) {
						  if (aRead && *aRead) {
							  self->Memory.adopt(**aRead);
						  }
						  self->Loaded = true;
						  if (self->Dependencies.Loaded) {
							  try {
								  self->Dependencies.Loaded();
							  } catch (...) { }
						  }
					  });
	}

	auto finding_edit_host::remember(core::finding_edit_record aRecord) -> bool
	{
		auto& host = *Implementation;
		if (host.Closing || !host.Memory.remember(aRecord)) {
			return false;
		}
		host.Waiting.push_back(std::move(aRecord));
		host.write_next();
		return true;
	}

	auto finding_edit_host::memory() const noexcept -> const core::finding_edit_memory& { return Implementation->Memory; }

	auto finding_edit_host::is_loaded() const noexcept -> bool { return Implementation->Loaded; }

	void finding_edit_host::shutdown() noexcept { Implementation->Closing = true; }

	auto finding_edit_host::is_quiescent() const noexcept -> bool { return Implementation->Outstanding.load() == 0U; }
} // namespace bpr::application
