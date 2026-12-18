#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_CHANGE_SESSION_CHAT_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_CHANGE_SESSION_CHAT_HPP

#include "bpr/core/chat_transcript.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/local_draft_change_run.hpp"
#include "bpr/core/report_chats.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-2663]]. A local draft's Changes session as a chat: the
/// agent's runs that change the worktree, listed with the chats beside
/// Feedback's report and read as the one transcript every chat is.
///
/// \details The owner, 2026-12-17: "When we actually go to address feedback
/// with the agent it seems like I have no visibility into what it's doing.
/// This should start a session in the chats drawer so I can follow the
/// transcript." A fix run (Implement, Fix accepted items, an item's Fix,
/// Iterate… on the result) is a turn of the draft's Changes session
/// (`local_changes_thread`, RFC-BPR-0115), which the draft already keeps:
/// the author's turn and the agent's own account. This says what that
/// session is in the report's chats: its key, its row
/// (`plan_report_chats`, through `summarize_change_session` and
/// `with_change_session`), its transcript (`project_change_session`: the
/// kept turns, then the run going now), and when a run that starts brings
/// its chat in front (`change_session_reveals`). Asking for a suggestion is
/// a read-only question on another conversation and is no turn here.
/// Nothing here starts a run, reads a file or keeps state. Pure.
namespace bpr::core {
	/// \brief The key the report's chats know the Changes session by. No
	/// item's chat has it (`feedback_chat_key` is `feedback:` and an item).
	inline constexpr std::string_view change_session_chat_key = "changes";
	/// \brief What the session is called: its row's title and its chat's.
	inline constexpr std::string_view change_session_words = "Changes to this worktree";

	/// \brief Where the host's change run stands, as the session reads it.
	enum class change_session_stage : std::uint8_t {
		/// No run: none was started here, or a press started nothing.
		idle,
		/// The worktree is being recorded before the run: the agent has
		/// nothing yet.
		starting,
		/// The agent has the question and is working.
		working,
		/// The agent ended and what it left in the worktree is being read.
		reading,
		/// The run ended, and the host holds its account.
		ended,
	};
	[[nodiscard]] auto stable_name(change_session_stage aStage) noexcept -> std::string_view;

	/// \brief The change run the host has going, or the last it ended, as
	/// the host published it.
	struct change_session_run
	{
		change_session_stage Stage = change_session_stage::idle;
		/// What the run is for, while it goes and once it ended.
		std::optional<change_run_kind> Kind;
		/// The author's turn as the session keeps it; the host has it from
		/// `working` on.
		std::string Question;
		/// The agent's display name; empty where none is known.
		std::string Agent;
		/// Ended: the agent's own account.
		std::string Answer;
		/// Ended: why the run did not go as asked (the worktree could not be
		/// read after it). Empty for none.
		std::string Failure;
		/// [[BPR-2664]]. Ended: what was found after the run, as Markdown
		/// (`feedback_product_markdown`), read under the agent's account in
		/// the run's turn while the host holds the run. Empty for none.
		std::string Product;

		auto operator==(const change_session_run&) const -> bool = default;
	};
	/// \brief A run is starting, with the agent or being read.
	[[nodiscard]] constexpr auto change_session_running(const change_session_run& aRun) noexcept -> bool
	{
		return aRun.Stage == change_session_stage::starting || aRun.Stage == change_session_stage::working || aRun.Stage == change_session_stage::reading;
	}

	/// \brief What the session's chat knows besides the draft and the run,
	/// by turn identity: how long each run took as this window saw it, and
	/// what its runtime reported it doing.
	struct change_session_facts
	{
		std::map<std::string, std::int64_t, std::less<>>  Seconds;
		std::map<std::string, chat_activity, std::less<>> Activity;
	};

	/// \brief The identity of the session's turn at one-based place
	/// `aOrdinal`: a run keeps it from the moment the agent has its question
	/// until long after the draft keeps its account.
	[[nodiscard]] auto change_session_turn_id(std::size_t aOrdinal) -> std::string;

	/// \brief The identity of the run's own turn while the draft does not yet
	/// keep it: the turn after the kept ones, from `working` until the ended
	/// run's account is kept. None for a run the session shows no turn for
	/// (idle, starting) and for an ended run the draft already keeps.
	[[nodiscard]] auto change_session_live_turn(const local_draft& aDraft, const change_session_run& aRun) -> std::optional<std::string>;

	/// \brief The session as a transcript: a turn for each run the draft's
	/// Changes conversations keep, oldest first (the author's turn, the
	/// agent's account without a feedback fix's report block, who answered and
	/// what it cost, Copy), then the run going now as a running turn, or the
	/// run just ended until the draft keeps it. An ended run's failure stands
	/// on its turn while the host still holds it.
	[[nodiscard]] auto project_change_session(const local_draft& aDraft, const change_session_run& aRun, const change_session_facts& aFacts) -> chat_transcript;

	/// \brief The session in brief, for the report's chats: its ended runs
	/// are its rounds, a run going is a round being answered, and the last
	/// thing said is the question going or the last account's first line.
	[[nodiscard]] auto summarize_change_session(const local_draft& aDraft, const change_session_run& aRun) -> item_chat_summary;

	/// \brief The report's findings with the Changes session before them, so
	/// its row heads the list and no item's row moves when a run starts.
	/// `aSeen` is how many of the session's rounds the author has seen.
	[[nodiscard]] auto with_change_session(std::vector<report_chat_finding> aItems, std::size_t aSeen) -> std::vector<report_chat_finding>;

	/// \brief Whether a run that just started brings the session's chat in
	/// front: a feedback fix run that began (was not running, now is) while
	/// Feedback's report is in front, where it was pressed. Any other run is
	/// listed and read on a press of its row.
	[[nodiscard]] auto change_session_reveals(const change_session_run& aBefore, const change_session_run& aNow, bool aFeedbackReportInFront) noexcept -> bool;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_CHANGE_SESSION_CHAT_HPP
