#include "bpr/core/replies_view.hpp"

#include <algorithm>
#include <limits>
#include <tuple>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto lower(const char aValue) noexcept -> char
		{
			return aValue >= 'A' && aValue <= 'Z' ? static_cast<char>(aValue - 'A' + 'a') : aValue;
		}

		/// Logins are compared as GitHub compares them: without case.
		[[nodiscard]] auto same_login(const std::string_view aLeft, const std::string_view aRight) noexcept -> bool
		{
			return !aLeft.empty() && aLeft.size() == aRight.size() && std::ranges::equal(aLeft, aRight, [](const char aA, const char aB) { return lower(aA) == lower(aB); });
		}

		/// A one-based number at the front of `aText`, consumed.
		[[nodiscard]] auto number(std::string_view& aText) noexcept -> std::optional<std::uint32_t>
		{
			auto value  = std::uint64_t{ 0U };
			auto digits = std::size_t{ 0U };
			while (!aText.empty() && aText.front() >= '0' && aText.front() <= '9' && digits < 10U) {
				value = value * 10U + static_cast<std::uint64_t>(aText.front() - '0');
				aText.remove_prefix(1U);
				++digits;
			}
			if (digits == 0U || value > std::numeric_limits<std::uint32_t>::max()) {
				return std::nullopt;
			}
			return static_cast<std::uint32_t>(value);
		}

		/// `@@ -a[,b] +c[,d] @@`: the first line of each side.
		[[nodiscard]] auto hunk_starts(std::string_view aLine) noexcept -> std::optional<std::pair<std::uint32_t, std::uint32_t>>
		{
			if (!aLine.starts_with("@@ -")) {
				return std::nullopt;
			}
			aLine.remove_prefix(4U);
			const auto left = number(aLine);
			if (!left) {
				return std::nullopt;
			}
			if (!aLine.empty() && aLine.front() == ',' && (aLine.remove_prefix(1U), !number(aLine))) {
				return std::nullopt;
			}
			if (!aLine.starts_with(" +")) {
				return std::nullopt;
			}
			aLine.remove_prefix(2U);
			const auto right = number(aLine);
			if (!right) {
				return std::nullopt;
			}
			return std::pair{ *left, *right };
		}

		[[nodiscard]] auto thread_key(const reply_view_entry& aEntry, const std::size_t aOrder)
		{
			// In the read first; then file, line (none after a line), the
			// read's order and the draft.
			return std::tuple{ !aEntry.ThreadRead, aEntry.Path, !aEntry.Line.has_value(), aEntry.Line.value_or(0U), aOrder, aEntry.Id.value() };
		}
	} // namespace

	auto patch_lines_at(const std::string_view aPatch, const bool aLeftSide, const std::uint32_t aLine, const std::uint32_t aCount) -> std::vector<reply_code_line>
	{
		auto lines = std::vector<reply_code_line>{ };
		if (aLine == 0U || aCount == 0U) {
			return lines;
		}
		auto       rest   = aPatch;
		auto       inHunk = false;
		auto       left   = std::uint32_t{ 0U };
		auto       right  = std::uint32_t{ 0U };
		auto       shown  = std::vector<reply_code_line>{ };
		const auto keep   = [&](const std::uint32_t aNumber, const std::string_view aText) -> bool {
			shown.push_back({ .Number = aNumber, .Text = std::string{ aText }, .Commented = aNumber == aLine });
			if (shown.size() > aCount) {
				shown.erase(shown.begin());
			}
			return aNumber == aLine;
		};
		while (!rest.empty()) {
			const auto end = rest.find('\n');
			auto       raw = rest.substr(0U, end);
			rest           = end == std::string_view::npos ? std::string_view{ } : rest.substr(end + 1U);
			if (raw.ends_with('\r')) {
				raw.remove_suffix(1U);
			}
			if (raw.starts_with("@@")) {
				const auto starts = hunk_starts(raw);
				if (!starts) {
					return lines;
				}
				inHunk = true;
				left   = starts->first;
				right  = starts->second;
				shown.clear();
				continue;
			}
			if (!inHunk || raw.empty() || raw.front() == '\\') {
				continue;
			}
			const auto kind = raw.front();
			const auto text = raw.substr(1U);
			auto       hit  = false;
			if (kind == ' ') {
				hit = keep(aLeftSide ? left : right, text);
				++left;
				++right;
			} else if (kind == '-') {
				if (aLeftSide) {
					hit = keep(left, text);
				}
				++left;
			} else if (kind == '+') {
				if (!aLeftSide) {
					hit = keep(right, text);
				}
				++right;
			} else {
				return lines;
			}
			if (hit) {
				return shown;
			}
		}
		return lines;
	}

	auto project_replies_view(const draft_roster& aRoster, const replies_view_facts& aFacts) -> replies_view
	{
		auto view  = replies_view{ };
		auto order = std::vector<std::size_t>{ };
		for (const auto& draft : aRoster.Entries) {
			if (draft.Standing != draft_standing::reply || !draft.ReplyToThread) {
				continue;
			}
			auto entry = reply_view_entry{
				.Id       = draft.Id,
				.Revision = draft.Revision,
				.Scope    = draft.Scope,
				.Thread   = *draft.ReplyToThread,
				.Body     = draft.Body,
				.HeldBack = draft.HeldBack,
				.Path     = draft.Path,
			};
			const auto thread = std::ranges::find(aFacts.Threads, entry.Thread, &feedback_thread_input::Id);
			auto       read   = std::numeric_limits<std::size_t>::max();
			if (thread != aFacts.Threads.end()) {
				read             = static_cast<std::size_t>(thread - aFacts.Threads.begin());
				entry.ThreadRead = true;
				entry.Path       = thread->Path;
				entry.Line       = thread->Line;
				entry.LeftSide   = thread->LeftSide;
				entry.FileLevel  = thread->FileLevel;
				entry.Outdated   = thread->Outdated;
				const auto first = std::ranges::find_if(thread->Posts, [](const feedback_post_input& aPost) { return !aPost.Deleted; });
				if (first != thread->Posts.end()) {
					entry.RaisedBy = first->Author;
				}
				// The latest comment not mine; the latest when all are mine.
				const feedback_post_input* answered = nullptr;
				for (const auto& post : thread->Posts) {
					if (post.Deleted) {
						continue;
					}
					if (!same_login(post.Author, aFacts.Viewer) || answered == nullptr || same_login(answered->Author, aFacts.Viewer)) {
						answered = &post;
					}
				}
				if (answered != nullptr) {
					entry.AnsweredAuthor = answered->Author;
					entry.AnsweredBody   = answered->Body;
				}
				if (entry.Line && !entry.FileLevel) {
					if (const auto patch = std::ranges::find(aFacts.Patches, entry.Path, &std::pair<std::string, std::string>::first); patch != aFacts.Patches.end()) {
						entry.Code = patch_lines_at(patch->second, entry.LeftSide, *entry.Line, reply_code_lines);
					}
				}
				const auto item = "thread:" + entry.Thread;
				if (const auto chosen = std::ranges::find(aFacts.Dispositions, item, &feedback_disposition_record::Item); chosen != aFacts.Dispositions.end()) {
					entry.Disposition = chosen->Disposition;
				}
			}
			if (entry.HeldBack) {
				++view.HeldBack;
			} else {
				++view.ToSend;
			}
			view.Entries.push_back(std::move(entry));
			order.push_back(read);
		}
		auto indices = std::vector<std::size_t>(view.Entries.size());
		for (std::size_t index = 0U; index < indices.size(); ++index) {
			indices[index] = index;
		}
		std::ranges::sort(indices, [&](const std::size_t aLeft, const std::size_t aRight) {
			return thread_key(view.Entries[aLeft], order[aLeft]) < thread_key(view.Entries[aRight], order[aRight]);
		});
		auto sorted = std::vector<reply_view_entry>{ };
		sorted.reserve(indices.size());
		for (const auto index : indices) {
			sorted.push_back(std::move(view.Entries[index]));
		}
		view.Entries = std::move(sorted);
		return view;
	}

	auto plan_reply_edit(const reply_view_entry& aEntry, std::string aBody) -> std::optional<revisioned_review_draft_command>
	{
		const auto blank = std::ranges::all_of(aBody, [](const char aValue) { return aValue == ' ' || aValue == '\t' || aValue == '\r' || aValue == '\n' || aValue == '\v' || aValue == '\f'; });
		if (blank || aBody == aEntry.Body || aBody.size() > maximum_shared_draft_body_bytes) {
			return std::nullopt;
		}
		return revisioned_review_draft_command{
			.Command          = { .Id = aEntry.Id, .Kind = review_draft_command_kind::edit, .Body = std::move(aBody) },
			.ExpectedRevision = aEntry.Revision,
			.Scope            = aEntry.Scope,
		};
	}

	auto plan_reply_held_back(const reply_view_entry& aEntry, const bool aHeldBack) -> std::optional<revisioned_review_draft_command>
	{
		if (aEntry.HeldBack == aHeldBack) {
			return std::nullopt;
		}
		auto command           = revisioned_review_draft_command{ .Command = { .Id = aEntry.Id, .Kind = review_draft_command_kind::edit, .Body = aEntry.Body }, .ExpectedRevision = aEntry.Revision, .Scope = aEntry.Scope };
		command.ChangeHeldBack = true;
		command.HeldBack       = aHeldBack;
		return command;
	}

	auto plan_reply_discard(const reply_view_entry& aEntry) -> revisioned_review_draft_command
	{
		return revisioned_review_draft_command{
			.Command          = { .Id = aEntry.Id, .Kind = review_draft_command_kind::discard, .Body = { } },
			.ExpectedRevision = aEntry.Revision,
			.Scope            = aEntry.Scope,
		};
	}
} // namespace bpr::core
