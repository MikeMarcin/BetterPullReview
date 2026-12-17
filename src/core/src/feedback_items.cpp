#include "bpr/core/feedback_items.hpp"

#include "bpr/core/review_role.hpp"
#include "bpr/core/utf8.hpp"

#include <algorithm>
#include <array>
#include <utility>

namespace bpr::core {
	namespace {
		constexpr auto thread_prefix = std::string_view{ "thread:" };
		constexpr auto review_prefix = std::string_view{ "review:" };
		constexpr auto check_prefix  = std::string_view{ "check:" };

		constexpr auto answered = std::array{ feedback_disposition::fix, feedback_disposition::reply_only, feedback_disposition::wont_change, feedback_disposition::already_addressed };
		constexpr auto checked  = std::array{ feedback_disposition::fix, feedback_disposition::not_from_this_change };

		[[nodiscard]] auto has_text(const std::string_view aText) noexcept -> bool
		{
			return std::ranges::any_of(aText, [](const char aByte) { return aByte != ' ' && aByte != '\t' && aByte != '\n' && aByte != '\r'; });
		}

		[[nodiscard]] auto record_for(const std::span<const feedback_disposition_record> aRecords, const std::string_view aItem) -> const feedback_disposition_record*
		{
			const auto found = std::ranges::lower_bound(aRecords, aItem, std::less<>{ }, &feedback_disposition_record::Item);
			return found != aRecords.end() && found->Item == aItem ? &*found : nullptr;
		}

		[[nodiscard]] auto offered(const feedback_item_kind aKind, const feedback_disposition aDisposition) noexcept -> bool
		{
			return std::ranges::find(dispositions_for(aKind), aDisposition) != dispositions_for(aKind).end();
		}

		/// The disposition laid on an item, and whether something came after it.
		void lay_disposition(feedback_item& aItem, const std::span<const feedback_disposition_record> aRecords)
		{
			if (const auto* const record = record_for(aRecords, aItem.Id); record != nullptr && offered(aItem.Kind, record->Disposition)) {
				aItem.Disposition = record->Disposition;
				aItem.NewReply    = aItem.NewReply || record->Seen != aItem.Latest;
			}
		}

		/// The latest comment still there, and whether the author wrote one
		/// before it.
		struct thread_tail
		{
			const feedback_post_input* Latest       = nullptr;
			bool                       AuthorBefore = false;
		};
		[[nodiscard]] auto tail_of(const feedback_thread_input& aThread, const std::string_view aViewer) -> thread_tail
		{
			auto tail = thread_tail{ };
			for (const auto& post : aThread.Posts) {
				if (post.Deleted) {
					continue;
				}
				if (tail.Latest != nullptr && !aViewer.empty() && same_login(tail.Latest->Author, aViewer)) {
					tail.AuthorBefore = true;
				}
				tail.Latest = &post;
			}
			return tail;
		}

		[[nodiscard]] auto conversation_item(const feedback_thread_input& aThread, const std::size_t aIndex, const thread_tail& aTail) -> feedback_item
		{
			return feedback_item{
				.Kind     = feedback_item_kind::conversation,
				.Id       = std::string{ thread_prefix } + aThread.Id,
				.RaisedBy = aThread.Posts.empty() ? std::string{ } : aThread.Posts.front().Author,
				.Latest   = aTail.Latest == nullptr ? std::string{ } : aTail.Latest->Id,
				.Source   = aIndex,
				.Path     = aThread.Path,
				.Line     = aThread.Line ? aThread.Line : aThread.OriginalLine,
				.Outdated = aThread.Outdated,
				// The author replied in it and someone answered since.
				.NewReply = aTail.AuthorBefore,
			};
		}

