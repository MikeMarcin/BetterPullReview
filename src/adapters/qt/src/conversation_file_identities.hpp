#ifndef BPR_SRC_ADAPTERS_QT_SRC_CONVERSATION_FILE_IDENTITIES_HPP
#define BPR_SRC_ADAPTERS_QT_SRC_CONVERSATION_FILE_IDENTITIES_HPP

#include "bpr/application/github_projection.hpp"
#include "bpr/core/diff_model.hpp"
#include "bpr/core/known_file_identities.hpp"

#include <vector>

namespace bpr::qt::detail {
	/// \brief Each conversation's file identity, in list order.
	/// \details Identities are SHA-256 digests of paths, and a list is indexed
	/// again whenever a conversation changes, so \p aKnown keeps the ones
	/// already derived. It never holds more than one list's paths beyond the
	/// current list's. An empty list keeps them all: a view is cleared before
	/// it is given its conversations again.
	[[nodiscard]] inline auto conversation_file_identities(
		const std::vector<application::github_conversation_projection>& aConversations,
		core::known_file_identities&                                    aKnown)
		-> std::vector<core::file_identity>
	{
		auto files = std::vector<core::file_identity>{ };
		files.reserve(aConversations.size());
		if (!aConversations.empty() && aKnown.size() > aConversations.size()) {
			aKnown.clear();
		}
		for (const auto& conversation : aConversations) {
			files.push_back(core::file_identity_of(conversation.Path, aKnown));
		}
		return files;
	}
}

#endif
