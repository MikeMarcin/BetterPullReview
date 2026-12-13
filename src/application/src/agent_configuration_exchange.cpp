#include "bpr/application/agent_configuration_exchange.hpp"

#include "bpr/application/launch_options.hpp"
#include "bpr/application/writing_hooks.hpp"
#include "bpr/core/review_queue_attention.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <set>
#include <type_traits>
#include <utility>

namespace bpr::application {
	auto prompt_hook(const std::string_view aPurpose) noexcept -> std::optional<core::writing_hook>
	{
		return aPurpose == review_skill_purpose ? std::nullopt : writing_hook_of_purpose(aPurpose);
	}

	auto local_prompts(const agent_configuration_snapshot& aSnapshot) -> std::vector<core::local_prompt>
	{
		auto prompts = std::vector<core::local_prompt>{ };
		for (const auto& flow : core::flow_definitions()) {
			const auto& edit      = aSnapshot.Hooks.flow(flow.Key);
			auto&       prompt    = prompts.emplace_back();
			prompt.Purpose        = flow.Id;
			prompt.Kind           = flow.Key == core::flow_prompt::question ? core::prompt_kind::question : core::prompt_kind::flow;
			prompt.BuiltIn        = default_flow_prompt(flow.Key);
			prompt.BuiltInVersion = flow.Action && flow.Key != core::flow_prompt::workshop ? writing_hook_version_of(*flow.Action) : std::string_view{ "flow-v1" };
			prompt.BuiltInDigest  = core::writing_digest(prompt.BuiltIn);
			prompt.Override       = edit.Text;
			if (!edit.Text.empty() && !edit.WrittenAgainst.empty()) {
				prompt.WrittenAgainst = edit.WrittenAgainst;
			}
		}
		for (const auto hook : { core::writing_hook::writing_style, core::writing_hook::comment_labels }) {
			const auto index = static_cast<std::size_t>(hook);

			auto prompt           = core::local_prompt{ };
			prompt.Purpose        = std::string{ writing_hook_purpose(hook) };
			prompt.BuiltIn        = std::string{ default_writing_hook(hook) };
			prompt.BuiltInVersion = std::string{ writing_hook_version_of(hook) };
			prompt.BuiltInDigest  = default_writing_hook_digest(hook);
			prompt.Override       = aSnapshot.Hooks.Overrides[index];
			if (!prompt.Override.empty()) {
				prompt.WrittenAgainst = aSnapshot.WrittenAgainst[index];
			}
			prompts.push_back(std::move(prompt));
		}
		return prompts;
	}
	auto import_prompts(const agent_configuration_snapshot& aSnapshot) -> std::vector<core::local_prompt>
	{
		auto prompts = local_prompts(aSnapshot);
		for (std::size_t index = 0; index < core::writing_hook_count; ++index) {
			const auto hook = static_cast<core::writing_hook>(index);
			if (!core::feature_hook(hook)) {
				prompts.push_back({ .Purpose = std::string{ writing_hook_purpose(hook) }, .RecoveryOnly = true });
			}
		}
		for (const auto* const purpose : { "tour.problem", "tour.solution", "enhance.comment", "enhance.note" }) {
			prompts.push_back({ .Purpose = purpose, .RecoveryOnly = true });
		}
		prompts.push_back({ .Purpose = std::string{ review_skill_purpose }, .Kind = core::prompt_kind::review_skill, .RecoveryOnly = true });
		return prompts;
	}

