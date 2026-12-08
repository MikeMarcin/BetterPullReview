#include "bpr/core/local_draft_self_review.hpp"

#include "bpr/core/returning_review.hpp"
#include "bpr/core/utf8.hpp"

#include <algorithm>
#include <ranges>
#include <string>
#include <utility>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto counted(const std::size_t aCount, const std::string_view aOne, const std::string_view aMany) -> std::string
		{
			return std::to_string(aCount) + " " + std::string{ aCount == 1U ? aOne : aMany };
		}

		[[nodiscard]] auto blank(const std::string_view aText) noexcept -> bool
		{
			return std::ranges::all_of(aText, [](const char aByte) { return aByte == ' ' || aByte == '\t' || aByte == '\n' || aByte == '\r'; });
		}

		/// A Local comment holds plain text: a control byte other than a line
		/// break or a tab becomes a space, and the text keeps to its bound on
		/// a character's boundary.
		[[nodiscard]] auto comment_text(std::string aText) -> std::string
		{
			for (auto& byte : aText) {
				const auto value = static_cast<unsigned char>(byte);
				if ((value < 0x20U && byte != '\n' && byte != '\t') || value == 0x7FU) {
					byte = ' ';
				}
			}
			if (aText.size() > maximum_local_draft_note_bytes) {
				auto cut = maximum_local_draft_note_bytes;
				while (cut > 0U && (static_cast<unsigned char>(aText[cut]) & 0xC0U) == 0x80U) {
					--cut;
				}
				aText.resize(cut);
			}
			if (!utf8::valid(aText)) {
				return { };
			}
			return aText;
		}

		[[nodiscard]] auto place_of(const std::string_view aPath, const std::uint32_t aFirst, const std::uint32_t aLast) -> std::string
		{
			if (aPath.empty()) {
				return "the whole change";
			}
			auto place = std::string{ aPath };
			if (aFirst != 0U) {
				place += ":" + std::to_string(aFirst);
				if (aLast > aFirst) {
					place += "-" + std::to_string(aLast);
				}
			}
			return place;
		}
	}

	auto self_review_details(const bool aBuiltIn, const std::string_view aVersion) -> std::string
	{
		return aBuiltIn ? "Self-review prompt: built-in, " + std::string{ aVersion } : "Self-review prompt: your own (the built-in is " + std::string{ aVersion } + ")";
	}

	auto local_comment_of(const local_finding& aFinding, const local_note_source aSource) -> local_comment_input
	{
		auto text = aFinding.Suggested && !blank(*aFinding.Suggested) ? *aFinding.Suggested : aFinding.Claim;
		auto kept = comment_text(std::move(text));
		if (kept.empty() || blank(kept)) {
			kept = comment_text(aFinding.Claim);
		}
		const auto lines = aFinding.FirstLine != 0U && aFinding.LastLine >= aFinding.FirstLine && !aFinding.Path.empty();
		return local_comment_input{ .Text      = std::move(kept),
									.Path      = aFinding.Path,
									.FirstLine = lines ? aFinding.FirstLine : 0U,
									.LastLine  = lines ? aFinding.LastLine : 0U,
									.Source    = aSource };
	}

	auto keep_all_candidate(const bool aKept, const bool aWorking) noexcept -> draft_all_candidate
	{
		return draft_all_candidate{ .State     = aWorking ? draft_all_card_state::working : aKept ? draft_all_card_state::drafted
																								  : draft_all_card_state::open,
									.Suggested = true,
									.Placeable = true };
	}

	auto keep_all_local_words(const draft_all_outcome& aOutcome) -> std::string
	{
		auto reasons = std::vector<std::string>{ };
		if (aOutcome.AlreadyDrafted > 0U) {
			reasons.push_back(std::to_string(aOutcome.AlreadyDrafted) + " already kept");
		}
		if (aOutcome.Busy > 0U) {
			reasons.push_back(std::to_string(aOutcome.Busy) + " still being kept");
		}
		if (aOutcome.Refused > 0U) {
			reasons.push_back(std::to_string(aOutcome.Refused) + " could not be kept");
		}
		auto said = aOutcome.Drafted == 0U ? std::string{ "Nothing kept." } : "Kept " + counted(aOutcome.Drafted, "local comment", "local comments") + ".";
		if (reasons.empty()) {
			return said;
		}
		said += " Skipped " + std::to_string(aOutcome.AlreadyDrafted + aOutcome.Busy + aOutcome.Refused) + ": ";
		for (std::size_t index = 0U; index < reasons.size(); ++index) {
			said += (index == 0U ? "" : ", ") + reasons[index];
		}
		return said + ".";
	}

	auto unkeep_local_words(const std::size_t aRemoved) -> std::string
	{
		return aRemoved == 0U ? std::string{ "Nothing removed." } : "Removed " + counted(aRemoved, "local comment", "local comments") + ".";
	}

	auto fix_subject_of(const local_finding& aFinding) -> std::string
	{
		auto subject = aFinding.Claim;
		if (!blank(aFinding.Evidence)) {
			subject += "\nEvidence: " + aFinding.Evidence;
		}
		if (aFinding.Suggested && !blank(*aFinding.Suggested)) {
			subject += "\nWhat to change: " + *aFinding.Suggested;
		}
		return subject;
	}

	auto stable_name(const check_fix_block aBlock) noexcept -> std::string_view
	{
		switch (aBlock) {
		case check_fix_block::none:         return "none";
		case check_fix_block::unknown_note: return "unknown_note";
		case check_fix_block::not_fixed:    return "not_fixed";
		case check_fix_block::no_successor: return "no_successor";
		case check_fix_block::asking:       return "asking";
		}
		return "unknown";
	}

	auto check_fix_block_words(const check_fix_block aBlock) -> std::string
	{
		switch (aBlock) {
		case check_fix_block::none:         return { };
		case check_fix_block::unknown_note: return "This local comment is gone.";
		case check_fix_block::not_fixed:    return "Fix this local comment first; Check the fix asks about the candidate that holds the fix.";
		case check_fix_block::no_successor: return "Keep what the fix changed and refresh the draft first: the check reads the candidate that holds the fix.";
		case check_fix_block::asking:       return "The agent is busy with this draft. Check the fix when it is done.";
		}
		return { };
	}

	auto decide_check_fix(const local_draft& aDraft, const std::uint64_t aNote, const bool aAsking) -> std::expected<check_fix_request, check_fix_block>
	{
		const auto note = std::ranges::find(aDraft.Notes, aNote, &local_draft_note::Id);
		if (note == aDraft.Notes.end()) {
			return std::unexpected{ check_fix_block::unknown_note };
		}
		if (!note->Fix) {
			return std::unexpected{ check_fix_block::not_fixed };
		}
		const auto* latest = latest_candidate(aDraft);
		if (note->Fix->Candidate == 0U || latest == nullptr || latest->Ordinal < note->Fix->Candidate) {
			return std::unexpected{ check_fix_block::no_successor };
		}
		if (aAsking) {
			return std::unexpected{ check_fix_block::asking };
		}
		auto text = std::string{ "Check the fix: was this local comment addressed in this candidate?\n\n" };
		text += "The comment, on " + place_of(note->Path, note->FirstLine, note->LastLine) + " of candidate " + std::to_string(note->Candidate) + ":\n";
		auto quoted = std::string{ "> " };
		for (const auto byte : note->Text) {
			quoted += byte;
			if (byte == '\n') {
				quoted += "> ";
			}
		}
		text += quoted + "\n\n";
		text += "A change run fixed it; candidate " + std::to_string(latest->Ordinal) + " holds the result. Begin the answer with exactly one of Addressed, Partly, Not addressed or "
																						"Cannot tell, on its own, then give the evidence with `path:line` references. This is your claim for the author to check: do not say the comment should be resolved.";
		return check_fix_request{ .Note = aNote, .Candidate = latest->Ordinal, .Path = note->Path, .FirstLine = note->FirstLine, .LastLine = note->LastLine, .Text = std::move(text) };
	}

	auto local_comment_state_words(const local_draft_note& aNote) -> std::string
	{
		auto parts = std::vector<std::string>{ };
		if (aNote.Fix) {
			parts.push_back(aNote.Fix->Candidate == 0U ? std::string{ "Fixed by the agent; refresh to capture the fix" } : "Fixed by the agent in candidate " + std::to_string(aNote.Fix->Candidate));
		}
		if (aNote.Check) {
			parts.push_back("Agent's claim: " + std::string{ claim_words(aNote.Check->Claim) } + " (candidate " + std::to_string(aNote.Check->Candidate) + ")");
		}
		if (aNote.Resolved) {
			parts.emplace_back("Resolved");
		}
		auto said = std::string{ };
		for (std::size_t index = 0U; index < parts.size(); ++index) {
			said += (index == 0U ? "" : ". ") + parts[index];
		}
		return parts.empty() ? said : said + ".";
	}
} // namespace bpr::core