		void select_conversations(const feedback_source& aSource, const std::span<const feedback_disposition_record> aRecords, feedback_list& aList)
		{
			for (std::size_t index = 0U; index < aSource.Threads.size(); ++index) {
				const auto& thread = aSource.Threads[index];
				if (thread.Resolved) {
					++aList.Resolved;
					continue;
				}
				const auto tail = tail_of(thread, aSource.Viewer);
				if (tail.Latest == nullptr) {
					continue;
				}
				auto item = conversation_item(thread, index, tail);
				if (!aSource.Viewer.empty() && same_login(tail.Latest->Author, aSource.Viewer)) {
					item.NewReply = false;
					aList.Awaiting.push_back(std::move(item));
					continue;
				}
				lay_disposition(item, aRecords);
				aList.Items.push_back(std::move(item));
			}
		}

		/// [[BPR-NNNN]] GitHub has no way to resolve a review, so one is
		/// settled when it has at least one conversation (a thread holding a
		/// comment it submitted) and every one of them is resolved. An
		/// outdated conversation still open keeps it; with the conversations
		/// not read, or none of its own, nothing settles it.
		[[nodiscard]] auto review_settled(const feedback_source& aSource, const std::string_view aReview) -> bool
		{
			if (!aSource.ThreadsRead || aReview.empty()) {
				return false;
			}
			auto conversations = false;
			for (const auto& thread : aSource.Threads) {
				if (std::ranges::none_of(thread.Posts, [aReview](const feedback_post_input& aPost) { return aPost.Review == aReview; })) {
					continue;
				}
				if (!thread.Resolved) {
					return false;
				}
				conversations = true;
			}
			return conversations;
		}

		void select_reviews(const feedback_source& aSource, const std::span<const feedback_disposition_record> aRecords, feedback_list& aList)
		{
			for (std::size_t index = 0U; index < aSource.Reviews.size(); ++index) {
				const auto& review = aSource.Reviews[index];
				const auto  asked  = review.Kind == feedback_review_kind::changes_requested || review.Kind == feedback_review_kind::commented;
				if (!asked || !has_text(review.Body) || (!aSource.Viewer.empty() && same_login(review.Author, aSource.Viewer)) || review_settled(aSource, review.Id)) {
					continue;
				}
				auto item = feedback_item{ .Kind = feedback_item_kind::review, .Id = std::string{ review_prefix } + review.Id, .RaisedBy = review.Author, .Latest = review.Id, .Source = index };
				lay_disposition(item, aRecords);
				aList.Items.push_back(std::move(item));
			}
		}

		void select_checks(const feedback_source& aSource, const std::span<const feedback_disposition_record> aRecords, feedback_list& aList)
		{
			for (std::size_t index = 0U; index < aSource.Checks.size(); ++index) {
				const auto& check = aSource.Checks[index];
				if (!check.Required || !check.Failed || check.Name.empty() || aSource.Head.empty() || check.Commit != aSource.Head) {
					continue;
				}
				auto item = feedback_item{ .Kind = feedback_item_kind::failed_check, .Id = std::string{ check_prefix } + check.Name, .Latest = check.Run, .Source = index };
				// One item per check, whatever its runs.
				if (std::ranges::find(aList.Items, item.Id, &feedback_item::Id) != aList.Items.end()) {
					continue;
				}
				lay_disposition(item, aRecords);
				aList.Items.push_back(std::move(item));
			}
		}
	} // namespace

	auto stable_name(const feedback_disposition aDisposition) noexcept -> std::string_view
	{
		switch (aDisposition) {
		case feedback_disposition::fix:                  return "fix";
		case feedback_disposition::reply_only:           return "reply_only";
		case feedback_disposition::wont_change:          return "wont_change";
		case feedback_disposition::already_addressed:    return "already_addressed";
		case feedback_disposition::not_from_this_change: return "not_from_this_change";
		}
		return "fix";
	}

	auto parse_feedback_disposition(const std::string_view aName) noexcept -> std::optional<feedback_disposition>
	{
		for (const auto disposition : { feedback_disposition::fix, feedback_disposition::reply_only, feedback_disposition::wont_change, feedback_disposition::already_addressed,
										feedback_disposition::not_from_this_change }) {
			if (stable_name(disposition) == aName) {
				return disposition;
			}
		}
		return std::nullopt;
	}