	namespace {
		// [[BPR-2301]]. The file names a choice's values by their ordinals
		// here, so each vocabulary must be the core's, value for value.
		template <class Choice>
		[[nodiscard]] constexpr auto names_match(const core::review_setting aSetting, const Choice aLast) noexcept -> bool
		{
			return core::review_choice_names(aSetting).size() == static_cast<std::size_t>(aLast) + 1U;
		}
		static_assert(names_match(core::review_setting::open_in, review_open_modality::last_used));
		static_assert(names_match(core::review_setting::mark_read, review_mark_read_behaviour::when_fully_seen));
		static_assert(names_match(core::review_setting::return_comparison, review_return_comparison::since_last_upload));
		static_assert(names_match(core::review_setting::comments_filter, review_comments_filter::unresolved));
		static_assert(names_match(core::review_setting::drawer_controls, review_drawer_controls::shown));
		static_assert(names_match(core::review_setting::feedback_marks, review_feedback_marks::letters));
		static_assert(names_match(core::review_setting::label_helper, review_label_helper::on));
		static_assert(names_match(core::review_setting::overview_counts, review_overview_counts::all));
		static_assert(names_match(core::review_setting::line_details, review_line_details::hidden));
		static_assert(names_match(core::review_setting::markdown_images, review_markdown_images::off));
		static_assert(names_match(core::review_setting::others_drafts, core::home_draft_placement::needs_me));

		/// Each choice of the record, by `core::review_setting`.
		[[nodiscard]] auto choices_of(const review_behaviour_settings& aSettings) noexcept -> std::array<std::uint8_t, core::review_choice_count>
		{
			return { static_cast<std::uint8_t>(aSettings.OpenModality), static_cast<std::uint8_t>(aSettings.MarkRead), static_cast<std::uint8_t>(aSettings.ReturnComparison),
					 static_cast<std::uint8_t>(aSettings.CommentsFilter), static_cast<std::uint8_t>(aSettings.DrawerControls), static_cast<std::uint8_t>(aSettings.FeedbackMarks),
					 static_cast<std::uint8_t>(aSettings.LabelHelper), static_cast<std::uint8_t>(aSettings.OverviewCounts), static_cast<std::uint8_t>(aSettings.LineDetails),
					 static_cast<std::uint8_t>(aSettings.MarkdownImages), static_cast<std::uint8_t>(aSettings.OthersDrafts) };
		}
	} // namespace

	auto portable_review_of(const review_behaviour_settings& aSettings) -> core::portable_review
	{
		auto       review  = core::portable_review{ };
		const auto choices = choices_of(aSettings);
		for (std::size_t index = 0U; index < core::review_choice_count; ++index) {
			review.Choices[index] = choices[index];
		}
		review.ReadingWidth = aSettings.ReadingWidth;
		for (std::size_t index = 0U; index < core::reading_surface_count; ++index) {
			review.Surfaces[index] = aSettings.ReadingOverrides[index];
		}
		review.LabelColumns      = aSettings.LabelColumns;
		review.CenterRibbonWidth = aSettings.CenterRibbonWidth;
		review.FinishReview      = { aSettings.FinishReview.Comment, aSettings.FinishReview.Approve, aSettings.FinishReview.RequestChanges };
		return review;
	}

	auto with_review(review_behaviour_settings aHere, const core::portable_review& aFile) -> review_behaviour_settings
	{
		auto       next = edited(std::move(aHere));
		const auto take = [&aFile](const core::review_setting aSetting, auto& aField) {
			const auto& choice = aFile.Choices[static_cast<std::size_t>(aSetting)];
			if (choice && *choice < core::review_choice_names(aSetting).size()) {
				aField = static_cast<std::remove_reference_t<decltype(aField)>>(*choice);
			}
		};
		take(core::review_setting::open_in, next.OpenModality);
		take(core::review_setting::mark_read, next.MarkRead);
		take(core::review_setting::return_comparison, next.ReturnComparison);
		take(core::review_setting::comments_filter, next.CommentsFilter);
		take(core::review_setting::drawer_controls, next.DrawerControls);
		take(core::review_setting::feedback_marks, next.FeedbackMarks);
		take(core::review_setting::label_helper, next.LabelHelper);
		take(core::review_setting::overview_counts, next.OverviewCounts);
		take(core::review_setting::line_details, next.LineDetails);
		take(core::review_setting::markdown_images, next.MarkdownImages);
		take(core::review_setting::others_drafts, next.OthersDrafts);
		if (aFile.ReadingWidth && core::valid(*aFile.ReadingWidth)) {
			next.ReadingWidth = *aFile.ReadingWidth;
		}
		for (std::size_t index = 0U; index < core::reading_surface_count; ++index) {
			if (const auto& surface = aFile.Surfaces[index]; surface) {
				// Held to the bounds as a stored width is read.
				next.ReadingOverrides[index] = surface->Kind == core::reading_override_kind::width ? core::reading_override_of(surface->Width) : core::reading_override{ .Kind = surface->Kind };
			}
		}
		if (aFile.LabelColumns && core::check_feedback_label_columns(*aFile.LabelColumns)) {
			next.LabelColumns = *aFile.LabelColumns;
		}
		if (aFile.CenterRibbonWidth) {
			next.CenterRibbonWidth = std::clamp(*aFile.CenterRibbonWidth, minimum_center_ribbon_width, maximum_center_ribbon_width);
		}
		const auto finishes = std::array{ &next.FinishReview.Comment, &next.FinishReview.Approve, &next.FinishReview.RequestChanges };
		for (std::size_t index = 0U; index < aFile.FinishReview.size(); ++index) {
			if (aFile.FinishReview[index]) {
				*finishes[index] = *aFile.FinishReview[index];
			}
		}
		return next;
	}

