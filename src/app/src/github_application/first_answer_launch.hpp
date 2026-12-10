#ifndef BPR_APP_GITHUB_APPLICATION_FIRST_ANSWER_LAUNCH_HPP
#define BPR_APP_GITHUB_APPLICATION_FIRST_ANSWER_LAUNCH_HPP
#if defined(BPR_AGENT_INTEGRATIONS)
	#include "bpr/application/agent_invocation_host.hpp"
	#include "bpr/core/agent_profile.hpp"
	#include "bpr/core/review_preparation.hpp"

	#include <optional>

namespace bpr::app {
	/// \brief RFC-BPR-0101 as amended 2026-11-12, RFC-BPR-0116. A first answer
	/// (a returning question, Explain this file, Suggest the change, a check
	/// question) is a fresh run: one tool-free call where the agent has the
	/// mode (Claude), with its own built-in prompt as the system prompt, as
	/// `aHooks` holds it (the default text without them). No native session,
	/// no scratch folder, no private run, nothing saved.
	///
	/// \details RFC-BPR-0141 ([[BPR-2562]]). The one place a press and a
	/// preparation run of the same question set their launch, so the two
	/// cannot differ.
	void apply_first_answer_launch(application::agent_invocation_request& aInvocation, core::agent_profile_id aProfile, std::optional<core::agent_protocol> aProtocol,
								   const std::optional<core::writing_hook_settings>& aHooks);
} // namespace bpr::app
#endif
#endif
