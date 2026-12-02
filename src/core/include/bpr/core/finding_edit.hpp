#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FINDING_EDIT_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FINDING_EDIT_HPP

#include "bpr/core/agent_finding_card_memory.hpp"
#include "bpr/core/agent_report.hpp"
#include "bpr/core/filtered_comment.hpp"

#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/// \file
/// \brief [[BPR-2465]] (owner, 2026-12-01: "I opened the chat for that finding
/// and asked it to retarget to comment to line M. And it said it couldn't do
/// that. Furthermore I think it's silly that chat about a finding can only
/// update the comment and not the report finding itself ... findings should
/// be able to be moved as a result even.").
///
/// \details A report's finding and its draft comment can be changed from the
/// finding's chat: the finding's label (its severity or kind), title,
/// explanation and place, and the comment's words and place. The agent only
/// proposes, in a `bpr-finding-edit` block the core reads; the core plans the
/// proposal against the finding as it stands, judges the place it names (a
/// file of the pull request, a line the head has, whether GitHub attaches a
/// comment there by the placement rules the drafts use), and decides what an
/// Apply changes. The person applies or discards, for the finding, its
/// comment or both.
///
/// The agent's own text is never rewritten: what a person applied is kept
/// apart as a `finding_edit_record` over the stored answer, so the report
/// says the finding was moved or edited and the original comes back when the
/// record is dropped. Pure; nothing here reads a store, a file or a diff.
namespace bpr::core {
	/// \brief The opening fence line of the block an agent proposes a change in.
	inline constexpr std::string_view finding_edit_fence = "```bpr-finding-edit";
	/// \brief The schema the block's JSON object names.
	inline constexpr std::string_view finding_edit_schema = "bpr.finding-edit.v1";
	/// \brief The most bytes the block's JSON may be.
	inline constexpr std::size_t maximum_finding_edit_block_bytes = 256U * 1024U;
	/// \brief The bounds of what a finding holds.
	inline constexpr std::size_t maximum_finding_edit_label_bytes   = 128U;
	inline constexpr std::size_t maximum_finding_edit_title_bytes   = 1024U;
	inline constexpr std::size_t maximum_finding_edit_body_bytes    = 16U * 1024U;
	inline constexpr std::size_t maximum_finding_edit_comment_bytes = 64U * 1024U;
	inline constexpr std::size_t maximum_finding_edit_path_bytes    = 4096U;
	/// \brief The most findings whose edits are kept; the least recently
	/// changed go first.
	inline constexpr std::size_t maximum_remembered_finding_edits = 1024U;

	/// \brief Where a finding or its comment is: a file and its lines at the
	/// head, one-based and inclusive. Zero lines names the file; an empty
	/// path, the pull request.
	struct finding_place
	{
		std::string   Path;
		std::uint32_t First = 0U;
		std::uint32_t Last  = 0U;

		auto operator<=>(const finding_place&) const = default;
	};

	/// \brief Whether a place is well formed: a bounded path, lines in order,
	/// and no lines without a path.
	[[nodiscard]] auto valid(const finding_place& aPlace) noexcept -> bool;
	/// \brief A place as a report writes it: `src/a.cpp:12-13`, `src/a.cpp:12`,
	/// `src/a.cpp`; empty for the pull request.
	[[nodiscard]] auto finding_place_text(const finding_place& aPlace) -> std::string;

	/// \brief What an Apply changes.
	enum class finding_edit_scope : std::uint8_t {
		/// The finding in the report and its comment together: the default.
		finding_and_comment,
		/// Only the finding in the report.
		finding,
		/// Only its comment: the suggested comment, and the draft made from it.
		comment,
	};
	inline constexpr std::size_t finding_edit_scope_count = 3U;
	static_assert(static_cast<std::size_t>(finding_edit_scope::comment) + 1U == finding_edit_scope_count, "finding_edit_scope_count must cover every scope");
	[[nodiscard]] auto stable_name(finding_edit_scope aScope) noexcept -> std::string_view;