	auto review_differences(const review_behaviour_settings& aBefore, const review_behaviour_settings& aAfter) -> std::vector<core::review_setting>
	{
		auto       changes = std::vector<core::review_setting>{ };
		const auto before  = portable_review_of(aBefore);
		const auto after   = portable_review_of(aAfter);
		for (std::size_t index = 0U; index < core::review_choice_count; ++index) {
			if (before.Choices[index] != after.Choices[index]) {
				changes.push_back(static_cast<core::review_setting>(index));
			}
		}
		if (before.ReadingWidth != after.ReadingWidth) {
			changes.push_back(core::review_setting::reading_width);
		}
		for (std::size_t index = 0U; index < core::reading_surface_count; ++index) {
			if (before.Surfaces[index] != after.Surfaces[index]) {
				changes.push_back(static_cast<core::review_setting>(static_cast<std::size_t>(core::review_setting::threads_width) + index));
			}
		}
		if (before.LabelColumns != after.LabelColumns) {
			changes.push_back(core::review_setting::label_columns);
		}
		if (before.CenterRibbonWidth != after.CenterRibbonWidth) {
			changes.push_back(core::review_setting::center_ribbon_width);
		}
		for (std::size_t index = 0U; index < before.FinishReview.size(); ++index) {
			if (before.FinishReview[index] != after.FinishReview[index]) {
				changes.push_back(static_cast<core::review_setting>(static_cast<std::size_t>(core::review_setting::finish_comment) + index));
			}
		}
		return changes;
	}

