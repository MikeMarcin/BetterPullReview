#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_TOUR_AGENT_DRAFTING_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_TOUR_AGENT_DRAFTING_HPP

#include "bpr/application/tour_agent_context.hpp"
#include "bpr/application/writing_hooks.hpp"
#include "bpr/core/tour_agent_session.hpp"

#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/// \file
/// \brief [[BPR-1900]]. What the tour session asks for a whole-tour draft,
/// how it reads the answer, and what a read-only run's tool uses become in
/// its transcript.
namespace bpr::application {
	/// The fixed instructions shared by a request and the flow preview.
	[[nodiscard]] auto tour_draft_instructions(bool aDiffUpFront, core::tour_stop_budget aBudget) -> std::string;
	/// \brief The schema a whole-tour draft answers in.
	inline constexpr std::string_view tour_draft_schema = "bpr.tour-draft.v2";

	/// \brief A file of the pull request as the draft is told about it.
	struct tour_draft_file
	{
		std::string Path;
		/// `added`, `modified`, `removed`, `renamed`.
		std::string Change;
		/// [[BPR-1900]]. The head lines of each hunk, when GitHub gave the
		/// patch; the request asks for stops on them.
		std::optional<std::vector<std::pair<std::uint32_t, std::uint32_t>>> Hunks = std::nullopt;
		/// [[BPR-2141]]. The file's patch, when GitHub gave one, for a run
		/// whose diff is in its request up front.
		std::optional<std::string> Patch = std::nullopt;
	};

	/// \brief [[BPR-2461]]. The size of the change the draft is asked about:
	/// every file (not only those the request lists), each measured by
	/// `core::measure_tour_change_file`. Draft Tour's stop budget and its
	/// note come from it.
	[[nodiscard]] auto tour_change_size_of(std::span<const tour_draft_file> aFiles) noexcept -> core::tour_change_size;

	/// \brief [[BPR-2141]]. The bytes of every patch: what a fresh drafting
	/// run's request would carry, against `core::maximum_up_front_diff_bytes`.
	[[nodiscard]] auto tour_diff_bytes(std::span<const tour_draft_file> aFiles) noexcept -> std::size_t;

	/// \brief [[BPR-2141]]. The pull request's diff as a field draft's or an
	/// outline's request carries it after its evidence: each file's patch in
	/// a fenced block, and the files without one named.
	[[nodiscard]] auto render_up_front_diff(std::span<const tour_draft_file> aFiles) -> std::string;

	/// \brief [[BPR-2141]]. What a tool-free Draft from PR context or Suggest
	/// an outline request is prefixed with: no tools, the diff is below.
	[[nodiscard]] auto up_front_writing_preamble() -> std::string_view;

	/// \brief [[BPR-2140]]. A tour prompt as its instructions (everything
	/// before its untrusted evidence) and its material (the evidence, and
	/// anything after it). Joined, they are the prompt.
	[[nodiscard]] auto split_tour_prompt(std::string_view aPrompt) -> writing_prompt_parts;

	/// \brief The whole-tour request: the read-only working rules, the answer
	/// schema, and the pull request and the tour so far as untrusted evidence.
	/// Nothing when the evidence is not valid UTF-8 or too large.
	/// [[BPR-1930]]. `aFocus` is the focus the author accepted for this tour,
	/// if any; the draft favours it.
	/// [[BPR-1935]]. `aDirective` is the [[BPR-1916]] skill directive, added
	/// last; the whole request is refused when it is longer than
	/// `core::maximum_tour_prompt_bytes`, the bound of its carrier.
	/// [[BPR-2141]]. `aDiffUpFront`: the run has no tools, and each file's
	/// patch is in the evidence; otherwise it reads the repository.
	[[nodiscard]] auto build_tour_draft_prompt(std::string_view aTitle, std::string_view aDescription, std::span<const tour_draft_file> aFiles, const core::review_tour& aDraft, std::string_view aFocus = { }, std::string_view aDirective = { }, const tour_agent_context& aContext = { }, bool aDiffUpFront = false, std::string_view aGuidance = { })
		-> std::optional<std::string>;

	/// \brief What a read-only Draft from PR context or Suggest an outline
	/// request is prefixed with: it may read and search the repository, and
	/// its last message is the JSON object alone.
	[[nodiscard]] auto read_only_writing_preamble() -> std::string_view;

	/// \brief Reads a whole-tour answer from the agent's last message: one
	/// JSON object of `tour_draft_schema`, alone or in one fenced block.
	/// Nothing for anything else. Lines and paths are not checked here; the
	/// core anchors them (`core::propose_tour`).
	[[nodiscard]] auto decode_tour_draft_answer(std::string_view aText) -> std::optional<core::tour_draft_answer>;

	/// \brief A read-only run's tool uses as transcript lines, with the
	/// workspace's own folder taken off the front of a path. [[BPR-1912]]: a
	/// shell command's `read_only_*_note` becomes the entry's note.
	[[nodiscard]] auto tour_transcript_of(const std::vector<std::pair<std::string, std::string>>& aActivity, std::string_view aWorkspace) -> std::vector<core::tour_transcript_entry>;
}

#endif
