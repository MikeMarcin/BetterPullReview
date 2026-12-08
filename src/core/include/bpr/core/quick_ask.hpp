#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_QUICK_ASK_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_QUICK_ASK_HPP

#include "bpr/core/prompt_macro.hpp"
#include "bpr/core/returning_review.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief RFC-BPR-0128 ([[BPR-2163]]). What an Ask menu lists: the macros with
/// Quick ask ticked, at the scopes the menu reaches, each shown, greyed with a
/// typed reason, or not listed.
///
/// \details The owner, 2026-11-12: "it's something like a "quick ask" sort of
/// like jira quick filters. In the macro editor we have a check box for quick
/// ask or not. And then they're still filtered by context so invalid ones get
/// greyed out or not shown in the Ask menu." Q1 (default): a quick ask whose
/// subject is not there is not listed; one whose subject is there but which
/// cannot run yet is greyed with its reason. Everything here is a pure
/// decision over facts the window already holds: no request is made, and
/// nothing is sent.
namespace bpr::core {
	/// \brief Which menu is asked for.
	enum class quick_ask_anchor : std::uint8_t {
		/// The review bar's Ask: the pull request's, then the open file's,
		/// then the selected thread's (Q2).
		review_bar,
		/// The file header's Ask and a file tab's menu.
		file,
		/// The open thread's reply row and a thread's menu.
		thread,
	};
	[[nodiscard]] auto stable_name(quick_ask_anchor aAnchor) noexcept -> std::string_view;
	/// \brief The scopes `aAnchor` lists, in the menu's order.
	[[nodiscard]] auto quick_ask_scopes(quick_ask_anchor aAnchor) -> std::vector<prompt_scope>;

	/// \brief One thread of the pull request, as an Ask menu reads it.
	struct quick_ask_thread
	{
		std::string Identity;
		/// The file it is on; empty for a conversation about the pull request.
		std::string Path;
		/// A review thread on GitHub (not my own Local comment or draft).
		bool                Review = true;
		std::optional<bool> TakesReplies;
		/// Whether the head is past the commit the thread started on (Q6);
		/// none when the read does not name that commit.
		std::optional<bool> Changed;
		/// How many of the pull request's commits follow that commit; none
		/// when the commit list does not hold it (a rebased branch).
		std::optional<std::uint32_t> CommitsSince;
		/// [[BPR-2179]]. The thread is resolved; none when unknown.
		std::optional<bool> Resolved;
		/// [[BPR-2179]]. Replies follow its first comment.
		std::optional<bool> Replied;
		/// [[BPR-2179]]. Someone replied after my last comment on it.
		std::optional<bool> RepliesSinceMine;

		auto operator<=>(const quick_ask_thread&) const = default;
	};

	/// \brief [[BPR-2221]]. One comment of a thread, in the thread's order, as
	/// its replies facts read it.
	struct quick_ask_comment
	{
		/// The author's login; empty when the read names none (a deleted
		/// account), which is someone other than me.
		std::string Author;
		bool        Deleted = false;

		auto operator<=>(const quick_ask_comment&) const = default;
	};

	/// \brief [[BPR-2221]]. A thread's replies facts (`quick_ask_thread`'s
	/// `Replied` and `RepliesSinceMine`).
	struct quick_ask_replies
	{
		std::optional<bool> Replied;
		std::optional<bool> RepliesSinceMine;

		auto operator<=>(const quick_ask_replies&) const = default;
	};

	/// \brief [[BPR-2221]]. Decides a thread's replies facts from its comments
	/// and the signed-in account's login (`aViewer`, empty when the read names
	/// none).
	///
	/// \details A deleted comment counts for neither. Replied: a comment
	/// follows the thread's first. Replies since mine: someone else commented
	/// after my last comment; false when I never commented, unknown with no
	/// viewer. Logins compare without case, as GitHub's do.
	[[nodiscard]] auto decide_thread_replies(std::span<const quick_ask_comment> aComments, std::string_view aViewer) -> quick_ask_replies;

	/// \brief [[BPR-2221]]. How a check on a commit ended, as the read says.
	enum class quick_ask_check_end : std::uint8_t {
		/// Queued, running or waiting; not ended.
		unfinished,
		success,
		failure,
		neutral,
		cancelled,
		skipped,
		timed_out,
		action_required,
		stale,
		/// A commit status that errored.
		errored,
	};