	auto stable_name(const feedback_item_kind aKind) noexcept -> std::string_view
	{
		switch (aKind) {
		case feedback_item_kind::conversation: return "conversation";
		case feedback_item_kind::review:       return "review";
		case feedback_item_kind::failed_check: return "failed_check";
		}
		return "conversation";
	}

	auto feedback_item_kind_of(const std::string_view aItem) noexcept -> std::optional<feedback_item_kind>
	{
		for (const auto& [prefix, kind] : { std::pair{ thread_prefix, feedback_item_kind::conversation }, std::pair{ review_prefix, feedback_item_kind::review },
											std::pair{ check_prefix, feedback_item_kind::failed_check } }) {
			if (aItem.size() > prefix.size() && aItem.starts_with(prefix)) {
				return kind;
			}
		}
		return std::nullopt;
	}

	auto dispositions_for(const feedback_item_kind aKind) noexcept -> std::span<const feedback_disposition>
	{
		return aKind == feedback_item_kind::failed_check ? std::span<const feedback_disposition>{ checked } : std::span<const feedback_disposition>{ answered };
	}

	auto feedback_belongs_to(const feedback_source& aSource, const local_draft_association& aPull) -> bool
	{
		return !aSource.Host.empty() && aSource.Number != 0U && aSource.Number == aPull.Number && same_login(aSource.Host, aPull.Host)
			&& same_login(aSource.Repository, aPull.Owner + "/" + aPull.Name);
	}

	auto select_feedback_items(const feedback_source& aSource, const std::span<const feedback_disposition_record> aDispositions) -> feedback_list
	{
		auto list        = feedback_list{ };
		list.ThreadsRead = aSource.ThreadsRead;
		if (aSource.ThreadsRead) {
			select_conversations(aSource, aDispositions, list);
		}
		select_reviews(aSource, aDispositions, list);
		select_checks(aSource, aDispositions, list);
		return list;
	}

	auto valid_feedback_dispositions(const std::span<const feedback_disposition_record> aRecords) -> bool
	{
		if (aRecords.size() > maximum_feedback_dispositions || !std::ranges::is_sorted(aRecords, { }, &feedback_disposition_record::Item)) {
			return false;
		}
		const auto* previous = static_cast<const feedback_disposition_record*>(nullptr);
		for (const auto& record : aRecords) {
			const auto kind = feedback_item_kind_of(record.Item);
			if (!kind || !offered(*kind, record.Disposition) || record.Item.size() > maximum_feedback_identity_bytes || record.Seen.size() > maximum_feedback_identity_bytes
				|| !utf8::valid(record.Item) || !utf8::valid(record.Seen) || (previous != nullptr && previous->Item == record.Item)) {
				return false;
			}
			previous = &record;
		}
		return true;
	}

	auto set_feedback_disposition(const local_draft& aDraft, const std::uint64_t aExpectedVersion, std::string aItem, const std::optional<feedback_disposition> aDisposition,
								  std::string aSeen, const std::int64_t aNow) -> std::expected<local_draft, draft_refusal>
	{
		if (aDraft.Version != aExpectedVersion) {
			return std::unexpected{ draft_refusal::stale };
		}
		const auto kind = feedback_item_kind_of(aItem);
		if (!kind || (aDisposition && !offered(*kind, *aDisposition)) || aItem.size() > maximum_feedback_identity_bytes || aSeen.size() > maximum_feedback_identity_bytes
			|| !utf8::valid(aItem) || !utf8::valid(aSeen)) {
			return std::unexpected{ draft_refusal::invalid };
		}
		auto draft = aDraft;
		++draft.Version;
		draft.Updated   = std::max(draft.Updated, aNow);
		auto&      kept = draft.Feedback;
		const auto at   = std::ranges::lower_bound(kept, aItem, std::less<>{ }, &feedback_disposition_record::Item);
		const auto here = at != kept.end() && at->Item == aItem;
		if (!aDisposition) {
			if (here) {
				kept.erase(at);
			}
			return draft;
		}
		if (here) {
			at->Disposition = *aDisposition;
			at->Seen        = std::move(aSeen);
			return draft;
		}
		if (kept.size() >= maximum_feedback_dispositions) {
			return std::unexpected{ draft_refusal::invalid };
		}
		kept.insert(at, feedback_disposition_record{ .Item = std::move(aItem), .Disposition = *aDisposition, .Seen = std::move(aSeen) });
		return draft;
	}

