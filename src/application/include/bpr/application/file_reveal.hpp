#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_FILE_REVEAL_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_FILE_REVEAL_HPP

#include "bpr/application/port.hpp"
#include "bpr/application/workspace_source_port.hpp"
#include "bpr/core/file_manager_reveal.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>

/// \file
/// \brief [[BPR-2673]]. Reveals a file of the author's bound worktree, or the
/// worktree folder, in the platform's file manager.
/// \details The core names the item from the worktree's root and the file's
/// relative path. On the effect lane the host opens the root through the
/// read-only workspace source, observes the item there without following a
/// link, and only then hands the core's launch to the file manager port. The
/// outcome is published on the decision lane, with the reason when nothing
/// was shown.
namespace bpr::application {
	/// \brief The file manager this build reveals in.
	[[nodiscard]] auto native_file_manager() noexcept -> core::file_manager;

	/// \brief What one launch did.
	struct file_manager_launch
	{
		/// The item is shown, selected.
		bool Shown = false;
		/// Linux: the file manager did not answer, and the folder holding the
		/// item was opened instead.
		bool OpenedFolder = false;
		/// What the launch reported when it failed; may be empty.
		std::string Detail;
	};

	/// \brief Runs the core's launch: the platform's file manager, or the
	/// desktop's handler for the fallback folder. Blocking, bounded; called on
	/// the effect lane only.
	class file_manager_port
	{
	public:
		virtual ~file_manager_port()                                               = default;
		virtual auto reveal(const core::reveal_plan& aPlan) -> file_manager_launch = 0;
	};

	/// \brief One reveal: the worktree the window is bound to, and the file's
	/// path relative to it (empty: the worktree folder).
	struct file_reveal_request
	{
		std::string Root;
		std::string Path;
	};

	/// \brief How one reveal ended.
	struct file_reveal_outcome
	{
		/// The request's path, relative to the worktree (empty: the folder).
		std::string Path;
		/// The item is shown, selected.
		bool Revealed = false;
		/// Linux: its folder was opened instead.
		bool OpenedFolder = false;
		/// Why nothing was shown, when it was not.
		std::optional<core::reveal_refusal> Refusal;
		/// The launch's own words for a failure; may be empty.
		std::string Detail;
	};

	class file_reveal_host final
	{
	public:
		using observer = std::function<void(const file_reveal_outcome&)>;
		/// \param aWindowsDirectory The Windows directory Explorer is named
		/// from; empty elsewhere.
		file_reveal_host(workspace_source_port& aSource, file_manager_port& aManager, core::file_manager aKind, std::string aWindowsDirectory,
						 effect_executor& aEffects, decision_executor& aDecisions);
		~file_reveal_host();
		file_reveal_host(const file_reveal_host&)                    = delete;
		auto operator=(const file_reveal_host&) -> file_reveal_host& = delete;
		file_reveal_host(file_reveal_host&&)                         = delete;
		auto operator=(file_reveal_host&&) -> file_reveal_host&      = delete;

		void               observe(observer aObserver);
		[[nodiscard]] auto manager() const noexcept -> core::file_manager;
		/// \brief Checks the item and reveals it; the outcome is published.
		void reveal(file_reveal_request aRequest);
		/// \brief Publishes nothing more; a reveal under way still ends.
		void               shutdown();
		[[nodiscard]] auto quiescent() const -> bool;

	private:
		struct implementation;
		std::shared_ptr<implementation> Impl;
	};
}

#endif
