#include "bpr/core/prompt_features.hpp"

#include <algorithm>
#include <array>

namespace bpr::core {
	namespace {
		/// [[BPR-2222]], RFC-BPR-0129. The three block Features' contracts:
		/// only what the application parses. How a comment reads is the
		/// prompt's own text, the Writing style's and Comment labels'.
		constexpr auto SuggestedCommentContract = std::string_view{
			"Suggested comment (/bpr:suggested-comment). Write each comment you suggest for the reviewer to post in a block of its own, fenced with four backticks so the "
			"comment may hold code fenced with three. The opening fence's info string is bpr-suggested-comment, then a space and the comment's place: `path:line` or "
			"`path:first-last`, the path from the repository's root, the lines numbered as the head has them. Leave the place out for a comment on the pull request as a "
			"whole, or a reply in the conversation asked about. The block holds only the comment, as the reviewer would post it. BetterPullReview offers Draft comment "
			"on each block, with the block's text at its place; nothing is posted until the reviewer publishes."
		};
		constexpr auto SuggestedChangeContract = std::string_view{
			"Suggested change (/bpr:suggested-change). Write a change GitHub can commit as a fenced block whose info string is suggestion, then a space and the lines it "
			"replaces: `path:first-last`, naming every line the block replaces, first to last, a line it keeps unchanged included, numbered as the head has them, in a "
			"file the pull request changes. In a report, an item's own place line may stand for it. The block holds the lines exactly as they should read and nothing "
			"else. Only for a fix that is small, exact, self-contained and obviously correct; anything less certain stays a block in the file's language. "
			"BetterPullReview offers it as a draft comment's suggestion at those lines."
		};
		constexpr auto ProposedFixContract = std::string_view{
			"Proposed fix (/bpr:proposed-fix). Write a fix that reaches beyond one place as a unified diff in a fenced block whose info string is bpr-proposed-fix: for each "
			"file a `--- a/path` line and a `+++ b/path` line, the paths from the repository's root, then its `@@` hunks against the head. BetterPullReview shows the "
			"diff for the reviewer to copy and applies nothing itself."
		};

		constexpr auto Features = std::array{
			prompt_feature{ .Name        = writing_style_feature,
							.Editable    = true,
							.Hook        = writing_hook::writing_style,
							.Label       = "Writing style",
							.Description = "How every answer a person reads is written; edited in Settings \xE2\x80\xBA Prompts." },
			prompt_feature{ .Name          = comment_labels_feature,
							.Editable      = true,
							.Hook          = writing_hook::comment_labels,
							.BlankTurnsOff = true,
							.Label         = "Comment labels",
							.Description   = "How each comment written for the reviewer to post begins; edited in Settings \xE2\x80\xBA Prompts." },
			prompt_feature{ .Name        = suggested_comment_feature,
							.Attachment  = prompt_feature_attachment::referenced,
							.Label       = "Suggested comment",
							.Description = "Each suggested comment becomes Draft comment, with that comment's text at its place.",
							.Contract    = SuggestedCommentContract,
							.Block       = "bpr-suggested-comment" },
			prompt_feature{ .Name        = suggested_change_feature,
							.Attachment  = prompt_feature_attachment::referenced,
							.Label       = "Suggested change",
							.Description = "Each suggestion block becomes a draft comment's suggestion at its lines.",
							.Contract    = SuggestedChangeContract,
							.Block       = "suggestion" },
			prompt_feature{ .Name        = proposed_fix_feature,
							.Attachment  = prompt_feature_attachment::referenced,
							.Label       = "Proposed fix",
							.Description = "A patch shown as a diff that can be copied.",
							.Contract    = ProposedFixContract,
							.Block       = "bpr-proposed-fix" },
		};
	}

	auto prompt_features() noexcept -> std::span<const prompt_feature> { return Features; }

	auto find_prompt_feature(const std::string_view aName) noexcept -> const prompt_feature*
	{
		const auto found = std::ranges::find(Features, aName, &prompt_feature::Name);
		return found == Features.end() ? nullptr : &*found;
	}

	auto feature_of_hook(const writing_hook aHook) noexcept -> const prompt_feature*
	{
		const auto found = std::ranges::find(Features, std::optional{ aHook }, &prompt_feature::Hook);
		return found == Features.end() ? nullptr : &*found;
	}

	auto feature_of_block(const std::string_view aInfoWord) noexcept -> const prompt_feature*
	{
		if (aInfoWord.empty()) {
			return nullptr;
		}
		const auto found = std::ranges::find(Features, aInfoWord, &prompt_feature::Block);
		return found == Features.end() ? nullptr : &*found;
	}

	auto referenced_features(const std::span<const std::string_view> aTexts) -> std::vector<std::string>
	{
		auto names = std::vector<std::string>{ };
		for (const auto text : aTexts) {
			for (const auto& name : find_feature_references(text)) {
				if (find_prompt_feature(name) != nullptr && std::ranges::find(names, name) == names.end()) {
					names.push_back(name);
				}
			}
		}
		return names;
	}
}