	auto feedback_item_anchor_of(const feedback_thread_input& aThread, const std::string_view aHead) -> std::optional<feedback_item_anchor>
	{
		if (aThread.FileLevel || aThread.LeftSide || aThread.Path.empty()) {
			return std::nullopt;
		}
		auto anchor = feedback_item_anchor{ .Item = std::string{ thread_prefix } + aThread.Id, .Path = aThread.Path };
		if (!aThread.OriginalCommit.empty() && aThread.OriginalLine && *aThread.OriginalLine > 0U) {
			anchor.Commit = aThread.OriginalCommit;
			anchor.Last   = *aThread.OriginalLine;
			anchor.First  = aThread.OriginalStartLine && *aThread.OriginalStartLine > 0U && *aThread.OriginalStartLine <= anchor.Last ? *aThread.OriginalStartLine : anchor.Last;
			return anchor;
		}
		// The read did not name the comment's commit: GitHub's line on the
		// head, while GitHub still places it there.
		if (aThread.Outdated || !aThread.Line || *aThread.Line == 0U || aHead.empty()) {
			return std::nullopt;
		}
		anchor.Commit = std::string{ aHead };
		anchor.First  = *aThread.Line;
		anchor.Last   = *aThread.Line;
		return anchor;
	}

	auto stable_name(const feedback_place_state aState) noexcept -> std::string_view
	{
		switch (aState) {
		case feedback_place_state::placed:        return "placed";
		case feedback_place_state::lines_changed: return "lines_changed";
		case feedback_place_state::ambiguous:     return "ambiguous";
		case feedback_place_state::file_removed:  return "file_removed";
		case feedback_place_state::unread:        return "unread";
		}
		return "unread";
	}

	auto place_feedback(const feedback_item_anchor& aAnchor, const std::optional<std::string>& aReviewerFile, const std::uint64_t aCandidate, const local_file_reading& aCandidateFile)
		-> feedback_placement
	{
		auto placement = feedback_placement{ .Item = aAnchor.Item, .Candidate = aCandidate, .ReviewerFirst = aAnchor.First, .ReviewerLast = aAnchor.Last };
		if (!aReviewerFile || aAnchor.First == 0U || aAnchor.Last < aAnchor.First) {
			return placement;
		}
		auto excerpt = local_excerpt(*aReviewerFile, aAnchor.First, aAnchor.Last);
		if (!excerpt || excerpt->empty() || excerpt->size() > maximum_local_excerpt_bytes) {
			return placement;
		}
		placement.ReviewerLines = *excerpt;
		// Never the candidate's own ordinal: the lines are always compared.
		const auto binding = local_source_binding{ .Candidate = 0U, .Path = aAnchor.Path, .Side = diff_side::right, .FirstLine = aAnchor.First, .LastLine = aAnchor.Last, .Excerpt = std::move(*excerpt) };
		const auto landed  = correspond(binding, aCandidate == 0U ? 1U : aCandidate, aCandidateFile);
		switch (landed.Correspondence) {
		case local_correspondence::exact:
			placement.State = feedback_place_state::placed;
			placement.First = landed.FirstLine;
			placement.Last  = landed.LastLine;
			break;
		case local_correspondence::changed:     placement.State = feedback_place_state::lines_changed; break;
		case local_correspondence::ambiguous:   placement.State = feedback_place_state::ambiguous; break;
		case local_correspondence::missing:     placement.State = feedback_place_state::file_removed; break;
		case local_correspondence::unavailable: placement.State = feedback_place_state::unread; break;
		}
		return placement;
	}
} // namespace bpr::core
