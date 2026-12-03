#include "bpr/core/replies_to_me.hpp"

#include <algorithm>
#include <optional>
#include <utility>

namespace bpr::core {
	namespace {
		/// \brief The place of my last post, or none when I wrote nothing.
		[[nodiscard]] auto last_post_of(const std::string_view aViewer, const std::span<const reply_post> aPosts) -> std::optional<std::size_t>
		{
			for (auto index = aPosts.size(); index > 0U; --index) {
				if (same_login(aPosts[index - 1U].Author, aViewer)) {
					return index - 1U;
				}
			}
			return std::nullopt;
		}
	} // namespace

	auto decide_replies_to_me(const std::string_view aViewer, const bool aResolved, const std::span<const reply_post> aPosts) -> std::vector<std::size_t>
	{
		auto waiting = std::vector<std::size_t>{ };
		if (aViewer.empty() || aResolved) {
			return waiting;
		}
		const auto mine  = last_post_of(aViewer, aPosts);
		const auto first = mine.has_value() ? *mine + 1U : std::size_t{ 0U };
		for (auto index = first; index < aPosts.size(); ++index) {
			const auto& post = aPosts[index];
			// After my last post every post is someone else's; before any
			// post of mine only a mention makes one a reply to me.
			if (post.Unread && !same_login(post.Author, aViewer) && (mine.has_value() || mentions_login(post.Body, aViewer))) {
				waiting.push_back(index);
			}
		}
		return waiting;
	}

	auto decide_posted_in(const std::string_view aViewer, const std::span<const reply_post> aPosts) -> bool
	{
		return !aViewer.empty() && std::ranges::any_of(aPosts, [aViewer](const reply_post& aPost) { return !aPost.Pending && same_login(aPost.Author, aViewer); });
	}

	void tally_replies_to_me(replies_to_me_tally& aTally, const std::span<const reply_post> aPosts, const std::span<const std::size_t> aWaiting)
	{
		if (aWaiting.empty()) {
			return;
		}
		aTally.Replies += aWaiting.size();
		++aTally.Conversations;
		for (const auto index : aWaiting) {
			const auto author = aPosts[index].Author;
			const auto known  = std::ranges::any_of(aTally.From, [author](const std::string& aLogin) { return same_login(aLogin, author); });
			if (!author.empty() && !known) {
				aTally.From.emplace_back(author);
			}
		}
	}

	auto attend_replies_to_me(std::vector<status_attention> aAttention, const replies_to_me_tally& aTally) -> std::vector<status_attention>
	{
		std::erase_if(aAttention, [](const status_attention& aItem) { return aItem.Kind == status_attention_kind::replies_to_me; });
		if (aTally.Replies != 0U) {
			aAttention.push_back({ .Kind = status_attention_kind::replies_to_me, .Count = aTally.Replies, .Names = aTally.From, .Conversations = aTally.Conversations });
		}
		return aAttention;
	}
} // namespace bpr::core
