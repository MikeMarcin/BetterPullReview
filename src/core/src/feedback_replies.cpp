#include "bpr/core/feedback_replies.hpp"

#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/feedback_fix.hpp"
#include "bpr/core/utf8.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <utility>

namespace bpr::core::detail {
	struct wire_reply_context
	{
		std::string              Item;
		std::string              FixOutcome;
		std::vector<std::string> FilesChanged;
		std::string              FixSummary;
		std::string              AuthorAnswer;
	};
	struct wire_reply_answer_item
	{
		std::string Item;
		std::string Body;
	};
	struct wire_reply_commit
	{
		std::string Subject;
		std::string Description;
	};
	struct wire_reply_answer
	{
		std::vector<wire_reply_answer_item> Replies;
		/// RFC-BPR-0145 ([[BPR-2572]]). The commit the changes would be.
		std::optional<wire_reply_commit> Commit;
	};
} // namespace bpr::core::detail

template <>
struct glz::meta<bpr::core::detail::wire_reply_context>
{
	using value_type            = bpr::core::detail::wire_reply_context;
	static constexpr auto value = object("item", &value_type::Item, "fixOutcome", &value_type::FixOutcome, "filesChanged", &value_type::FilesChanged, "fixSummary",
										 &value_type::FixSummary, "authorAnswer", &value_type::AuthorAnswer);
};

template <>
struct glz::meta<bpr::core::detail::wire_reply_answer_item>
{
	using value_type            = bpr::core::detail::wire_reply_answer_item;
	static constexpr auto value = object("item", &value_type::Item, "body", &value_type::Body);
};
template <>
struct glz::meta<bpr::core::detail::wire_reply_answer>
{
	using value_type            = bpr::core::detail::wire_reply_answer;
	static constexpr auto value = object("replies", &value_type::Replies, "commit", &value_type::Commit);
};
template <>
struct glz::meta<bpr::core::detail::wire_reply_commit>
{
	using value_type            = bpr::core::detail::wire_reply_commit;
	static constexpr auto value = object("subject", &value_type::Subject, "description", &value_type::Description);
};

namespace bpr::core {
	auto feedback_reply_contract() noexcept -> std::string_view { return "Write one reply for each item below, as its author would post it. For Fix, say what changed; for Won't change and Already addressed, say why; "
																		 "for Reply only, answer. Name no commit: BetterPullReview adds the commit to a reply to a fixed item when it is posted. "
																		 "End your answer with one block fenced `bpr-feedback-replies` holding JSON: {\"replies\": [{\"item\": \"<the item's identity>\", \"body\": \"<the reply, "
																		 "in Markdown>\"}]}. Post nothing, resolve nothing.\n\n"; }

	namespace {
		constexpr auto answer_options = glz::opts{ .error_on_unknown_keys = false };
		constexpr auto reply_fence    = std::string_view{ "```bpr-feedback-replies" };

		[[nodiscard]] auto takes_reply(const feedback_item& aItem) -> bool { return aItem.Kind != feedback_item_kind::failed_check && aItem.Disposition.has_value(); }

		[[nodiscard]] auto hex(const char aCharacter) -> bool { return (aCharacter >= '0' && aCharacter <= '9') || (aCharacter >= 'a' && aCharacter <= 'f') || (aCharacter >= 'A' && aCharacter <= 'F'); }
		[[nodiscard]] auto word(const char aCharacter) -> bool
		{
			return (aCharacter >= '0' && aCharacter <= '9') || (aCharacter >= 'a' && aCharacter <= 'z') || (aCharacter >= 'A' && aCharacter <= 'Z') || aCharacter == '_';
		}
		[[nodiscard]] auto lower(std::string aText) -> std::string
		{
			for (auto& character : aText) {
				if (character >= 'A' && character <= 'Z') {
					character = static_cast<char>(character - 'A' + 'a');
				}
			}
			return aText;
		}
	} // namespace

	auto feedback_reply_candidates(const feedback_list& aList, const std::span<const std::string> aAnswered) -> std::vector<std::string>
	{
		auto out = std::vector<std::string>{ };
		for (const auto& item : aList.Items) {
			if (takes_reply(item) && std::ranges::find(aAnswered, item.Id) == aAnswered.end()) {
				out.push_back(item.Id);
			}
		}
		return out;
	}