	/// \brief A finding and its comment as they stand.
	struct finding_content
	{
		/// Its Conventional Comments label, which carries its severity and
		/// kind: "issue (blocking)", "nitpick".
		std::string Label;
		std::string Title;
		/// Its explanation in the report, Markdown kept.
		std::string   Body;
		finding_place Place;
		/// The comment a draft starts from.
		std::string Comment;
		/// Where that comment goes; the finding's place unless the person
		/// moved only one of them.
		finding_place CommentPlace;

		auto operator==(const finding_content&) const -> bool = default;
	};

	/// \brief What an agent proposed, as its block gave it: an absent member
	/// leaves that part as it is.
	struct finding_edit_request
	{
		/// The new place. An empty path keeps the finding's file.
		std::optional<finding_place>      Place;
		std::optional<std::string>        Label;
		std::optional<std::string>        Title;
		std::optional<std::string>        Body;
		std::optional<std::string>        Comment;
		std::optional<finding_edit_scope> Scope;

		auto operator==(const finding_edit_request&) const -> bool = default;
	};

	enum class finding_edit_block : std::uint8_t {
		/// The answer has no `bpr-finding-edit` block: it is all prose.
		absent,
		/// One block whose JSON object follows the schema.
		complete,
		/// A block that is not one such object: cut short, another schema, a
		/// member of the wrong kind or beyond its bound.
		unreadable,
	};
	[[nodiscard]] auto stable_name(finding_edit_block aBlock) noexcept -> std::string_view;

	/// \brief One answer split into what the chat shows and what it proposes.
	struct finding_edit_answer
	{
		finding_edit_block Block = finding_edit_block::absent;
		/// The answer without the block, trimmed.
		std::string                         Prose;
		std::optional<finding_edit_request> Request;

		auto operator==(const finding_edit_answer&) const -> bool = default;
	};

	/// \brief Reads the last `bpr-finding-edit` block of `aAnswer`: a fence
	/// line, one JSON object (`{"schema":"bpr.finding-edit.v1", ...}` with any
	/// of `path`, `first_line`, `last_line`, `applies_to`, `label`, `title`,
	/// `explanation`, `comment`) and the closing fence or the answer's end.
	/// A JSON string holds no raw line break, so the first fence line after
	/// the opening closes the block whatever the strings hold. Linear.
	[[nodiscard]] auto read_finding_edit_answer(std::string_view aAnswer) -> finding_edit_answer;

	/// \brief What the host knows of the file a place names.
	struct finding_target_facts
	{
		/// The file is one the pull request changes at its head.
		bool FileInPullRequest = false;
		/// GitHub's own diff of the file is being read: the answer comes.
		bool Reading = false;
		/// The merge base to the head, once read and compared; absent when it
		/// is not known (still being read, no merge base named, not text).
		std::optional<line_correspondence> BaseToHead;

		auto operator==(const finding_target_facts&) const -> bool = default;
	};

	enum class finding_target_standing : std::uint8_t {
		/// GitHub attaches a line comment there.
		attachable,
		/// The line is in the file but outside the pull request's changes:
		/// the finding moves, and its draft shows the warning with its fixes
		/// ([[BPR-2454]]).
		unattachable,
		/// The place names the file and no line: kept as a file's finding.
		file,
		/// The file is in the pull request, but its lines are not known: the
		/// line is checked when a draft is made there.
		unverified,
		/// The file's lines are being read; Apply waits for them.
		reading,
		/// Not a place a finding can go, and why.
		refused,
	};
	[[nodiscard]] auto stable_name(finding_target_standing aStanding) noexcept -> std::string_view;

	enum class finding_target_refusal : std::uint8_t {
		none,
		/// The place is malformed, or names no file.
		bad_place,
		/// The pull request does not change that file at its head.
		not_in_pull_request,
		/// The file at the head has no such line.
		no_such_line,
	};
	[[nodiscard]] auto stable_name(finding_target_refusal aRefusal) noexcept -> std::string_view;

