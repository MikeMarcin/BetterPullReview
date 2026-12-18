#include "bpr/core/report_chats.hpp"

#include "bpr/core/chat_transcript.hpp"

#include <algorithm>
#include <set>
#include <string_view>
#include <utility>

namespace bpr::core {
	namespace {
		/// The first line of `aText` that says something outside a fenced
		/// block, its Markdown marks (a heading's hashes, a quote's bracket, a
		/// list's bullet, emphasis and code ticks) left out and its spaces run
		/// together.
		[[nodiscard]] auto first_line(const std::string_view aText) -> std::string
		{
			auto rest   = aText;
			auto fenced = false;
			while (!rest.empty()) {
				const auto end  = rest.find('\n');
				auto       line = rest.substr(0U, end);
				rest            = end == std::string_view::npos ? std::string_view{ } : rest.substr(end + 1U);
				// A fenced block is code, not what was said: its lines and its
				// fences are passed over.
				const auto start = line.find_first_not_of(" \t\r");
				if (start != std::string_view::npos && line.substr(start).starts_with("```")) {
					fenced = !fenced;
					continue;
				}
				if (start == std::string_view::npos || fenced) {
					continue;
				}
				line = line.substr(start);
				for (auto marked = true; marked && !line.empty();) {
					marked = false;
					if (line.front() == '#' || line.front() == '>') {
						line   = line.substr(1U);
						marked = true;
					} else if ((line.front() == '-' || line.front() == '*' || line.front() == '+') && line.size() > 1U && line[1] == ' ') {
						line   = line.substr(2U);
						marked = true;
					}
					const auto spaces = line.find_first_not_of(" \t");
					line              = spaces == std::string_view::npos ? std::string_view{ } : line.substr(spaces);
				}
				auto words = std::string{ };
				words.reserve(line.size());
				auto space = false;
				for (auto index = std::size_t{ 0U }; index < line.size(); ++index) {
					const auto character = line[index];
					if (character == '`' || ((character == '*' || character == '_') && index + 1U < line.size() && line[index + 1U] == character)) {
						index += character == '`' ? 0U : 1U;
						continue;
					}
					if (character == ' ' || character == '\t' || character == '\r') {
						space = !words.empty();
						continue;
					}
					if (space) {
						words += ' ';
						space = false;
					}
					words += character;
				}
				if (!words.empty()) {
					return words;
				}
			}
			return { };
		}

		/// `aText` within the excerpt's bound, ended on a whole UTF-8
		/// sequence, with an ellipsis where it was cut.
		[[nodiscard]] auto bounded_excerpt(std::string aText) -> std::string
		{
			if (aText.size() <= maximum_item_chat_excerpt_bytes) {
				return aText;
			}
			auto limit = maximum_item_chat_excerpt_bytes;
			while (limit > 0U && (static_cast<unsigned char>(aText[limit]) & 0xC0U) == 0x80U) {
				--limit;
			}
			aText.resize(limit);
			while (!aText.empty() && aText.back() == ' ') {
				aText.pop_back();
			}
			return aText + "\xE2\x80\xA6";
		}

		[[nodiscard]] auto has_chat(const item_chat_summary& aChat) -> bool { return aChat.Rounds != 0U || aChat.Phase != follow_up_phase::idle || aChat.Proposal; }
	} // namespace

	auto stable_name(const report_chat_kind aKind) noexcept -> std::string_view
	{
		switch (aKind) {
		case report_chat_kind::item:    return "item";
		case report_chat_kind::changes: return "changes";
		}
		return "item";
	}

	auto chat_excerpt(const std::string_view aText) -> std::string
	{
		return bounded_excerpt(first_line(aText));
	}

	auto summarize_item_chat(const follow_up_state& aState) -> item_chat_summary
	{
		auto summary     = item_chat_summary{ };
		summary.Key      = aState.Subject.Key;
		summary.Rounds   = aState.Rounds.size();
		summary.Phase    = aState.Phase;
		summary.Proposal = aState.Proposal.has_value() || aState.Edit.has_value();
		switch (aState.Phase) {
		case follow_up_phase::asking:
			summary.Excerpt      = first_line(aState.PendingQuestion);
			summary.ExcerptAsked = true;
			break;
		case follow_up_phase::proposing:
			summary.Excerpt      = aState.PendingApply ? follow_up_apply_words(*aState.PendingApply) : std::string{ };
			summary.ExcerptAsked = true;
			break;
		case follow_up_phase::idle:
			if (!aState.Rounds.empty()) {
				summary.Excerpt = first_line(aState.Rounds.back().Answer);
			}
			break;
		}
		summary.Excerpt = bounded_excerpt(std::move(summary.Excerpt));
		return summary;
	}

	auto plan_report_chats(const std::span<const report_chat_finding> aFindings, const std::span<const item_chat_summary> aChats) -> std::vector<report_chat_row>
	{
		auto rows   = std::vector<report_chat_row>{ };
		auto listed = std::set<std::string_view>{ };
		for (const auto& finding : aFindings) {
			if (finding.Key.empty() || !listed.insert(finding.Key).second) {
				continue;
			}
			const auto chat = std::ranges::find(aChats, finding.Key, &item_chat_summary::Key);
			if (chat == aChats.end() || !has_chat(*chat)) {
				continue;
			}
			auto activity = item_chat_activity::read;
			if (chat->Phase != follow_up_phase::idle) {
				activity = item_chat_activity::answering;
			} else if (chat->Proposal) {
				activity = item_chat_activity::proposal_waiting;
			} else if (chat->Rounds > finding.Seen) {
				activity = item_chat_activity::unread;
			}
			auto& row        = rows.emplace_back();
			row.Key          = finding.Key;
			row.Title        = finding.Title;
			row.Path         = finding.Path;
			row.First        = finding.First;
			row.Last         = finding.Last;
			row.Rounds       = chat->Rounds;
			row.Activity     = activity;
			row.Excerpt      = chat->Excerpt;
			row.ExcerptAsked = chat->ExcerptAsked;
			row.Kind         = finding.Kind;
		}
		return rows;
	}

	auto decide_report_chats_page(const bool aChatOpen, const std::size_t aRows) noexcept -> report_chats_page
	{
		if (aChatOpen) {
			return report_chats_page::chat;
		}
		return aRows == 0U ? report_chats_page::empty : report_chats_page::list;
	}
} // namespace bpr::core