	/// \brief RFC-BPR-0119 ([[BPR-2080]]). Whether a check that ended so
	/// failed: failure, timeout, cancellation, action required or an errored
	/// status. Such a check, and no other, offers Ask why it failed.
	[[nodiscard]] auto check_end_failed(quick_ask_check_end aEnd) noexcept -> bool;

	/// \brief [[BPR-2221]]. One check or status of the pull request.
	struct quick_ask_check
	{
		/// The commit it ran on; empty when the read does not name it.
		std::string         Commit;
		quick_ask_check_end End = quick_ask_check_end::unfinished;

		auto operator<=>(const quick_ask_check&) const = default;
	};

	/// \brief [[BPR-2221]]. Whether a check on the head commit (`aHead`)
	/// ended in failure, timeout, cancellation, action required or an
	/// errored status. A failure is known from any read; no failure is known
	/// only when the checks and statuses were both read (`aComplete`).
	[[nodiscard]] auto decide_checks_failing(std::span<const quick_ask_check> aChecks, std::string_view aHead, bool aComplete) -> std::optional<bool>;

	/// \brief Whether the agent can take a question now.
	enum class quick_ask_agent : std::uint8_t {
		ready,
		not_set_up,
		busy,
	};

	/// \brief What one window holds when a menu is decided.
	struct quick_ask_facts
	{
		/// The pull request's facts; `Place`, `OpenFile`, `Lines` and the
		/// conversation's facts are set per scope here.
		prompt_facts    Base;
		quick_ask_agent Agent = quick_ask_agent::ready;
		/// What changed since my review: the reviewer has a review or a Seen
		/// to return to, the state of the offer, and the commits since.
		bool                Reviewed           = false;
		latest_upload_state LatestUpload       = latest_upload_state::hidden;
		std::uint32_t       CommitsSinceReview = 0U;
		/// The menu's file: the open file, or the file tab the menu is on.
		std::optional<std::string> File;
		/// The menu's thread, by identity.
		std::optional<std::string> Thread;
		/// Every thread of the pull request.
		std::vector<quick_ask_thread> Threads;
		/// The pull request's changed files, for a file's quick ask at the
		/// pull request.
		std::vector<std::string> Files;
		/// [[BPR-2179]]. The files I have marked reviewed; none when unknown.
		std::optional<std::vector<std::string>> ReviewedFiles;
		/// [[BPR-2221]]. The read holds the pull request's review threads; off,
		/// whether a file has unresolved threads is unknown.
		bool ThreadsRead = true;

		auto operator<=>(const quick_ask_facts&) const = default;
	};

	/// \brief Why a listed quick ask cannot run yet. Logged by stable name.
	enum class quick_ask_reason : std::uint8_t {
		none,
		/// No agent is set up.
		agent_not_set_up,
		/// The agent is answering another question.
		agent_busy,
		/// What changed: no review or Seen to return to.
		not_reviewed,
		/// What changed: no commits since the review or Seen.
		no_commits_since_review,
		/// No review threads at this scope.
		no_threads,
		/// Was this addressed?: no commits since any of the threads started.
		no_commits_since_threads,
		/// Was this addressed?: no commits since this thread started.
		no_commits_since_thread,
		/// Was this addressed?: the read does not name the commit this thread
		/// started on.
		thread_commit_unknown,
		/// A thread's quick ask at a wider scope: no thread here meets it.
		no_threads_match,
		/// A file's quick ask at the pull request: no file meets it.
		no_files_match,
		/// [[BPR-2179]]. A condition of the greys kind is untrue;
		/// `quick_ask_row::Condition` is the one whose reason is given.
		condition,
	};
	[[nodiscard]] auto stable_name(quick_ask_reason aReason) noexcept -> std::string_view;

	/// \brief What a row's right end counts.
	enum class quick_ask_unit : std::uint8_t {
		none,
		commits,
		threads,
		files,
	};

