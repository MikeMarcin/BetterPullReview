#include "bpr/qt/launch_remedy_words.hpp"

#include <QObject>

namespace bpr::qt {
	auto launch_remedy_setting(const core::launch_remedy aRemedy) -> QString
	{
		using remedy = core::launch_remedy;
		switch (aRemedy) {
		case remedy::none:                      return { };
		case remedy::write_folders_joined:      return QObject::tr("Write folders as  --add-dir=PATH");
		case remedy::workspace_option:          return QObject::tr("Add its launcher's own folder option with {workspace}");
		case remedy::print_first:               return QObject::tr("Put Print mode first");
		case remedy::skills_copied:             return QObject::tr("Copy skills into the request");
		case remedy::instructions_in_message:   return QObject::tr("Send instructions in the message");
		case remedy::rules_joined:              return QObject::tr("Join the rules by commas");
		case remedy::folders_last:              return QObject::tr("Move the folders last");
		case remedy::writing_settings_not_sent: return QObject::tr("Don't send BetterPullReview's writing settings");
		case remedy::rules_before_print:        return QObject::tr("Move the rules before Print mode");
		case remedy::work_folder_joined:        return QObject::tr("Write the work folder as  --cd=PATH");
		case remedy::rely_on_launcher_sandbox:  return QObject::tr("Rely on the launcher's sandbox");
		case remedy::strict_run_checks:         return QObject::tr("Strict run checks");
		case remedy::settings_folder_first:     return QObject::tr("Put the settings folder first, right after acp");
		case remedy::review_agent_last:         return QObject::tr("Put the review agent last");
		}
		return { };
	}

	auto launch_remedy_hint(const core::launch_remedy aRemedy) -> QString
	{
		using remedy = core::launch_remedy;
		switch (aRemedy) {
		case remedy::none:                      return { };
		case remedy::write_folders_joined:      return QObject::tr("Try How options are written › Folders › --add-dir=PATH.");
		case remedy::workspace_option:          return QObject::tr("If its launcher has an option for the folder to start in, add it on Launch Options with {workspace}.");
		case remedy::print_first:               return QObject::tr("Try dragging Print mode to the top of the order.");
		case remedy::skills_copied:             return QObject::tr("Try What is sent › Skills › Copy into the request.");
		case remedy::instructions_in_message:   return QObject::tr("Try What is sent › Instructions › In the message.");
		case remedy::rules_joined:              return QObject::tr("Try How options are written › Lists of rules › Joined by commas.");
		case remedy::folders_last:              return QObject::tr("Try dragging the folder parts to the end of the order.");
		case remedy::writing_settings_not_sent: return QObject::tr("Try turning off BetterPullReview's writing settings on Launch Options.");
		case remedy::rules_before_print:        return QObject::tr("Try dragging the rules above Print mode.");
		case remedy::work_folder_joined:        return QObject::tr("Try How options are written › Work folder › --cd=PATH.");
		case remedy::rely_on_launcher_sandbox:  return QObject::tr("If its launcher holds the sandbox, see Rely on the launcher's sandbox on Launch Options and its warning.");
		case remedy::strict_run_checks:         return QObject::tr("If its launcher adds tools of its own, see Strict run checks on Launch Options and its warning.");
		case remedy::settings_folder_first:     return QObject::tr("Try dragging Settings folder to the top of the order, right under the subcommand.");
		case remedy::review_agent_last:         return QObject::tr("Try dragging Review agent to the end of the order.");
		}
		return { };
	}

	auto launch_failure_without_fix(const core::launch_failure aFailure) -> QString
	{
		using failure = core::launch_failure;
		switch (aFailure) {
		case failure::antigravity_folder_not_used:      return QObject::tr("Its launcher does not pass the folder on, or cannot reach it.");
		case failure::antigravity_agent_not_loaded:     return QObject::tr("Its launcher does not pass the review agent on.");
		case failure::antigravity_settings_not_applied: return QObject::tr("It used BetterPullReview's settings folder and did not apply what is in it. The launch report says which.");
		case failure::started_in_launch_folder:
		case failure::started_elsewhere:
		case failure::not_signed_in:
		case failure::skills_not_loaded:
		case failure::instructions_missing:
		case failure::question_missing:
		case failure::work_folder_refused:
		case failure::granted_write_failed:
		case failure::tool_refused:                     return { };
		}
		return { };
	}
	auto launch_standard_name(const core::launch_standard aStandard) -> QString
	{
		switch (aStandard) {
		case core::launch_standard::claude_code:      return QObject::tr("Standard (Claude Code)");
		case core::launch_standard::claude_launcher:  return QObject::tr("Standard for a launcher");
		case core::launch_standard::codex_jsonl:      return QObject::tr("Standard (Codex JSONL)");
		case core::launch_standard::codex_app_server: return QObject::tr("Standard (Codex App Server)");
		case core::launch_standard::antigravity_acp:  return QObject::tr("Standard (Antigravity ACP)");
		}
		return { };
	}

	auto launch_problem_words(const core::launch_profile_problem aProblem) -> QString
	{
		switch (aProblem) {
		case core::launch_profile_problem::newer_revision:       return QObject::tr("It was made from a later revision of its Standard than this version has.");
		case core::launch_profile_problem::unknown_part:         return QObject::tr("It names a part this kind of agent does not have.");
		case core::launch_profile_problem::repeated_part:        return QObject::tr("It names a part twice in its order.");
		case core::launch_profile_problem::form_not_offered:     return QObject::tr("It writes an option in a way this kind of agent does not offer.");
		case core::launch_profile_problem::hardening_not_custom: return QObject::tr("Only an agent you added as a custom agent may leave BetterPullReview's writing settings unsent.");
		case core::launch_profile_problem::yours_too_large:      return QObject::tr("Its own arguments are too many, too long, or hold a control character.");
		case core::launch_profile_problem::placeholder:          return QObject::tr("A {workspace} or {scratch} is somewhere other than the end of an argument.");
		case core::launch_profile_problem::widens_web_search:    return QObject::tr("One of its own arguments would turn web search on.");
		case core::launch_profile_problem::antigravity_option:   return QObject::tr("One of its own arguments names an option Antigravity's required parts use.");
		case core::launch_profile_problem::pinned_part:          return QObject::tr("It moves a part that always stands where it is.");
		}
		return { };
	}

} // namespace bpr::qt