	/// \brief A place, judged.
	struct finding_target_verdict
	{
		finding_target_standing Standing = finding_target_standing::unverified;
		finding_target_refusal  Refusal  = finding_target_refusal::none;
		/// How many lines the file has at the head, when known.
		std::uint32_t HeadLines = 0U;
		/// What the placement rule said of the lines, when they are known.
		github_diff_placement Placement = github_diff_placement::unknown;
		/// The nearest line GitHub takes a comment on, one-based, when the
		/// place is unattachable and one is near
		/// (`nearest_commentable_line_distance`).
		std::optional<std::uint32_t> Nearest;

		/// \brief Whether an Apply may go ahead to this place.
		[[nodiscard]] auto applies() const noexcept -> bool { return Standing != finding_target_standing::refused && Standing != finding_target_standing::reading; }

		auto operator==(const finding_target_verdict&) const -> bool = default;
	};

	/// \brief Judges a place at the head: the file must be the pull request's
	/// and the lines must be the file's; then `place_on_github_diff` says
	/// whether GitHub attaches a comment there. An unattachable line is not
	/// refused: the person may still want the finding there, and the draft's
	/// own warning offers Move, Place nearby and Post on file.
	[[nodiscard]] auto judge_finding_target(const finding_place& aPlace, const finding_target_facts& aFacts) -> finding_target_verdict;

	/// \brief Which parts a proposal changes.
	struct finding_edit_changes
	{
		bool Place   = false;
		bool Label   = false;
		bool Title   = false;
		bool Body    = false;
		bool Comment = false;

		[[nodiscard]] auto any() const noexcept -> bool { return Place || Label || Title || Body || Comment; }
		/// \brief Something of the finding in the report changes.
		[[nodiscard]] auto finding() const noexcept -> bool { return Place || Label || Title || Body; }
		/// \brief Something of its comment changes.
		[[nodiscard]] auto comment() const noexcept -> bool { return Place || Comment; }

		auto operator==(const finding_edit_changes&) const -> bool = default;
	};

	/// \brief Why a proposal was not made, or an Apply did nothing.
	enum class finding_edit_refusal : std::uint8_t {
		none,
		/// The block could not be read.
		unreadable,
		/// The proposal is the finding as it stands.
		nothing_changes,
		/// A part is longer than a finding keeps.
		too_long,
		/// The place is malformed.
		bad_place,
		/// The Apply names a proposal that is not the one shown.
		stale,
		/// There is no proposal to apply.
		no_proposal,
		/// The scope chosen changes nothing of this proposal.
		nothing_chosen,
		/// The finding changed since the proposal was made.
		target_changed,
		/// The pull request does not change the file at its head.
		not_in_pull_request,
		/// The file at the head has no such line.
		no_such_line,
		/// The file's lines are still being read.
		reading,
	};
	inline constexpr std::size_t finding_edit_refusal_count = 12U;
	static_assert(static_cast<std::size_t>(finding_edit_refusal::reading) + 1U == finding_edit_refusal_count, "finding_edit_refusal_count must cover every refusal");
	[[nodiscard]] auto stable_name(finding_edit_refusal aRefusal) noexcept -> std::string_view;

	/// \brief A proposed change, waiting for Apply or Discard.
	struct finding_edit_proposal
	{
		/// The run that proposed it; what Apply and Discard name.
		std::uint64_t Id = 0U;
		/// The finding as it stood when the proposal was made: an Apply over
		/// anything else is refused.
		finding_content Before;
		/// The finding with every proposed change, the comment moved with it.
		finding_content      After;
		finding_edit_changes Changes;
		/// What the agent said the change applies to; both unless it said.
		finding_edit_scope Suggested = finding_edit_scope::finding_and_comment;
		/// The new place, judged; meaningful when `Changes.Place`.
		finding_target_verdict Target;
		/// The comment keeps a suggested change (`comment_suggestion_lines`)
		/// that was written for the lines it is moved away from.
		bool SuggestionMoves = false;

