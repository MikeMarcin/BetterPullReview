#ifndef BPR_APP_PROMPT_CHECK_CLI_HPP
#define BPR_APP_PROMPT_CHECK_CLI_HPP
#include <QStringList>
namespace bpr::app {
	[[nodiscard]] auto run_prompt_check_cli(const QStringList& aArguments) -> int;
}
#endif
