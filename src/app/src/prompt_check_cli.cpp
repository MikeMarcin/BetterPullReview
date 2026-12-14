#include "prompt_check_cli.hpp"

#include "bpr/adapters/sqlite/prompt_check.hpp"
#include "bpr/app/native_filesystem_path.hpp"
#include "bpr/application/agent_configuration_exchange.hpp"
#include "bpr/core/agent_configuration.hpp"
#include "bpr/core/prompt_pack.hpp"
#include "terminal_text.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>

#include <cstdio>
#include <iostream>
#include <string_view>

namespace bpr::app {
	namespace {
		constexpr auto help = "bpr prompts check FILE [--profile NAME [--data-root PATH]]\n"
							  "Check against the catalog or an existing profile. Nothing is imported.\n";

		auto refuse(const char* aMessage) -> int
		{
			std::fputs(aMessage, stderr);
			return 2;
		}

		[[nodiscard]] auto line(const std::string_view aText) -> std::string
		{
			auto words = neutral_terminal_text(QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size())));
			for (auto& ch : words) {
				if (ch.isSpace()) {
					ch = QLatin1Char(' ');
				}
			}
			return words.toStdString();
		}

		[[nodiscard]] auto label(const core::import_standing aStanding, const bool aProfile) -> std::string_view
		{
			if (aStanding == core::import_standing::refused) {
				return "Refused";
			}
			if (!aProfile) {
				return "Valid";
			}
			if (aStanding == core::import_standing::added) {
				return "Add";
			}
			if (aStanding == core::import_standing::updated) {
				return "Change";
			}
			return "Unchanged";
		}

		auto check(const std::string_view aBytes, const application::agent_configuration_snapshot& aSnapshot, const bool aProfile) -> int
		{
			const auto prompts = application::import_prompts(aSnapshot);
			const auto file    = core::decode_agent_configuration(aBytes, prompts);
			if (!file) {
				std::cerr << "Cannot check this file. " << core::describe(file.error()) << '\n';
				return 2;
			}
			const auto plan    = core::plan_configuration_import(*file, { }, prompts, { });
			auto       refused = false;
			for (auto index = std::size_t{ }; index < file->Prompts.size(); ++index) {
				const auto& item     = file->Prompts[index];
				const auto  standing = plan.Prompts[index].Standing;
				std::cout << label(standing, aProfile) << '\t' << line(item.Prompt.Purpose);
				if (standing == core::import_standing::refused) {
					refused = true;
					std::cout << '\t' << core::describe(item.Problem.value_or(core::configuration_item_problem::unsupported_purpose));
				}
				std::cout << '\n';
			}
			if (file->PromptPack) {
				const auto pack = core::plan_prompt_pack_import(*file->PromptPack, aSnapshot.PromptMacros.Differences, core::shipped_prompt_macros());
				for (auto index = std::size_t{ }; index < pack.Items.size(); ++index) {
					const auto& item     = file->PromptPack->Macros[index];
					const auto& decision = pack.Items[index];
					auto        standing = core::import_standing::refused;
					switch (decision.Standing) {
					case core::prompt_pack_standing::added:     standing = core::import_standing::added; break;
					case core::prompt_pack_standing::unchanged: standing = core::import_standing::unchanged; break;
					case core::prompt_pack_standing::updated:
					case core::prompt_pack_standing::conflict:  standing = core::import_standing::updated; break;
					case core::prompt_pack_standing::refused:   refused = true; break;
					}
					std::cout << label(standing, aProfile) << '\t' << line(item.Macro.Body.Name);
					if (decision.Problem) {
						std::cout << '\t' << core::describe(*decision.Problem);
						if (!item.Detail.empty()) {
							std::cout << " “" << line(item.Detail) << "”";
						}
					}
					std::cout << '\n';
				}
			}
			return refused ? 1 : 0;
		}
	}

	auto run_prompt_check_cli(const QStringList& aArguments) -> int
	{
		if (aArguments.isEmpty() || aArguments == QStringList{ QStringLiteral("--help") } || aArguments == QStringList{ QStringLiteral("check"), QStringLiteral("--help") }) {
			std::fputs(help, stdout);
			return 0;
		}
		const auto value = [&](const qsizetype aIndex) {
			return aIndex < aArguments.size() && !aArguments[aIndex].trimmed().isEmpty() && !aArguments[aIndex].startsWith(QLatin1Char('-'));
		};
		if (aArguments.front() != QStringLiteral("check") || !value(1)) {
			return refuse(help);
		}
		auto profile = QString{ };
		auto base    = QString{ };
		for (auto index = qsizetype{ 2 }; index < aArguments.size(); index += 2) {
			if (!value(index + 1)) {
				return refuse(help);
			}
			if (aArguments[index] == QStringLiteral("--profile") && profile.isEmpty()) {
				profile = aArguments[index + 1];
			} else if (aArguments[index] == QStringLiteral("--data-root") && base.isEmpty() && QDir::isAbsolutePath(aArguments[index + 1])) {
				base = aArguments[index + 1];
			} else {
				return refuse(help);
			}
		}
		if (!base.isEmpty() && profile.isEmpty()) {
			return refuse(help);
		}
		auto input = QFile{ aArguments[1] };
		if (!QFileInfo{ input }.isFile() || !input.open(QIODevice::ReadOnly)) {
			return refuse("Cannot read the prompt file.\n");
		}
		const auto bytes = input.read(static_cast<qint64>(core::maximum_agent_configuration_bytes) + 1);
		if (input.error() != QFileDevice::NoError || !input.atEnd()) {
			return refuse("Cannot read the complete prompt file within the size limit.\n");
		}
		auto snapshot = application::agent_configuration_snapshot{ };
		if (!profile.isEmpty()) {
			if (base.isEmpty()) {
				base = QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
			}
			auto settings = adapters::sqlite::read_profile_prompts(native_filesystem_path(base), profile.toStdString());
			if (!settings) {
				return refuse("Cannot read this profile. Choose an existing, unambiguous name or ID and try again.\n");
			}
			snapshot.Hooks                    = std::move(settings->Hooks);
			snapshot.PromptMacros.Differences = std::move(settings->Macros);
		}
		return check(std::string_view{ bytes.constData(), static_cast<std::size_t>(bytes.size()) }, snapshot, !profile.isEmpty());
	}
}
