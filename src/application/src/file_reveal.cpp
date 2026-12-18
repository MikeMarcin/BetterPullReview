#include "bpr/application/file_reveal.hpp"

#include <cstddef>
#include <expected>
#include <stop_token>
#include <utility>

namespace bpr::application {
	namespace {
		[[nodiscard]] auto refusal_of(const workspace_failure aFailure) noexcept -> core::reveal_refusal
		{
			switch (aFailure) {
			case workspace_failure::missing:           return core::reveal_refusal::missing;
			case workspace_failure::escape:            return core::reveal_refusal::link;
			case workspace_failure::unsupported:       return core::reveal_refusal::unsupported;
			case workspace_failure::unsafe_path:       return core::reveal_refusal::unsafe_path;
			case workspace_failure::permission_denied:
			case workspace_failure::replaced:
			case workspace_failure::too_large:
			case workspace_failure::changed:
			case workspace_failure::cancelled:
			case workspace_failure::io:                return core::reveal_refusal::unreadable;
			}
			return core::reveal_refusal::unreadable;
		}

		/// \brief Whether the item is a folder, observed beneath the root
		/// without following a link; the refusal otherwise.
		[[nodiscard]] auto observe_item(workspace_source_port& aSource, const core::reveal_target& aTarget) -> std::expected<bool, core::reveal_refusal>
		{
			auto session = aSource.open(aTarget.Root, std::stop_token{ });
			if (!session) {
				return std::unexpected{ refusal_of(session.error()) };
			}
			if (aTarget.Path.empty()) {
				return true;
			}
			const auto entry = (*session)->stat(aTarget.Path, std::stop_token{ });
			if (!entry) {
				return std::unexpected{ refusal_of(entry.error()) };
			}
			switch (entry->Kind) {
			case workspace_entry_kind::file:      return false;
			case workspace_entry_kind::directory: return true;
			case workspace_entry_kind::symlink:   return std::unexpected{ core::reveal_refusal::link };
			case workspace_entry_kind::other:     break;
			}
			return std::unexpected{ core::reveal_refusal::unsupported };
		}
	}

	auto native_file_manager() noexcept -> core::file_manager
	{
#if defined(__APPLE__)
		return core::file_manager::finder;
#elif defined(_WIN32)
		return core::file_manager::explorer;
#else
		return core::file_manager::freedesktop;
#endif
	}

	struct file_reveal_host::implementation : std::enable_shared_from_this<implementation>
	{
		workspace_source_port& Source;
		file_manager_port&     Manager;
		core::file_manager     Kind;
		std::string            WindowsDirectory;
		effect_executor&       Effects;
		decision_executor&     Decisions;
		observer               Observer;
		std::size_t            Pending = 0U;
		bool                   Closing = false;

		implementation(workspace_source_port& aSource, file_manager_port& aManager, const core::file_manager aKind, std::string aWindowsDirectory, effect_executor& aEffects,
					   decision_executor& aDecisions)
			: Source{ aSource }
			, Manager{ aManager }
			, Kind{ aKind }
			, WindowsDirectory{ std::move(aWindowsDirectory) }
			, Effects{ aEffects }
			, Decisions{ aDecisions }
		{
		}

		void publish(const file_reveal_outcome& aOutcome) noexcept
		{
			if (Closing || !Observer) {
				return;
			}
			try {
				Observer(aOutcome);
			} catch (...) { }
		}

		/// \brief On the effect lane: observes the item, then launches.
		[[nodiscard]] auto perform(const core::reveal_target& aTarget) -> file_reveal_outcome
		{
			auto       outcome = file_reveal_outcome{ .Path = aTarget.Path };
			const auto folder  = observe_item(Source, aTarget);
			if (!folder) {
				outcome.Refusal = folder.error();
				return outcome;
			}
			const auto plan      = core::plan_reveal(Kind, aTarget, *folder, WindowsDirectory);
			auto       done      = Manager.reveal(plan);
			outcome.Revealed     = done.Shown;
			outcome.OpenedFolder = !done.Shown && done.OpenedFolder;
			if (!outcome.Revealed && !outcome.OpenedFolder) {
				outcome.Refusal = core::reveal_refusal::launch_failed;
				outcome.Detail  = std::move(done.Detail);
			}
			return outcome;
		}

		void reveal(file_reveal_request aRequest)
		{
			if (Closing) {
				return;
			}
			auto target = core::decide_reveal_target(Kind, aRequest.Root, aRequest.Path);
			if (!target) {
				publish(file_reveal_outcome{ .Path = std::move(aRequest.Path), .Refusal = target.error() });
				return;
			}
			++Pending;
			try {
				Effects.post([self = shared_from_this(), chosen = std::move(*target)] {
					auto outcome = file_reveal_outcome{ .Path = chosen.Path, .Refusal = core::reveal_refusal::launch_failed };
					try {
						outcome = self->perform(chosen);
					} catch (...) { }
					self->Decisions.post([self, finished = std::move(outcome)] {
						--self->Pending;
						self->publish(finished);
					});
				});
			} catch (...) {
				--Pending;
				publish(file_reveal_outcome{ .Path = std::move(aRequest.Path), .Refusal = core::reveal_refusal::launch_failed });
			}
		}
	};

	file_reveal_host::file_reveal_host(workspace_source_port& aSource, file_manager_port& aManager, const core::file_manager aKind, std::string aWindowsDirectory,
									   effect_executor& aEffects, decision_executor& aDecisions)
		: Impl{ std::make_shared<implementation>(aSource, aManager, aKind, std::move(aWindowsDirectory), aEffects, aDecisions) }
	{
	}

	file_reveal_host::~file_reveal_host() { shutdown(); }

	void file_reveal_host::observe(observer aObserver) { Impl->Observer = std::move(aObserver); }

	auto file_reveal_host::manager() const noexcept -> core::file_manager { return Impl->Kind; }

	void file_reveal_host::reveal(file_reveal_request aRequest) { Impl->reveal(std::move(aRequest)); }

	void file_reveal_host::shutdown()
	{
		Impl->Closing  = true;
		Impl->Observer = { };
	}

	auto file_reveal_host::quiescent() const -> bool { return Impl->Pending == 0U; }
}