	/// \brief One row of an Ask menu.
	struct quick_ask_row
	{
		std::string    Id;
		std::string    Label;
		prompt_scope   Scope   = prompt_scope::pull_request;
		prompt_action  Action  = prompt_action::none;
		prompt_subject Subject = prompt_subject::pull_request;
		prompt_result  Result  = prompt_result::answer;
		bool           Enabled = true;
		/// Why it is greyed; `none` while enabled.
		quick_ask_reason Reason = quick_ask_reason::none;
		/// Owner, 2026-11-14: "a plain click queues it. We might not have set
		/// up the agent yet or we might be running other things already." A
		/// row the agent's state alone holds back stays enabled and says what
		/// it will wait for: `agent_not_set_up` or `agent_busy`.
		quick_ask_reason Waits = quick_ask_reason::none;
		/// What a press reads: "18 commits", "12 threads".
		std::uint32_t  Count = 0U;
		quick_ask_unit Unit  = quick_ask_unit::none;
		/// A wider scope asks once for each: the threads, or the files, a
		/// press runs on, in the pull request's order.
		std::vector<std::string> Each;
		/// [[BPR-2184]] (review B1). A Was this addressed? over more threads
		/// than one ask carries (`maximum_addressed_threads`): `Each` and
		/// `Count` are exactly the threads a press sends, and this is how many
		/// more were left out.
		std::uint32_t Omitted = 0U;
		/// [[BPR-2179]]. The untrue condition a `condition` row gives the
		/// reason of.
		std::optional<prompt_condition> Condition;

		auto operator<=>(const quick_ask_row&) const = default;
	};

	struct quick_ask_section
	{
		prompt_scope               Scope = prompt_scope::pull_request;
		std::vector<quick_ask_row> Rows;

		auto operator<=>(const quick_ask_section&) const = default;
	};

	/// \brief An Ask menu: its sections in order (an empty section is not
	/// listed), and the quick asks not listed with why.
	struct quick_ask_menu
	{
		std::vector<quick_ask_section> Sections;
		std::vector<prompt_withheld>   Hidden;

		auto operator<=>(const quick_ask_menu&) const = default;
	};

	/// \brief Decides `aAnchor`'s menu from the macros in the reviewer's order.
	///
	/// \details Only macros that are on, valid, Quick ask and on the scope.
	/// Within a section the action rows lead, then the rest in order. A
	/// scope's subject absent (no file, no thread, an unmet implied need or a
	/// condition) is not listed; one present that cannot run is greyed.
	[[nodiscard]] auto decide_quick_asks(std::span<const prompt_macro> aOrdered, const quick_ask_facts& aFacts, quick_ask_anchor aAnchor) -> quick_ask_menu;

	/// \brief The row named `aId` at `aScope`, decided again at a press: a
	/// press acts on the facts it is made under.
	[[nodiscard]] auto find_quick_ask(const quick_ask_menu& aMenu, std::string_view aId, prompt_scope aScope) -> const quick_ask_row*;

	/// \brief [[BPR-2181]] (AC13, Prompts review B1). What a chat shows when
	/// its suggested prompts are decided: the Agent tab, or a tour part's side
	/// chat. A chat says only what it shows; `chat_prompt_facts` makes the
	/// facts, with the review's, outside the chat.
	struct prompt_chat_view
	{
		prompt_place Place = prompt_place::agent_tab;
		/// The conversation the Agent tab is about, by identity, and whether
		/// it takes replies.
		std::optional<std::string> Thread;
		std::optional<bool>        TakesReplies;
		std::optional<std::string> OpenFile;
		/// One-based.
		std::optional<prompt_line_range> Lines;
		bool                             ChatEmpty = true;
		/// A tour chat's own part, and the part where tour text is selected.
		std::optional<prompt_tour_part> TourPart;
		std::optional<prompt_tour_part> Selection;
		/// RFC-BPR-0119 ([[BPR-2080]]). The check the Agent tab's chip
		/// names, by identity: only its own prompts are offered.
		std::optional<std::string> Check;

		auto operator<=>(const prompt_chat_view&) const = default;
	};

	/// \brief A chat's decided offers: its chips and More, and every offer a
	/// press may name (a prompt on an Ask menu only is no chip, but a press
	/// from the menu still sends it, [[BPR-2179]]).
	struct chat_prompts
	{
		std::vector<prompt_offer> Chips;
		std::vector<prompt_offer> More;
		std::vector<prompt_offer> Pressable;

		auto operator<=>(const chat_prompts&) const = default;
	};