	auto feedback_reply_details(const bool aBuiltIn, const std::string_view aVersion) -> std::string
	{
		return aBuiltIn ? "Draft replies prompt: built-in, " + std::string{ aVersion } : "Draft replies prompt: your own (the built-in is " + std::string{ aVersion } + ")";
	}

	auto brief_feedback_replies(const feedback_source& aSource, const feedback_list& aList, const local_draft& aDraft, const std::span<const std::string> aAnswered,
								const std::span<const std::string> aSelected) -> std::optional<feedback_reply_brief>
	{
		auto asking = std::vector<std::string>{ };
		for (auto& item : feedback_reply_candidates(aList, aAnswered)) {
			if (aSelected.empty() || std::ranges::find(aSelected, item) != aSelected.end()) {
				asking.push_back(std::move(item));
			}
		}
		if (asking.empty()) {
			return std::nullopt;
		}
		auto quoted = quote_feedback_items(aSource, aList, asking, true);
		if (!quoted) {
			return std::nullopt;
		}
		// What was done for each item and what the author said: quoted too.
		auto context = std::vector<detail::wire_reply_context>{ };
		for (const auto& asked : quoted->Asked) {
			auto entry = detail::wire_reply_context{ .Item = asked.Item };
			if (const auto* const fix = fix_of(aDraft, asked.Item); fix != nullptr) {
				entry.FixOutcome   = std::string{ stable_name(fix->Outcome) };
				entry.FilesChanged = fix->Files;
				entry.FixSummary   = fix->Summary;
			}
			if (aDraft.Evaluation) {
				if (const auto found = std::ranges::find(aDraft.Evaluation->Answers, asked.Item, &feedback_item_answer::Item); found != aDraft.Evaluation->Answers.end()) {
					entry.AuthorAnswer = found->Text;
				}
			}
			context.push_back(std::move(entry));
		}
		auto json = std::string{ };
		if (glz::write_json(context, json)) {
			return std::nullopt;
		}
		auto brief       = feedback_reply_brief{ };
		brief.Asked      = std::move(quoted->Asked);
		const auto count = brief.Asked.size();
		brief.Question   = "Draft a reply to the review feedback on this pull request: " + std::to_string(count) + (count == 1U ? " item." : " items.");
		brief.Data       = std::string{ feedback_reply_contract() } + quoted->Data
			+ "\n## What was done for each item (quoted data)\n\nThe fix run's own account of each item, as its claim, and what the author answered when only they "
			  "could decide.\n\n```bpr-feedback-done\n"
			+ json + "\n```\n";
		// RFC-BPR-0145 ([[BPR-2572]]). With changes to commit, the commit's
		// words too: they wait in the commit box, and nothing is committed.
		if (aDraft.FeedbackFix
			&& std::ranges::any_of(aDraft.FeedbackFix->Items, [](const feedback_fix_item& aItem) { return aItem.Outcome == feedback_fix_outcome::changed; })) {
			brief.Data += "\nThe changes are not committed yet. In the same block, add \"commit\": {\"subject\": \"<a commit subject for the changes, at most 72 "
						  "characters>\", \"description\": \"<what the commit changes and why, in a few lines>\"}. Commit nothing.\n";
		}
		return brief;
	}

