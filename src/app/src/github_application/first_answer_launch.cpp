#include "github_application/first_answer_launch.hpp"

#if defined(BPR_AGENT_INTEGRATIONS)
	#include "bpr/application/writing_hooks.hpp"

	#include <string>

namespace bpr::app {
	void apply_first_answer_launch(application::agent_invocation_request& aInvocation, const core::agent_profile_id aProfile, const std::optional<core::agent_protocol> aProtocol,
								   const std::optional<core::writing_hook_settings>& aHooks)
	{
		aInvocation.Path               = core::agent_run_path::assistance_first_answer;
		const auto hook                = aInvocation.Context.EntryPoint == core::agent_entry_point::analyze_latest_upload ? core::writing_hook::review_latest_upload
			: aInvocation.Context.EntryPoint == core::agent_entry_point::analyze_current_file                             ? core::writing_hook::review_explain_file
			: aInvocation.Context.EntryPoint == core::agent_entry_point::workshop_comment                                 ? core::writing_hook::review_suggest_change
			: aInvocation.Context.EntryPoint == core::agent_entry_point::ask_about_check                                  ? core::writing_hook::review_check_failure
																														  : core::writing_hook::review_proposed_fix;
		aInvocation.SystemInstructions = aHooks ? std::string{ application::effective_writing_hook(*aHooks, hook) } : std::string{ application::default_writing_hook(hook) };
		aInvocation.NativeAgentIdentity.clear();
		aInvocation.NativeScope.clear();
		aInvocation.TranscriptReplay = false;
		aInvocation.SelectedConversation.clear();
		aInvocation.ScratchFolder  = false;
		aInvocation.BuildsAndTests = false;
		if (aProfile == core::claude_stream_json_profile_id || aProtocol == core::agent_protocol::claude_stream_json) {
			aInvocation.WritingOnly = true;
			aInvocation.PrivateRun.reset();
			// [[BPR-2295]]. The tool-free answer still has a workspace, and it
			// keeps borrowing the linked clone the dispatch named: without it a
			// sparse review's workspace was copied out of a cache that holds
			// the head and none of its history, and every "Was this addressed"
			// stopped at once on the head's missing parent.
			aInvocation.FrozenFiles.clear();
		}
	}
} // namespace bpr::app
#endif