	auto export_agent_configuration(const agent_configuration_snapshot& aSnapshot, const std::span<const std::uint32_t> aAgents, const std::span<const exported_prompt> aPrompts,
									std::string aLabel, std::string aExportedBy, const std::span<const std::string> aWorkflows,
									const core::portable_identity* const aIdentity, const std::span<const core::portable_repository> aRepositories,
									const core::prompt_pack_export* const aPack, const core::portable_theme* const aTheme, const core::portable_review* const aReview,
									const std::span<const std::uint32_t> aLaunchProfiles) -> std::optional<std::string>
	{
		// [[BPR-2032]]. A chosen workflow's agents travel with it.
		auto workflows = std::vector<const core::local_workflow*>{ };
		auto needed    = std::set<std::string>{ };
		for (const auto& workflow : aSnapshot.Workflows) {
			if (!std::ranges::contains(aWorkflows, workflow.Workflow.PortableId)) {
				continue;
			}
			workflows.push_back(&workflow);
			for (const auto& binding : workflow.Agents) {
				needed.insert(binding.AgentName);
			}
		}
		auto chosen = std::vector<const core::agent_entry*>{ };
		auto names  = std::vector<std::string>{ };
		for (const auto& entry : aSnapshot.Agents.Agents) {
			if (std::ranges::contains(aAgents, entry.Id) || needed.contains(entry.Name)) {
				chosen.push_back(&entry);
				names.push_back(entry.Name);
			}
		}
		const auto ids           = core::portable_ids(names);
		auto       configuration = core::agent_configuration{ .Label = std::move(aLabel), .ExportedBy = std::move(aExportedBy) };
		// [[BPR-2198]]. Names only: the composition hands over hosts, logins
		// and repository names, and nothing here can reach a sign-in.
		if (aIdentity != nullptr) {
			configuration.Identity = *aIdentity;
		}
		configuration.Repositories.assign(aRepositories.begin(), aRepositories.end());
		if (aTheme != nullptr) {
			configuration.Theme = *aTheme;
		}
		if (aReview != nullptr) {
			configuration.Review = *aReview;
		}
		for (std::size_t index = 0U; index < chosen.size(); ++index) {
			configuration.Agents.push_back(core::portable_agent_of(*chosen[index], ids[index]));
		}
		// RFC-BPR-0134 ([[BPR-2486]]). Each chosen agent's launch profile on
		// its own, under the agent's name, in the profile's order.
		for (const auto& entry : aSnapshot.Agents.Agents) {
			if (std::ranges::contains(aLaunchProfiles, entry.Id)) {
				if (auto profile = core::portable_launch_profile_of(entry)) {
					configuration.LaunchProfiles.push_back(std::move(*profile));
				}
			}
		}
		const auto local = local_prompts(aSnapshot);
		for (const auto& prompt : local) {
			const auto pick = std::ranges::find(aPrompts, prompt.Purpose, &exported_prompt::Purpose);
			if (pick != aPrompts.end()) {
				configuration.Prompts.push_back(core::portable_prompt_of(prompt, pick->BuiltIn));
			}
		}
		for (const auto* const workflow : workflows) {
			auto shared = workflow->Workflow;
			for (auto& action : shared.Actions) {
				if (action.Binding != core::workflow_binding::agent) {
					continue;
				}
				const auto* const binding = core::bound_agent(*workflow, action.Id);
				const auto        named   = binding == nullptr ? names.end() : std::ranges::find(names, binding->AgentName);
				if (named == names.end()) {
					return std::nullopt;
				}
				action.Agent = ids[static_cast<std::size_t>(named - names.begin())];
			}
			configuration.Workflows.push_back(std::move(shared));
		}
		if (aPack != nullptr) {
			configuration.PromptPack   = aPack->Pack;
			configuration.PromptMacros = aPack->Macros;
		}
		return core::encode_agent_configuration(configuration);
	}

	auto snapshot_after_export(const agent_configuration_snapshot& aBefore, const core::prompt_pack_export& aPack) -> agent_configuration_snapshot
	{
		auto after = aBefore;
		if (aPack.After != aBefore.PromptMacros.Differences) {
			after.PromptMacros.Differences = aPack.After;
			after.PromptMacros.Revision    = aBefore.PromptMacros.Revision + 1U;
		}
		return after;
	}

	auto default_workflow_agents(const agent_configuration_preview& aPreview, const std::span<const core::agent_import_choice> aAgents, const std::size_t aItem)
		-> std::vector<core::workflow_agent_binding>
	{
		auto bindings = std::vector<core::workflow_agent_binding>{ };
		if (aItem >= aPreview.File.Workflows.size()) {
			return bindings;
		}
		const auto& entries = aPreview.Snapshot.Agents.Agents;
		for (const auto& action : aPreview.File.Workflows[aItem].Workflow.Actions) {
			if (action.Binding != core::workflow_binding::agent) {
				continue;
			}
			const auto item = std::ranges::find_if(aPreview.File.Agents, [&action](const core::decoded_agent& aAgent) { return aAgent.Agent.PortableId == action.Agent; });
			if (item == aPreview.File.Agents.end()) {
				continue;
			}
			const auto index  = static_cast<std::size_t>(item - aPreview.File.Agents.begin());
			const auto choice = std::ranges::find(aAgents, index, &core::agent_import_choice::Item);
			auto       name   = std::string{ };
			if (choice != aAgents.end() && choice->Action == core::agent_import_action::add) {
				name = choice->Name.empty() ? item->Agent.Name : choice->Name;
			} else if (choice != aAgents.end() && choice->Action != core::agent_import_action::leave) {
				const auto target = std::ranges::find(entries, choice->Target, &core::agent_entry::Id);
				name              = target == entries.end() ? std::string{ } : target->Name;
			} else if (const auto* const existing = core::colliding_agent(entries, item->Agent); existing != nullptr) {
				name = existing->Name;
			}
			if (!name.empty()) {
				bindings.push_back({ .Action = action.Id, .AgentName = std::move(name) });
			}
		}
		return bindings;
	}

