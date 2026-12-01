#include "github_application/window_composition.hpp"

#include "bpr/qt/item_side_chat.hpp"

#include "bpr/adapters/git/installed_git_publication.hpp"
#include "bpr/adapters/sqlite/storage_root.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_agent_panel.hpp"
#include "bpr/qt/writing_hooks_panel.hpp"
#include "github_application/profile_hosts.hpp"

#include <array>
#include <string_view>

// [[BPR-1916]]. The skills a prompt can name: loading the catalog, showing it
// to completion, and carrying the named skills to a run.
namespace bpr::app {
	void github_application::implementation::compose_skill_catalog()
	{
		// The repository's skills are read by a private installed-Git catalog
		// of their own, from the linked clone's objects at the base commit.
		SkillCatalog = std::make_unique<application::skill_catalog_loader>(
			WorkbenchEffects, DecisionLane,
#if defined(BPR_BUILD_TESTING)
			skill_roots_for(Profile->PersonalSkillHome, Fixture != nullptr),
#else
			skill_roots_for(std::nullopt, false),
#endif
			[git = Profile->InstalledGit, system = windows_system_root(), isolation = ApplicationDataRoot / "skill-git-v1"](std::stop_token aStop) -> std::unique_ptr<application::repository_skill_port> {
				if (git.empty() || !adapters::sqlite::create_storage_root_owner_private(isolation)) {
					return nullptr;
				}
				auto made = adapters::git::make_installed_git_skill_reader({ .GitExecutable = git, .IsolationRoot = isolation, .WindowsSystemRoot = system }, std::move(aStop));
				return made ? std::move(*made) : nullptr;
			});
		refresh_skills();
	}

	void github_application::implementation::refresh_skills()
	{
		if (Closing || !SkillCatalog) {
			return;
		}
		auto source  = std::optional<application::repository_skill_source>{ };
		auto missing = std::string{ };
		if (WindowRead && WindowRead->accepted_snapshot()) {
			const auto& snapshot = WindowRead->accepted_snapshot();
#if defined(BPR_AGENT_INTEGRATIONS)
			const auto clone = linked_history_clone(false);
#else
			const auto clone = std::optional<std::filesystem::path>{ };
#endif
			const auto base = core::parse_git_commit_oid(snapshot->PullRequest.BaseOid.value());
			if (!clone) {
				missing = "Link a clone of this repository in Settings, Repositories to list its skills. They are read at the pull request's base.";
			} else if (!base) {
				missing = "The pull request's base commit isn't known yet, so the repository's skills aren't listed.";
			} else {
				source = application::repository_skill_source{ .Repository = { .Checkout = clone->string(), .Algorithm = base->algorithm() }, .Base = *base };
			}
		}
		SkillCatalog->load(std::move(source), std::move(missing), [this](const application::skill_library& aLibrary) { present_skills(aLibrary); });
	}

	void github_application::implementation::present_skills(const application::skill_library& aLibrary)
	{
		if (Closing || Window == nullptr) {
			return;
		}
		SkillLibrary = aLibrary;
		Window->writing_hooks()->present_skills(SkillLibrary);
		present_skill_agent();
		if (auto* const tab = Window->agent_tab(); tab != nullptr) {
			tab->present_skills(SkillLibrary.Catalog);
		}
		Window->item_side_chat()->present_skills(SkillLibrary.Catalog);
		// [[BPR-1914]] v003. The tour's side chats' composer completes them.
		if (auto* const chat = Window->tour_editor() != nullptr ? Window->tour_editor()->side_chat() : nullptr; chat != nullptr) {
			chat->present_skills(SkillLibrary.Catalog);
		}
	}

	void github_application::implementation::present_skill_agent()
	{
		if (Closing || Window == nullptr) {
			return;
		}
		auto agent = application::skill_preview_agent{ };
		if (const auto selected = writing_agent()) {
			agent.Name     = agent_display_name(*selected).toStdString();
			agent.Protocol = *selected == core::claude_stream_json_profile_id ? core::agent_protocol::claude_stream_json
				: *selected == core::codex_jsonl_profile_id                   ? core::agent_protocol::codex_jsonl_exec
				: *selected == core::codex_app_server_profile_id              ? core::agent_protocol::codex_app_server
																			  : core::agent_protocol::external_terminal;
#if defined(BPR_AGENT_INTEGRATIONS)
			if (AgentSetup) {
				const auto agents = AgentSetup->projection().Preferences.Agents;
				if (const auto* const entry = core::entry_of_profile(agents, *selected); entry != nullptr) {
					agent.Protocol = entry->Protocol;
					agent.Setting  = entry->Skills;
				}
			}
#endif
		}
		Window->writing_hooks()->present_skill_agent(agent);
	}

	auto github_application::implementation::skill_run_for(const core::writing_hook aHook) const -> skill_run
	{
		const auto& prefs = Profile->WorkbenchPreferences->accepted();
		if (!prefs) {
			return { };
		}
		const auto text  = application::effective_writing_hook(prefs->WritingHooks, aHook);
		const auto texts = std::array{ text };
		return prepare_skill_run(SkillLibrary, texts);
	}
}
