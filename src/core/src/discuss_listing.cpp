#include "bpr/core/discuss_listing.hpp"

namespace bpr::core {
	auto discuss_lists(const discuss_listed& aConversation, const discuss_listing& aListing) noexcept -> bool
	{
		if (aListing.File.has_value() && aConversation.Path != *aListing.File) {
			return false;
		}
		if (aListing.Within && !aConversation.Mine && !aConversation.Within) {
			return false;
		}
		if (aListing.Show == discuss_show::draft || aListing.Show == discuss_show::local) {
			// [[BPR-2092]]. Draft shows every draft of mine and nothing else,
			// and RFC-BPR-0127's Local every Local comment.
			if (!aConversation.Mine || aConversation.Local != (aListing.Show == discuss_show::local)) {
				return false;
			}
		} else if ((aListing.Show == discuss_show::published && aConversation.Mine) || (aListing.OnlyNew && !aConversation.Unread)
				   || (aListing.HideResolved && aConversation.Resolved) || (aListing.HideBots && aConversation.BotsAlone) || (aListing.Label && !aConversation.Labelled)) {
			return false;
		}
		return !aListing.Finding || aConversation.Found;
	}
}
