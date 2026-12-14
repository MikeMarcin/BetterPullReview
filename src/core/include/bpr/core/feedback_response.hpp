#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_RESPONSE_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_RESPONSE_HPP

/// \file
/// \brief RFC-BPR-0124 as amended by A8 ([[BPR-2112]]). Publish the response,
/// in order: the result page is the exact plan, and one press of Push and
/// post replies carries it out. Commit, push, observe the hosted head, post
/// each reply not held back, resolve what the author ticked, ask the ticked
/// reviewers again.
///
/// \details Pure decisions. The plan is built from what the window holds (the
/// read, the draft, the unsent replies, the worktree's status); the press
/// records it with every step in order; the host performs the next step and
/// settles it here. A commit, push or observation that fails stops the
/// response and posts nothing. A reply that fails leaves the earlier ones
/// posted and the later ones unsent; a lost answer marks its step unknown, and
/// nothing is sent again until GitHub has been read. Resuming runs only what
/// remains. Nothing here commits, pushes or talks to GitHub.

#include "bpr/core/feedback_items.hpp"
#include "bpr/core/feedback_response_record.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/thread_reply_carry.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::core {
	[[nodiscard]] auto stable_name(response_step_kind aKind) noexcept -> std::string_view;
	[[nodiscard]] auto stable_name(response_step_state aState) noexcept -> std::string_view;

	// --- The plan (AC01, AC03, AC05) ----------------------------------------------------

	/// \brief One unsent draft reply of the pull request, as the replies view lists it.
	struct response_reply_input
	{
		std::string   Thread;
		std::uint64_t Draft    = 0U;
		std::uint64_t Revision = 0U;
		std::string   Body;
		bool          HeldBack                                       = false;
		auto          operator<=>(const response_reply_input&) const = default;
	};

	/// \brief One reply as the plan will post it.
	struct response_reply
	{
		/// The feedback item (`thread:<id>`) the reply answers.
		std::string   Item;
		std::string   Thread;
		std::uint64_t Draft    = 0U;
		std::uint64_t Revision = 0U;
		/// The draft's words; posted as `response_reply_text` says.
		std::string Body;
		/// The item is to be fixed and the run changed something for it: the
		/// reply ends with the commit this press makes.
		bool Fixed = false;
		/// Held back: shown, and not posted.
		bool        HeldBack = false;
		std::string Seen;
		auto        operator<=>(const response_reply&) const = default;
	};

	/// \brief A tick box of the plan: a conversation to resolve, or a
	/// reviewer to ask again.
	struct response_choice
	{
		/// The conversation's thread identity, or the reviewer's login.
		std::string Name;
		bool        Ticked                                    = false;
		auto        operator<=>(const response_choice&) const = default;
	};

	/// \brief The exact, finite plan one press authorizes.
	struct response_plan
	{
		std::optional<response_commit> Commit;
		std::string                    Branch;
		/// Commits already on the branch that GitHub does not have.
		std::uint32_t Unpushed = 0U;
		/// Current local tip, also bound when there is no new commit.
		std::string                  Head;
		std::vector<response_reply>  Replies;
		std::vector<response_choice> Resolve;
		std::vector<response_choice> Rerequest;
		auto                         operator<=>(const response_plan&) const = default;
	};

	/// \brief What the window holds when the plan is built.
	struct response_facts
	{
		const feedback_source*                Source = nullptr;
		const feedback_list*                  List   = nullptr;
		const local_draft*                    Draft  = nullptr;
		std::span<const response_reply_input> Replies;
		std::string_view                      Subject;
		std::string_view                      Description;
		/// The paths the workflow's runs changed and the author did not revert.
		std::span<const std::string> RunFiles;
		/// [[BPR-2574]] On the hand-written route only the author's explicit
		/// selection supplies the paths. A Fix disposition then names this commit.
		bool Manual = false;
		/// Every uncommitted path of the worktree (`uncommitted_paths`).
		std::span<const std::string> Uncommitted;
		std::string_view             Branch;
		std::uint32_t                Unpushed = 0U;
		/// Current local tip, in full canonical hexadecimal form.
		std::string_view Head;
		/// The conversations the author ticked to resolve.
		std::span<const std::string> Resolve;
		/// The reviewers the author ticked; none takes the default.
		const std::vector<std::string>* Rerequest = nullptr;
	};

	/// \brief AC05. Re-request review's default: each reviewer whose latest
	/// review requested changes, in the read's order; never the author.
	[[nodiscard]] auto default_rerequest(const feedback_source& aSource) -> std::vector<std::string>;

	/// \brief The plan: the commit when a file the runs changed is still
	/// uncommitted, with every other uncommitted path named as left out; the
	/// push when there is a commit to make or one GitHub lacks; every unsent
	/// reply, held back or not; a box per listed conversation, none ticked
	/// unless the author ticked it; a box per reviewer who reviewed, ticked
	/// by default for those who requested changes.
	[[nodiscard]] auto plan_feedback_response(const response_facts& aFacts) -> response_plan;

	/// \brief Pushes and posts: Push and post replies, or Post replies when
	/// nothing is to be committed or pushed (P26).
	[[nodiscard]] auto response_pushes(const response_plan& aPlan) noexcept -> bool;
	/// \brief The plan sends something.
	[[nodiscard]] auto response_sends(const response_plan& aPlan) noexcept -> bool;

	/// \brief AC01. The plan's identity: equal plans have equal identities,
	/// and any change to the commit, the push, a reply's words or revision, a
	/// hold-back or a tick gives another.
	[[nodiscard]] auto feedback_response_identity(const response_plan& aPlan) -> std::string;

	/// \brief A reply as it is posted: the draft's words, and for a fixed
	/// item the commit this press made, added by the core.
	[[nodiscard]] auto response_reply_text(std::string_view aBody, bool aFixed, std::string_view aCommit) -> std::string;

	// --- The press and its steps (AC02 to AC05, AC08) -----------------------------------

	/// \brief The press: every step of the plan, in order, waiting. Commit,
	/// push and observe when the plan pushes; a reply per reply not held
	/// back; a resolution per ticked conversation; a request per ticked
	/// reviewer.
	[[nodiscard]] auto begin_feedback_response(const response_plan& aPlan, std::int64_t aNow) -> feedback_response_record;

	/// \brief The step to run next: the first waiting one, while none is
	/// running or failed.
	[[nodiscard]] auto next_response_step(const feedback_response_record& aRecord) noexcept -> std::optional<std::size_t>;
	/// \brief Marks a waiting step running.
	[[nodiscard]] auto start_response_step(feedback_response_record aRecord, std::size_t aStep) -> feedback_response_record;

	enum class response_outcome : std::uint8_t {
		done,
		/// Refused or failed, and known not to have happened.
		failed,
		/// The answer was lost: it may have happened.
		unknown,
	};
	[[nodiscard]] auto stable_name(response_outcome aOutcome) noexcept -> std::string_view;
	/// \brief Settles a running step. A failure, or a lost answer, stops the
	/// response: every later step that waits is not run. The commit's step
	/// done records the commit made (`aMade`).
	[[nodiscard]] auto settle_response_step(feedback_response_record aRecord, std::size_t aStep, response_outcome aOutcome, std::string aWhy, std::string aMade = { })
		-> feedback_response_record;

	enum class response_standing : std::uint8_t {
		/// Nothing pressed, or nothing to send.
		none,
		/// A step waits or runs.
		running,
		/// Every step is done.
		published,
		/// A step failed or its answer was lost; later steps were not run.
		stopped,
	};
	[[nodiscard]] auto stable_name(response_standing aStanding) noexcept -> std::string_view;
	[[nodiscard]] auto response_standing_of(const feedback_response_record& aRecord) noexcept -> response_standing;

	/// \brief A background refresh must not retire an in-flight reply,
	/// resolution or review request. The push's own head check still runs.
	[[nodiscard]] auto response_holds_reread(const feedback_response_record& aRecord) noexcept -> bool;

	/// \brief A step's answer was lost: GitHub must be read before resuming.
	[[nodiscard]] auto response_needs_read(const feedback_response_record& aRecord) noexcept -> bool;

	/// \brief The commit the response must push and observe.
	[[nodiscard]] auto response_head(const feedback_response_record& aRecord) noexcept -> std::string_view;

	/// Follow only the exact draft revisions carried by this push. The next
	/// step journals their new identities before any reply can be sent.
	void follow_response_replies(feedback_response_record& aRecord, std::string_view aHead, std::span<const thread_reply_carry> aCarried) noexcept;
	/// \brief Only a reply with an uncertain outcome can be reconciled from history.
	[[nodiscard]] auto response_reply_pending_read(const response_step& aStep) noexcept -> bool;
	/// \brief A newly read reviewer comment invalidates an approved reply.
	[[nodiscard]] auto response_thread_current(const response_step& aStep, std::span<const feedback_thread_input> aThreads) noexcept -> bool;

	/// \brief Match only a new comment after the approved conversation baseline.
	[[nodiscard]] auto observed_response_reply(const response_step& aStep, std::span<const feedback_thread_input> aThreads, std::string_view aViewer, std::string_view aMade) -> bool;
	/// \brief What a read of GitHub and of the worktree found, for resuming.
	struct response_observed
	{
		/// Exact PR tip from a newly accepted read. A Git remote alone cannot supply it.
		std::string PullRequestHead;
		/// The items whose reply GitHub has: the author's comment holding the
		/// step's words is in the conversation.
		std::vector<std::string> Replied;
		std::vector<std::string> Resolved;
		/// Reviewers whose review is requested now.
		std::vector<std::string> Requested;
		/// Each unsent draft, with its revision, thread and hold state. A
		/// reply whose draft is gone or whose words changed since the press
		/// (other than by the commit the press added) cannot be resumed.
		std::vector<response_reply_input> Drafts;
		auto                              operator<=>(const response_observed&) const = default;
	};

	enum class response_resume_refusal : std::uint8_t {
		/// Nothing to resume.
		nothing,
		/// An answer was lost and GitHub has not been read since.
		read_first,
		/// A reply was edited or discarded since the press: a new press.
		changed,
	};
	[[nodiscard]] auto stable_name(response_resume_refusal aRefusal) noexcept -> std::string_view;
	/// \brief AC04. Resuming a stopped response: what the read found done is
	/// done, without sending it again; every other step not done waits. Read
	/// first when an answer was lost; refused when a reply to send was
	/// changed since the press.
	[[nodiscard]] auto resume_feedback_response(feedback_response_record aRecord, const std::optional<response_observed>& aObserved)
		-> std::expected<feedback_response_record, response_resume_refusal>;

	// --- After publishing (AC06) --------------------------------------------------------

	/// \brief An item whose reply this response posted, with nothing new
	/// since: it reads Done, and returns as an item only when the reviewer
	/// comments again.
	[[nodiscard]] auto response_done(const local_draft& aDraft, const feedback_item& aItem) -> bool;
	/// \brief The list with every Done item taken from Items and Awaiting.
	[[nodiscard]] auto apply_feedback_response(feedback_list aList, const local_draft& aDraft) -> feedback_list;

	// --- On the draft ---------------------------------------------------------------------

	[[nodiscard]] auto valid(const feedback_response_record& aRecord) -> bool;
	[[nodiscard]] auto encode_feedback_response(const feedback_response_record& aRecord) -> std::string;
	[[nodiscard]] auto decode_feedback_response(std::string_view aText) -> std::optional<feedback_response_record>;
	/// \brief Keeps the response on the draft. Refused as `stale` against
	/// another version, `invalid` past a bound.
	[[nodiscard]] auto record_feedback_response(const local_draft& aDraft, std::uint64_t aExpectedVersion, feedback_response_record aRecord, std::int64_t aNow)
		-> std::expected<local_draft, draft_refusal>;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_RESPONSE_HPP