		auto operator==(const finding_edit_proposal&) const -> bool = default;
	};

	/// \brief A request planned: the proposal, or why it makes none.
	struct finding_edit_plan
	{
		finding_edit_refusal                 Refusal = finding_edit_refusal::none;
		std::optional<finding_edit_proposal> Proposal;

		auto operator==(const finding_edit_plan&) const -> bool = default;
	};
	/// \brief The proposal `aRequest` makes of `aCurrent`: each member given
	/// and different is a change, a new place moves the finding and its
	/// comment, and a place with no path keeps the finding's file.
	/// `aFacts` are the new place's (ignored when the place does not change).
	/// \returns The refusal for a request that changes nothing, a part beyond
	/// its bound or a malformed place. A place the judge refuses still makes
	/// a proposal, which says why it cannot be applied.
	[[nodiscard]] auto plan_finding_edit(const finding_content& aCurrent, const finding_edit_request& aRequest, std::uint64_t aId, const finding_target_facts& aFacts) -> finding_edit_plan;

	/// \brief The scopes a person can choose for these changes, the default
	/// first: both where the finding and the comment each change, else the
	/// one that does.
	[[nodiscard]] auto finding_edit_scopes(const finding_edit_changes& aChanges) -> std::vector<finding_edit_scope>;

	/// \brief What an Apply decided.
	struct finding_edit_application
	{
		finding_edit_refusal Refusal = finding_edit_refusal::none;
		finding_edit_scope   Scope   = finding_edit_scope::finding_and_comment;
		/// The finding and its comment once applied.
		finding_content Result;
		/// The finding in the report changes (and where it was).
		bool FindingChanged = false;
		/// The comment moves, and its words change.
		bool CommentMoved    = false;
		bool CommentReworded = false;
		/// The new place, judged with the facts as they are now.
		finding_target_verdict Target;

		auto operator==(const finding_edit_application&) const -> bool = default;
	};

	/// \brief Apply on `aProposal` for `aScope`. `aCurrent` is the finding as
	/// it stands now: an Apply over a finding that changed since the proposal
	/// was made is refused, so nothing is silently replaced. A move is judged
	/// again with `aFacts` and refused where the judge refuses or still reads.
	[[nodiscard]] auto apply_finding_edit(const finding_edit_proposal& aProposal, finding_edit_scope aScope, const finding_content& aCurrent, const finding_target_facts& aFacts) -> finding_edit_application;

	/// \brief What a person applied to one finding, over the agent's own
	/// text: an absent member is as the agent wrote it. Keyed as a finding's
	/// kept state is (`report_finding_key`): the findings block's or the
	/// report's digest and the finding's ordinal.
	struct finding_edit_record
	{
		agent_findings_digest        Findings{ };
		std::uint32_t                Ordinal = 0U;
		std::optional<std::string>   Label;
		std::optional<std::string>   Title;
		std::optional<std::string>   Body;
		std::optional<finding_place> Place;
		std::optional<std::string>   Comment;
		std::optional<finding_place> CommentPlace;

		/// \brief Nothing is changed: the finding is the agent's own.
		[[nodiscard]] auto empty() const noexcept -> bool { return !Label && !Title && !Body && !Place && !Comment && !CommentPlace; }

		auto operator<=>(const finding_edit_record&) const = default;
	};

	/// \brief Whether a record is within the bounds a store keeps.
	[[nodiscard]] auto valid(const finding_edit_record& aRecord) noexcept -> bool;
	/// \brief The record that makes `aOriginal` read as `aNow`: each part
	/// that differs, and nothing for a part put back as the agent wrote it.
	[[nodiscard]] auto finding_edit_record_of(const agent_findings_digest& aFindings, std::uint32_t aOrdinal, const finding_content& aOriginal, const finding_content& aNow) -> finding_edit_record;
	/// \brief `aOriginal` with `aRecord` over it.
	[[nodiscard]] auto edited_finding(const finding_content& aOriginal, const finding_edit_record& aRecord) -> finding_content;