	auto snapshot_after_import(const agent_configuration_snapshot& aBefore, const core::agent_configuration_result& aResult, const std::span<const std::uint32_t> aReplaced,
							   const std::function<std::string()>& aMint) -> agent_configuration_snapshot
	{
		auto after          = aBefore;
		after.Agents.Agents = aResult.Agents;
		for (auto& entry : after.Agents.Agents) {
			if (entry.Identity.empty() && aMint) {
				entry.Identity = aMint();
			}
		}
		std::erase_if(after.Agents.EntryChecks, [&aReplaced](const agent_entry_check_record& aRecord) { return std::ranges::contains(aReplaced, aRecord.Id); });
		if (!after.Agents.AgentsMoved && !after.Agents.Agents.empty()) {
			after.Agents.AgentsMoved = true;
		}
		for (const auto& prompt : aResult.Prompts) {
			if (prompt.RecoveryOnly) {
				continue;
			}
			if (const auto flow = core::find_flow(prompt.Purpose)) {
				after.Hooks.flow(*flow) = { .Text = prompt.Override, .WrittenAgainst = prompt.Override.empty() ? std::string{ } : prompt.WrittenAgainst.value_or(std::string{ }) };
			} else if (const auto hook = prompt_hook(prompt.Purpose); hook && core::feature_hook(*hook)) {
				const auto index             = static_cast<std::size_t>(*hook);
				after.Hooks.Overrides[index] = prompt.Override;
				after.WrittenAgainst[index]  = prompt.Override.empty() ? std::nullopt : prompt.WrittenAgainst;
			}
		}
		if (after.Hooks != aBefore.Hooks) {
			after.Hooks.Revision = aBefore.Hooks.Revision + 1U;
		}
		return after;
	}

	namespace {
		[[nodiscard]] auto apply_with_copies(agent_configuration_store_port& aStore, const agent_configuration_snapshot& aBefore, const agent_configuration_snapshot& aAfter, const std::span<const core::portable_prompt> aEdits, const prompt_copy_writer& aWriter) -> agent_configuration_outcome
		{
			if (aEdits.empty()) {
				return aStore.apply(aBefore, aAfter);
			}
			if (!aWriter) {
				return agent_configuration_outcome::storage_failed;
			}
			const auto current = aStore.load();
			if (!current) {
				return agent_configuration_outcome::storage_failed;
			}
			if (*current != aBefore) {
				return agent_configuration_outcome::changed_since;
			}
			auto receipts = std::vector<saved_prompt_copy>{ };
			for (const auto& edit : aEdits) {
				auto filename = aWriter(edit.Purpose, edit.Text);
				if (!filename || filename->empty() || filename->size() > 255U || filename->find_first_of("/\\") != std::string::npos) {
					return agent_configuration_outcome::storage_failed;
				}
				receipts.push_back({ .Purpose = edit.Purpose, .Filename = std::move(*filename) });
			}
			return aStore.apply(aBefore, aAfter, receipts);
		}
	}
	auto recover_retired_prompts(agent_configuration_store_port& aStore, const prompt_copy_writer& aWriter) -> agent_configuration_outcome
	{
		const auto before = aStore.load();
		if (!before) {
			return agent_configuration_outcome::storage_failed;
		}
		auto after = *before;
		auto edits = std::vector<core::portable_prompt>{ };
		for (std::size_t index = 0U; index < core::writing_hook_count; ++index) {
			const auto hook = static_cast<core::writing_hook>(index);
			auto&      text = after.Hooks.Overrides[index];
			if (!text.empty() && !core::feature_hook(hook)) {
				edits.push_back({ .Purpose = std::string{ writing_hook_purpose(hook) }, .Text = text });
				text.clear();
				after.WrittenAgainst[index].reset();
			}
		}
		if (!edits.empty()) {
			++after.Hooks.Revision;
		}
		if (after.ReviewSkill) {
			edits.push_back({ .Purpose = std::string{ review_skill_purpose }, .Text = after.ReviewSkill->Text });
			after.ReviewSkill.reset();
		}
		return edits.empty() ? agent_configuration_outcome::applied : apply_with_copies(aStore, *before, after, edits, aWriter);
	}

