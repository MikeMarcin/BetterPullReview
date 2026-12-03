#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_FINDING_EDIT_HOST_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_FINDING_EDIT_HOST_HPP

#include "bpr/application/port.hpp"
#include "bpr/core/finding_edit.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <vector>

/// \file
/// \brief [[BPR-2465]]. What a person applied to a stored answer's findings
/// from their chats (a finding moved, relabelled, retitled or reworded, its
/// comment moved or changed), kept past a restart as the findings' kept
/// states are (`agent_finding_card_host`).
namespace bpr::application {
	/// \brief Where a profile keeps its findings' edits.
	class finding_edit_store_port
	{
	public:
		virtual ~finding_edit_store_port() = default;
		/// \brief Every kept record, least recently changed first; nothing when
		/// the store cannot be read.
		[[nodiscard]] virtual auto load() -> std::optional<std::vector<core::finding_edit_record>> = 0;
		/// \brief Keeps one record, or forgets the finding's edit when the
		/// record is empty.
		[[nodiscard]] virtual auto store(const core::finding_edit_record& aRecord) -> bool = 0;
	};

	struct finding_edit_dependencies
	{
		finding_edit_store_port* Store    = nullptr;
		effect_executor*         Effects  = nullptr;
		decision_executor*       Decision = nullptr;
		/// The kept records were read (or could not be): what is shown may
		/// take them.
		std::function<void()> Loaded;
	};

	/// \brief Keeps the edits of stored answers' findings.
	/// \details Lives on the decision lane; the store runs on the effect lane
	/// one write at a time, in the order the edits were made. What the core's
	/// memory says changed is written; nothing else is.
	class finding_edit_host final
	{
	public:
		explicit finding_edit_host(finding_edit_dependencies aDependencies);
		~finding_edit_host();
		finding_edit_host(const finding_edit_host&)                    = delete;
		auto operator=(const finding_edit_host&) -> finding_edit_host& = delete;

		/// \brief Reads the kept records once.
		void load();
		/// \brief One finding's edit changed; an empty record restores the
		/// finding as its agent wrote it. \returns Whether anything kept
		/// changed.
		auto               remember(core::finding_edit_record aRecord) -> bool;
		[[nodiscard]] auto memory() const noexcept -> const core::finding_edit_memory&;
		[[nodiscard]] auto is_loaded() const noexcept -> bool;
		void               shutdown() noexcept;
		[[nodiscard]] auto is_quiescent() const noexcept -> bool;

	private:
		struct implementation;
		std::shared_ptr<implementation> Implementation;
	};
} // namespace bpr::application

#endif // BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_FINDING_EDIT_HOST_HPP