	/// \brief The facts a chat's prompts are decided against: the review's
	/// (pushes since my review, the open file's threads, the conversation's
	/// own) with what the chat shows.
	[[nodiscard]] auto chat_prompt_facts(const quick_ask_facts& aFacts, const prompt_chat_view& aView) -> prompt_facts;

	/// \brief A chat's offers from the placed macros.
	[[nodiscard]] auto decide_chat_prompts(std::span<const prompt_macro> aPlaced, const prompt_facts& aFacts) -> chat_prompts;

	/// \brief [[BPR-2148]], RFC-BPR-0125 AC23 (Q6). Where a prompt's name is
	/// being typed: `/p`, a space and the words after it, up to the cursor.
	struct prompt_name_completion_context
	{
		/// The slash of `/p `: what a choice replaces runs from here to the
		/// cursor.
		std::size_t Begin = 0U;
		/// What was typed after `/p `, as typed.
		std::string Words;

		auto operator<=>(const prompt_name_completion_context&) const = default;
	};

	/// \brief The longest run of words after `/p ` still read as a name.
	inline constexpr std::size_t maximum_prompt_name_words_bytes = 80U;

	/// \brief The prompt name being typed at a cursor: the nearest `/p ` on
	/// the cursor's line whose slash begins a word (the text's start, or
	/// after a space, tab, line break or `(`, `[`, `"` or `'`), with at most
	/// `maximum_prompt_name_words_bytes` after it. Nothing for `/p` without
	/// its space, which `skill_completion_at` reads as a skill.
	[[nodiscard]] auto prompt_name_completion_at(std::string_view aText, std::size_t aCursor) -> std::optional<prompt_name_completion_context>;

	/// \brief The offers whose name matches `aWords`, in their order, as
	/// indexes into `aOffers`: every typed word starts a word of the name
	/// (ASCII case folded; a word is a run of letters and digits, any byte
	/// past ASCII a letter). No words keep every offer.
	[[nodiscard]] auto complete_prompt_names(std::string_view aWords, std::span<const prompt_offer> aOffers) -> std::vector<std::size_t>;

	/// \brief [[BPR-2181]] (AC13). The decided expansion of an ordinary
	/// quick ask pressed, for one of the threads or files it runs
	/// on (`aItem`, empty for its own subject): what its queued input carries,
	/// so a release sends it as decided at the press. None when it no longer
	/// applies.
	[[nodiscard]] auto decide_quick_ask_prompt(const prompt_macro& aMacro, const quick_ask_facts& aFacts, std::string_view aItem) -> std::optional<prompt_offer>;

	/// \brief [[BPR-2248]]. One row of the Commits selection menu: a prompt
	/// placed there, and what a press sends.
	struct commit_ask_row
	{
		std::string   Id;
		std::string   Label;
		prompt_result Result  = prompt_result::answer;
		bool          Enabled = true;
		/// The untrue condition a disabled row gives the reason of; none when
		/// the selection itself refuses (`commit_asks::Refusal`).
		std::optional<prompt_condition> Condition;
		/// What it waits for while enabled: `agent_not_set_up` or `agent_busy`.
		quick_ask_reason Waits = quick_ask_reason::none;
		/// What a press sends, its commits named; none while disabled.
		std::optional<prompt_offer> Offer;

		auto operator<=>(const commit_ask_row&) const = default;
	};

	/// \brief [[BPR-2248]]. The Commits selection menu's agent rows.
	struct commit_asks
	{
		std::vector<commit_ask_row> Rows;
		/// Why the selection cannot be asked about; every row is disabled.
		commit_selection_refusal Refusal = commit_selection_refusal::none;

		auto operator<=>(const commit_asks&) const = default;
	};

	/// \brief [[BPR-2248]]. Decides the Commits selection menu from the placed
	/// prompts in order: only the copies on `prompt_surface::commits_menu`,
	/// decided against the pull request's facts with `aCommits` (full IDs,
	/// oldest first) as the selection. A prompt whose conditions do not hold
	/// is hidden or disabled as it says; one that is off, invalid or needs
	/// anything but commits is not listed. A selection refused by
	/// `aRefusal` disables every row.
	[[nodiscard]] auto decide_commit_asks(std::span<const prompt_macro> aPlaced, const quick_ask_facts& aFacts, const std::vector<std::string>& aCommits, commit_selection_refusal aRefusal)
		-> commit_asks;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_QUICK_ASK_HPP