	auto stable_name(const agent_configuration_outcome aOutcome) noexcept -> std::string_view
	{
		switch (aOutcome) {
		case agent_configuration_outcome::applied:        return "applied";
		case agent_configuration_outcome::changed_since:  return "changed_since";
		case agent_configuration_outcome::storage_failed: return "storage_failed";
		}
		return "storage_failed";
	}

	struct agent_configuration_host::implementation final : std::enable_shared_from_this<implementation>
	{
		explicit implementation(agent_configuration_dependencies aDependencies)
			: Dependencies{ std::move(aDependencies) }
		{ }

		template <typename Task, typename Settle>
		void off_lane(Task aTask, Settle aSettle)
		{
			if (Closing || Dependencies.Effects == nullptr || Dependencies.Decision == nullptr) {
				return;
			}
			++Outstanding;
			try {
				Dependencies.Effects->post([self = shared_from_this(), task = std::move(aTask), settle = std::move(aSettle)]() mutable {
					auto result = std::optional<decltype(task())>{ };
					if (!self->Closing) {
						try {
							result.emplace(task());
						} catch (...) { }
					}
					try {
						self->Dependencies.Decision->post([owner = self, reply = std::move(settle), answer = std::move(result)]() mutable {
							--owner->Outstanding;
							if (!owner->Closing && answer) {
								reply(std::move(*answer));
							}
						});
					} catch (...) {
						--self->Outstanding;
					}
				});
			} catch (...) {
				--Outstanding;
			}
		}

		agent_configuration_dependencies Dependencies;
		std::atomic<bool>                Closing{ false };
		std::atomic<std::size_t>         Outstanding{ 0U };
	};

	agent_configuration_host::agent_configuration_host(agent_configuration_dependencies aDependencies)
		: Implementation{ std::make_shared<implementation>(std::move(aDependencies)) }
	{ }

	agent_configuration_host::~agent_configuration_host() { shutdown(); }

	void agent_configuration_host::snapshot(std::function<void(std::optional<agent_configuration_snapshot>)> aAnswered)
	{
		auto* const store = Implementation->Dependencies.Store;
		Implementation->off_lane([store] { return store == nullptr ? std::optional<agent_configuration_snapshot>{ } : store->load(); },
								 [answered = std::move(aAnswered)](std::optional<agent_configuration_snapshot> aSnapshot) {
									 if (answered) {
										 answered(std::move(aSnapshot));
									 }
								 });
	}

	void agent_configuration_host::write(std::string aPath, std::string aBytes, std::function<void(bool)> aAnswered)
	{
		auto writer = Implementation->Dependencies.WriteFile;
		Implementation->off_lane([writer, path = std::move(aPath), bytes = std::move(aBytes)] { return writer && writer(path, bytes); },
								 [answered = std::move(aAnswered)](const bool aWritten) {
									 if (answered) {
										 answered(aWritten);
									 }
								 });
	}

