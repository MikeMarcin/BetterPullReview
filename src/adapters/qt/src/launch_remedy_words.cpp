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
		}
		return { };
	}
} // namespace bpr::qt