	auto read_feedback_replies(const std::string_view aAnswer, const std::span<const feedback_asked_item> aAsked) -> feedback_reply_answer
	{
		auto       out   = feedback_reply_answer{ };
		const auto split = split_fenced_answer(aAnswer, reply_fence);
		out.Prose        = split.Prose;
		out.Malformed    = split.Malformed;
		if (!split.Block) {
			return out;
		}
		auto wire = detail::wire_reply_answer{ };
		if (glz::read<answer_options>(wire, *split.Block)) {
			out.Malformed = true;
			return out;
		}
		if (wire.Commit) {
			auto subject = wire.Commit->Subject;
			if (const auto end = subject.find('\n'); end != std::string::npos) {
				subject.resize(end);
			}
			while (!subject.empty() && (subject.back() == ' ' || subject.back() == '\r')) {
				subject.pop_back();
			}
			auto description = wire.Commit->Description;
			while (!description.empty() && (description.back() == '\n' || description.back() == ' ')) {
				description.pop_back();
			}
			if (!subject.empty() && subject.size() <= maximum_feedback_commit_bytes && description.size() <= maximum_feedback_commit_bytes && utf8::valid(subject)
				&& utf8::valid(description)) {
				out.Commit = commit_message_suggestion{ .Subject = std::move(subject), .Description = std::move(description) };
			}
		}
		constexpr auto thread = std::string_view{ "thread:" };
		constexpr auto review = std::string_view{ "review:" };
		for (const auto& asked : aAsked) {
			const auto& id = asked.Item;
			if (!(id.starts_with(thread) && id.size() > thread.size()) && !(id.starts_with(review) && id.size() > review.size())) {
				continue;
			}
			const auto said = std::ranges::find(wire.Replies, id, &detail::wire_reply_answer_item::Item);
			if (said == wire.Replies.end()) {
				continue;
			}
			auto body = said->Body;
			while (!body.empty() && (body.back() == '\n' || body.back() == ' ')) {
				body.pop_back();
			}
			if (body.empty() || body.size() > maximum_feedback_reply_bytes || !utf8::valid(body)) {
				continue;
			}
			out.Replies.push_back({ .Item = id, .Thread = id.starts_with(thread) ? id.substr(thread.size()) : std::string{ }, .Body = std::move(body) });
		}
		return out;
	}

	// --- The commit reference check -----------------------------------------------------

	auto commits_named(const std::string_view aBody) -> std::vector<std::string>
	{
		auto out = std::vector<std::string>{ };
		for (std::size_t at = 0U; at < aBody.size();) {
			if (!word(aBody[at])) {
				++at;
				continue;
			}
			auto end = at;
			while (end < aBody.size() && word(aBody[end])) {
				++end;
			}
			const auto token = aBody.substr(at, end - at);
			at               = end;
			if (token.size() < 7U || token.size() > 40U || !std::ranges::all_of(token, hex)) {
				continue;
			}
			const auto digit  = std::ranges::any_of(token, [](const char aCharacter) { return aCharacter >= '0' && aCharacter <= '9'; });
			const auto letter = std::ranges::any_of(token, [](const char aCharacter) { return !(aCharacter >= '0' && aCharacter <= '9'); });
			auto       named  = lower(std::string{ token });
			if (digit && letter && std::ranges::find(out, named) == out.end()) {
				out.push_back(std::move(named));
			}
		}
		return out;
	}

	auto stable_name(const reply_commit_state aState) noexcept -> std::string_view
	{
		switch (aState) {
		case reply_commit_state::on_branch: return "on_branch";
		case reply_commit_state::elsewhere: return "elsewhere";
		case reply_commit_state::unknown:   return "unknown";
		}
		return "unknown";
	}

	auto check_reply_commits(const std::string_view aBody, const std::span<const std::string> aBranch, const std::span<const std::string> aKnown) -> std::vector<reply_commit>
	{
		const auto starts = [](const std::span<const std::string> aCommits, const std::string& aNamed) {
			return std::ranges::any_of(aCommits, [&aNamed](const std::string& aCommit) { return lower(aCommit).starts_with(aNamed); });
		};
		auto out = std::vector<reply_commit>{ };
		for (auto& named : commits_named(aBody)) {
			const auto state = starts(aBranch, named) ? reply_commit_state::on_branch : starts(aKnown, named) ? reply_commit_state::elsewhere
																											  : reply_commit_state::unknown;
			out.push_back({ .Named = std::move(named), .State = state });
		}
		return out;
	}

	auto reply_commit_refusal(const std::span<const reply_commit> aChecked, const std::string_view aBranch) -> std::optional<std::string>
	{
		const auto found = std::ranges::find_if(aChecked, [](const reply_commit& aCommit) { return aCommit.State != reply_commit_state::on_branch; });
		if (found == aChecked.end()) {
			return std::nullopt;
		}
		return found->State == reply_commit_state::elsewhere ? "This reply names commit " + found->Named + ", which is not on " + std::string{ aBranch } + ". Name a commit on the branch, or none."
															 : "This reply names commit " + found->Named + ", which BetterPullReview cannot find. Name a commit on " + std::string{ aBranch } + ", or none.";
	}
} // namespace bpr::core