	void check_imported_launches(core::decoded_configuration& aFile)
	{
		for (auto& item : aFile.Agents) {
			if (item.Problem || !item.Agent.Launch) {
				continue;
			}
			const auto entry = core::imported_entry(item.Agent, { .Program = "/bound-on-import", .AcceptHardening = true }, nullptr);
			if (inspect_entry_launches(entry)) {
				item.Problem = core::configuration_item_problem::refused_launch_profile;
			}
		}
		for (auto& item : aFile.LaunchProfiles) {
			if (item.Problem) {
				continue;
			}
			const auto protocol = core::protocol_of(item.Item.Profile.Base);
			const auto host     = core::agent_entry{ .Name = "Launch profile", .Protocol = protocol, .Program = "/bound-on-import" };
			const auto applied  = core::entry_with_launch_profile(host, item.Item.Profile, true);
			if (!applied || inspect_entry_launches(*applied)) {
				item.Problem = core::configuration_item_problem::refused_launch_profile;
			}
		}
	}

	void agent_configuration_host::read(std::string aPath, std::function<void(std::expected<agent_configuration_preview, agent_configuration_read_error>)> aAnswered)
	{
		auto* const store  = Implementation->Dependencies.Store;
		auto        reader = Implementation->Dependencies.ReadFile;
		Implementation->off_lane(
			[store, reader, path = std::move(aPath)]() -> std::expected<agent_configuration_preview, agent_configuration_read_error> {
				const auto bytes = reader ? reader(path, core::maximum_agent_configuration_bytes) : std::nullopt;
				if (!bytes) {
					return std::unexpected(agent_configuration_read_error{ });
				}
				auto snapshot = store == nullptr ? std::nullopt : store->load();
				if (!snapshot) {
					return std::unexpected(agent_configuration_read_error{ });
				}
				auto preview    = agent_configuration_preview{ .Snapshot = std::move(*snapshot) };
				preview.Prompts = import_prompts(preview.Snapshot);
				auto decoded    = core::decode_agent_configuration(*bytes, preview.Prompts);
				if (!decoded) {
					return std::unexpected(agent_configuration_read_error{ .Refusal = decoded.error() });
				}
				preview.File = std::move(*decoded);
				check_imported_launches(preview.File);
				return preview;
			},
			[answered = std::move(aAnswered)](std::expected<agent_configuration_preview, agent_configuration_read_error> aPreview) {
				if (answered) {
					answered(std::move(aPreview));
				}
			});
	}