	/// \brief How a finding differs from what the agent wrote.
	struct finding_history
	{
		/// The finding stands at another place; `From` is the agent's.
		bool          Moved = false;
		finding_place From;
		/// Its label, title or explanation was changed.
		bool Edited = false;
		/// Its comment goes somewhere other than where the finding stands
		/// (`CommentAt`): the reviewer moved only one of them.
		bool          CommentApart = false;
		finding_place CommentAt;
		/// Its comment's words were changed.
		bool CommentReworded = false;

		[[nodiscard]] auto any() const noexcept -> bool { return Moved || Edited || CommentApart || CommentReworded; }

		auto operator==(const finding_history&) const -> bool = default;
	};
	[[nodiscard]] auto finding_history_of(const finding_content& aOriginal, const finding_edit_record& aRecord) -> finding_history;
	/// \brief The history in a sentence, as the report says it under the
	/// finding: "Moved from line 3 by you.", "Moved from `src/b.cpp:3` and
	/// edited by you.", "Edited by you.", "Its comment was changed by you.",
	/// "Its comment goes on lines 14-15."; empty for none. `aNow` is where the
	/// finding stands.
	[[nodiscard]] auto finding_history_words(const finding_history& aHistory, const finding_place& aNow) -> std::string;

	/// \brief The edits of stored answers' findings, bounded to
	/// `maximum_remembered_finding_edits`.
	/// \details Deterministic: equal sequences of calls give equal contents.
	/// `remember` says whether the kept state changed, which is when the host
	/// writes it; an empty record is no record.
	class finding_edit_memory
	{
	public:
		/// \brief Keeps \p aRecord, or forgets the finding's edit when it is
		/// empty. An invalid record is not kept. \returns Whether anything
		/// kept changed.
		[[nodiscard]] auto remember(finding_edit_record aRecord) -> bool;
		/// \brief Records read back from a store, oldest first. A finding
		/// already remembered here before is newer and is not replaced.
		void adopt(const std::vector<finding_edit_record>& aRecords);
		/// \brief The finding's edit; empty when none is kept.
		[[nodiscard]] auto recall(const agent_findings_digest& aFindings, std::uint32_t aOrdinal) const -> finding_edit_record;
		/// \brief Every kept record, least recently changed first.
		[[nodiscard]] auto records() const -> std::vector<finding_edit_record>;
		[[nodiscard]] auto size() const noexcept -> std::size_t { return Records.size(); }

	private:
		using key = std::pair<agent_findings_digest, std::uint32_t>;
		struct entry
		{
			finding_edit_record Record;
			std::uint64_t       Changed = 0U;
		};
		void                 trim();
		std::uint64_t        NextChange = 0U;
		bool                 Adopted    = false;
		std::map<key, entry> Records;
		std::set<key>        Touched;
	};

	/// \brief A report item's own content, as the agent wrote it: its label,
	/// heading, the paragraphs of its body and its place, with the comment
	/// its keep action starts from (`report_finding::Comment`).
	[[nodiscard]] auto finding_content_of(const dressed_item& aItem, const report_finding& aFinding) -> finding_content;

	/// \brief One finding's edit as the report page draws it.
	struct report_item_edit
	{
		/// The finding's row in the report's menu.
		std::uint32_t   Outline = 0U;
		finding_content Now;
		finding_history History;

		auto operator==(const report_item_edit&) const -> bool = default;
	};

	/// \brief The report as it shows once findings were edited: an edited
	/// item wears its label (and the label's tone), title and place as they
	/// are now, and a changed explanation in place of its paragraphs, its
	/// quoted code and suggested change kept where they were. Everything else
	/// is as `aReport` has it, so the findings read from `aReport`
	/// (`report_findings`) still name the same items, and a tally of labels
	/// counts each item under its label now.
	[[nodiscard]] auto edit_report(dressed_report aReport, const std::vector<report_item_edit>& aEdits) -> dressed_report;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FINDING_EDIT_HPP