	void agent_configuration_host::apply(const agent_configuration_preview& aPreview, std::vector<core::agent_import_choice> aAgents, std::vector<std::size_t> aPrompts,
										 std::function<void(applied)> aAnswered, std::vector<core::workflow_import_choice> aWorkflows, core::prompt_pack_choices aPack,
										 std::vector<core::launch_profile_import_choice> aLaunchProfiles)
	{
		auto result = core::apply_agent_configuration(aPreview.Snapshot.Agents.Agents, aPreview.Prompts, aPreview.File, aAgents, aPrompts, aLaunchProfiles);
		if (!result) {
			if (aAnswered) {
				aAnswered(std::unexpected(result.error()));
			}
			return;
		}
		// RFC-BPR-0134 ([[BPR-2486]], AC04). An entry whose launch the import
		// changed is rendered with its own fixed arguments before anything is
		// written.
		for (const auto& entry : result->Agents) {
			const auto before  = std::ranges::find(aPreview.Snapshot.Agents.Agents, entry.Id, &core::agent_entry::Id);
			const auto changed = before == aPreview.Snapshot.Agents.Agents.end() || core::entry_launch_profile(*before) != core::entry_launch_profile(entry) || before->Arguments != entry.Arguments;
			if (changed && entry.Launch && inspect_entry_launches(entry)) {
				if (aAnswered) {
					aAnswered(std::unexpected(core::configuration_apply_error{ .Refusal = core::configuration_apply_refusal::refused_list, .Entry = core::agent_entry_refusal::launch_breaks_checks }));
				}
				return;
			}
		}
		// [[BPR-2032]]. Workflows apply with the same choice, all or none.
		for (auto& choice : aWorkflows) {
			if (choice.Agents.empty()) {
				choice.Agents = default_workflow_agents(aPreview, aAgents, choice.Item);
			}
		}
		auto workflows = core::apply_workflow_choices(aPreview.Snapshot.Workflows, aPreview.File.Workflows, aWorkflows);
		if (!workflows) {
			if (aAnswered) {
				aAnswered(std::unexpected(core::configuration_apply_error{ .Refusal = core::configuration_apply_refusal::unusable_item, .Item = workflows.error().Item, .Workflow = workflows.error() }));
			}
			return;
		}
		auto after      = snapshot_after_import(aPreview.Snapshot, *result, result->Replaced, Implementation->Dependencies.MintIdentity);
		after.Workflows = std::move(*workflows);
		// RFC-BPR-0125 AC24. The prompt pack merges into the prompts with the
		// rest, all or none; the core decides every prompt.
		if (aPreview.File.PromptPack) {
			auto prompts = core::apply_prompt_pack_import(aPreview.Snapshot.PromptMacros.Differences, core::shipped_prompt_macros(), *aPreview.File.PromptPack, aPack);
			if (!prompts) {
				if (aAnswered) {
					aAnswered(std::unexpected(core::configuration_apply_error{ .Refusal = core::configuration_apply_refusal::unusable_item, .PromptPack = prompts.error() }));
				}
				return;
			}
			if (*prompts != aPreview.Snapshot.PromptMacros.Differences) {
				after.PromptMacros.Differences = std::move(*prompts);
				after.PromptMacros.Revision    = aPreview.Snapshot.PromptMacros.Revision + 1U;
			}
		}
		auto* const store = Implementation->Dependencies.Store;
		Implementation->off_lane(
			[store, before = aPreview.Snapshot, after, edits = std::move(result->Recovered), writer = Implementation->Dependencies.SavePromptCopy]() { return store == nullptr ? agent_configuration_outcome::storage_failed : apply_with_copies(*store, before, after, edits, writer); },
			[answered = std::move(aAnswered), after](const agent_configuration_outcome aOutcome) {
				if (answered) {
					answered(std::pair{ aOutcome, after });
				}
			});
	}

	void agent_configuration_host::present_saved_prompts(std::function<bool(const std::vector<saved_prompt_copy>&)> aPresent)
	{
		auto* const store = Implementation->Dependencies.Store;
		if (!store || !aPresent) {
			return;
		}
		Implementation->off_lane([store] { return store->pending_prompt_copies(); },
								 [owner = Implementation, store, present = std::move(aPresent)](const std::vector<saved_prompt_copy>& aPending) {
									 if (!aPending.empty() && present(aPending)) {
										 owner->off_lane([store, through = aPending.back().Sequence] { return store->acknowledge_prompt_copies(through); }, [](bool) { });
									 }
								 });
	}
	void agent_configuration_host::record_export(agent_configuration_snapshot aBefore, agent_configuration_snapshot aAfter, std::function<void(agent_configuration_outcome)> aAnswered)
	{
		auto* const store = Implementation->Dependencies.Store;
		Implementation->off_lane(
			[store, before = std::move(aBefore), after = std::move(aAfter)]() { return store == nullptr ? agent_configuration_outcome::storage_failed : store->apply(before, after); },
			[answered = std::move(aAnswered)](const agent_configuration_outcome aOutcome) {
				if (answered) {
					answered(aOutcome);
				}
			});
	}

	void agent_configuration_host::record_written_against(const core::writing_hook aHook, std::string aText)
	{
		auto* const store = Implementation->Dependencies.Store;
		Implementation->off_lane([store, aHook, text = std::move(aText)] { return store != nullptr && store->record_written_against(aHook, text, writing_hook_version_of(aHook)); },
								 [](bool) { });
	}

	void agent_configuration_host::shutdown() noexcept { Implementation->Closing = true; }

	auto agent_configuration_host::is_quiescent() const noexcept -> bool { return Implementation->Outstanding == 0U; }
} // namespace bpr::application
