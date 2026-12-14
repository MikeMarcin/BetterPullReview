#include "bpr/core/agent_configuration.hpp"

#include "bpr/core/hex.hpp"
#include "bpr/core/json_preflight.hpp"
#include "bpr/core/profile_window.hpp"
#include "bpr/core/prompt_request.hpp"
#include "bpr/core/review_preparation.hpp"
#include "bpr/core/review_skill.hpp"
#include "bpr/core/utf8.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <iterator>
#include <limits>
#include <map>
#include <ranges>
#include <set>
#include <utility>

namespace bpr::core::detail {
	/// The file as glaze reads and writes it. Optional members are left out
	/// when absent, so the bytes hold only what an item has.
	struct wire_agent
	{
		std::string                PortableId;
		std::string                Name;
		std::string                Protocol;
		std::optional<std::string> Preset;
		std::optional<std::string> ProgramName;
		std::vector<std::string>   Arguments;
		std::vector<std::string>   CheckArguments;
		std::string                Model;
		std::string                Effort;
		bool                       StrictRunChecks = true;
		bool                       ScratchStarts   = true;
		bool                       BuildsAndTests  = false;
		std::string                McpServers;
		/// RFC-BPR-0132 ([[BPR-2436]]). Optional on read so files written
		/// before it read as Off.
		std::optional<std::string> WebSearch;
		std::string                Instructions;
		/// [[BPR-2307]]. Left out when off.
		std::optional<bool> LauncherSandbox;
		/// [[BPR-2463]]. Left out when native.
		std::optional<std::string> Skills;
		/// RFC-BPR-0134 ([[BPR-2486]]). Left out on its Standard; read on
		/// its own (`decode_launch`), so a member this version does not know
		/// refuses the profile rather than being skipped.
		std::optional<glz::raw_json> Launch;
	};
	/// [[BPR-2486]]. A launch profile as the file writes it: its
	/// differences from its Standard, by stable name.
	struct wire_launch_yours
	{
		std::string              After;
		std::vector<std::string> Arguments;
	};
	struct wire_launch
	{
		std::uint32_t                                 Schema = 0U;
		std::string                                   Base;
		std::uint32_t                                 Revision = 0U;
		std::optional<std::vector<std::string>>       Order;
		std::optional<std::string>                    Folders;
		std::optional<std::string>                    WorkFolder;
		std::optional<std::string>                    Rules;
		std::optional<std::string>                    Print;
		std::optional<std::string>                    WritingSettings;
		std::optional<std::string>                    Instructions;
		std::optional<std::string>                    Skills;
		std::optional<std::vector<wire_launch_yours>> Yours;
	};
	/// [[BPR-2486]]. One profile of the Launch profiles section.
	struct wire_launch_item
	{
		std::string   Name;
		glz::raw_json Launch;
	};
	struct wire_prompt
	{
		std::optional<std::string> Result;
		std::string                Purpose;
		std::string                Origin;
		std::optional<std::string> WrittenAgainst;
		std::optional<std::string> WrittenAgainstSha256;
		std::string                Text;
	};
	/// [[BPR-2198]]. Identity and Repositories: hosts, logins and
	/// repository names, never a sign-in.
	struct wire_profile_account
	{
		std::string Host;
		std::string Login;
	};
	struct wire_profile_identity
	{
		std::string                       ProfileName;
		std::vector<wire_profile_account> Accounts;
	};
	struct wire_profile_repository
	{
		std::optional<std::string> Host;
		std::string                Repository;
		bool                       Saved    = false;
		bool                       Followed = false;
	};
	/// [[BPR-2283]]. The Theme section: the base by name and each role's
	/// colour, keyed by the role's stable identifier.
	struct wire_theme
	{
		std::string                        Base;
		std::map<std::string, std::string> Colors;
	};
	struct wire_file
	{
		glz::raw_json              Guide;
		std::string                Format;
		std::uint32_t              Version = 0U;
		std::optional<std::string> Label;
		std::string                ExportedBy;
		std::vector<wire_agent>    Agents;
		std::vector<wire_prompt>   Prompts;
		/// Each section after Prompts is left out when it is not exported.
		std::optional<glz::raw_json>                        Workflows;
		std::optional<wire_profile_identity>                Identity;
		std::optional<std::vector<wire_profile_repository>> Repositories;
		/// RFC-BPR-0125 AC24.
		std::optional<glz::raw_json> PromptPack;
		/// [[BPR-2283]].
		std::optional<wire_theme> Theme;
		/// [[BPR-2301]]. Each member read on its own, so one this version
		/// does not know, or a value of the wrong kind, is left out rather
		/// than refusing the file.
		std::optional<std::map<std::string, glz::raw_json>> Review;
		/// [[BPR-2486]].
		std::optional<std::vector<wire_launch_item>> LaunchProfiles;
	};
	/// Top-level shape on read: unknown top-level keys still refuse, while
	/// each agent object is decoded with unknown keys skipped so a newer
	/// agent field never refuses an older importer (RFC-BPR-0132 AC05).
	struct wire_file_read
	{
		std::optional<glz::raw_json>                        Guide;
		std::string                                         Format;
		std::uint32_t                                       Version = 0U;
		std::optional<std::string>                          Label;
		std::string                                         ExportedBy;
		std::vector<glz::raw_json>                          Agents;
		std::vector<wire_prompt>                            Prompts;
		std::optional<glz::raw_json>                        Workflows;
		std::optional<wire_profile_identity>                Identity;
		std::optional<std::vector<wire_profile_repository>> Repositories;
		std::optional<glz::raw_json>                        PromptPack;
		std::optional<wire_theme>                           Theme;
		std::optional<std::map<std::string, glz::raw_json>> Review;
		/// [[BPR-2486]]. Each item read on its own, so one this version
		/// cannot read is refused alone.
		std::optional<std::vector<glz::raw_json>> LaunchProfiles;
	};
	/// Only the head, read first so a newer or foreign file is named as such.
	struct wire_head
	{
		std::string   Format;
		std::uint32_t Version = 0U;
	};
} // namespace bpr::core::detail

template <>
struct glz::meta<bpr::core::detail::wire_agent>
{
	using value_type            = bpr::core::detail::wire_agent;
	static constexpr auto value = object("id", &value_type::PortableId, "name", &value_type::Name, "protocol", &value_type::Protocol, "preset", &value_type::Preset, "program_name", &value_type::ProgramName,
										 "arguments", &value_type::Arguments, "check_arguments", &value_type::CheckArguments, "model", &value_type::Model, "effort", &value_type::Effort,
										 "strict_run_checks", &value_type::StrictRunChecks, "scratch_starts", &value_type::ScratchStarts, "builds_and_tests", &value_type::BuildsAndTests,
										 "mcp_servers", &value_type::McpServers, "web_search", &value_type::WebSearch, "instructions", &value_type::Instructions, "launcher_sandbox", &value_type::LauncherSandbox, "skills", &value_type::Skills,
										 "launch", &value_type::Launch);
};
template <>
struct glz::meta<bpr::core::detail::wire_launch_yours>
{
	using value_type            = bpr::core::detail::wire_launch_yours;
	static constexpr auto value = object("after", &value_type::After, "arguments", &value_type::Arguments);
};
template <>
struct glz::meta<bpr::core::detail::wire_launch>
{
	using value_type            = bpr::core::detail::wire_launch;
	static constexpr auto value = object("schema", &value_type::Schema, "base", &value_type::Base, "revision", &value_type::Revision, "order", &value_type::Order, "folders", &value_type::Folders,
										 "work_folder", &value_type::WorkFolder, "rules", &value_type::Rules, "print", &value_type::Print, "writing_settings", &value_type::WritingSettings,
										 "instructions", &value_type::Instructions, "skills", &value_type::Skills, "yours", &value_type::Yours);
};
template <>
struct glz::meta<bpr::core::detail::wire_launch_item>
{
	using value_type            = bpr::core::detail::wire_launch_item;
	static constexpr auto value = object("name", &value_type::Name, "launch", &value_type::Launch);
};
template <>
struct glz::meta<bpr::core::detail::wire_prompt>
{
	using value_type            = bpr::core::detail::wire_prompt;
	static constexpr auto value = object("purpose", &value_type::Purpose, "result", &value_type::Result, "origin", &value_type::Origin, "written_against", &value_type::WrittenAgainst, "written_against_sha256",
										 &value_type::WrittenAgainstSha256, "text", &value_type::Text);
};
template <>
struct glz::meta<bpr::core::detail::wire_profile_account>
{
	using value_type            = bpr::core::detail::wire_profile_account;
	static constexpr auto value = object("host", &value_type::Host, "login", &value_type::Login);
};
template <>
struct glz::meta<bpr::core::detail::wire_profile_identity>
{
	using value_type            = bpr::core::detail::wire_profile_identity;
	static constexpr auto value = object("profile_name", &value_type::ProfileName, "accounts", &value_type::Accounts);
};
template <>
struct glz::meta<bpr::core::detail::wire_profile_repository>
{
	using value_type            = bpr::core::detail::wire_profile_repository;
	static constexpr auto value = object("host", &value_type::Host, "repository", &value_type::Repository, "saved", &value_type::Saved, "followed", &value_type::Followed);
};
template <>
struct glz::meta<bpr::core::detail::wire_theme>
{
	using value_type            = bpr::core::detail::wire_theme;
	static constexpr auto value = object("base", &value_type::Base, "colors", &value_type::Colors);
};
template <>
struct glz::meta<bpr::core::detail::wire_file>
{
	using value_type            = bpr::core::detail::wire_file;
	static constexpr auto value = object("format", &value_type::Format, "version", &value_type::Version, "label", &value_type::Label, "exported_by", &value_type::ExportedBy, "agents", &value_type::Agents,
										 "guide", &value_type::Guide, "prompts", &value_type::Prompts, "workflows", &value_type::Workflows, "identity", &value_type::Identity, "repositories", &value_type::Repositories, "prompt_pack", &value_type::PromptPack,
										 "theme", &value_type::Theme, "review", &value_type::Review, "launch_profiles", &value_type::LaunchProfiles);
};
template <>
struct glz::meta<bpr::core::detail::wire_file_read>
{
	using value_type            = bpr::core::detail::wire_file_read;
	static constexpr auto value = object("format", &value_type::Format, "version", &value_type::Version, "label", &value_type::Label, "exported_by", &value_type::ExportedBy, "agents", &value_type::Agents,
										 "guide", &value_type::Guide, "prompts", &value_type::Prompts, "workflows", &value_type::Workflows, "identity", &value_type::Identity, "repositories", &value_type::Repositories, "prompt_pack", &value_type::PromptPack,
										 "theme", &value_type::Theme, "review", &value_type::Review, "launch_profiles", &value_type::LaunchProfiles);
};
template <>
struct glz::meta<bpr::core::detail::wire_head>
{
	using value_type            = bpr::core::detail::wire_head;
	static constexpr auto value = object("format", &value_type::Format, "version", &value_type::Version);
};

namespace bpr::core {
	namespace {
		constexpr auto strict_options = glz::opts{ .error_on_unknown_keys = true };
		constexpr auto head_options   = glz::opts{ .error_on_unknown_keys = false };
		constexpr auto write_options  = glz::opts{ .prettify = true };

		[[nodiscard]] auto plain(const std::string_view aText) noexcept -> bool
		{
			return utf8::valid(aText) && std::ranges::none_of(aText, [](const char aByte) { return static_cast<unsigned char>(aByte) < 0x20U || aByte == 0x7F; });
		}

		[[nodiscard]] auto protocol_of(const std::string_view aName) noexcept -> std::optional<agent_protocol>
		{
			for (std::size_t index = 0U; index < agent_protocol_count; ++index) {
				if (stable_name(static_cast<agent_protocol>(index)) == aName) {
					return static_cast<agent_protocol>(index);
				}
			}
			return std::nullopt;
		}

		[[nodiscard]] auto preset_of(const std::string_view aName) noexcept -> std::optional<setup_agent>
		{
			for (std::size_t index = 0U; index < setup_agent_count; ++index) {
				if (stable_name(static_cast<setup_agent>(index)) == aName) {
					return static_cast<setup_agent>(index);
				}
			}
			return std::nullopt;
		}

		/// A program this agent must be given on the recipient's computer:
		/// every agent but Claude Code's and Codex's own.
		[[nodiscard]] auto needs_program(const portable_agent& aAgent) noexcept -> bool
		{
			return !aAgent.Preset || *aAgent.Preset == setup_agent::plain_text_harness || aAgent.Protocol == agent_protocol::external_terminal;
		}

		[[nodiscard]] auto file_name(const std::string_view aPath) -> std::string
		{
			const auto slash = aPath.find_last_of("/\\");
			return std::string{ slash == std::string_view::npos ? aPath : aPath.substr(slash + 1U) };
		}

		[[nodiscard]] auto valid_portable_id(const std::string_view aId) noexcept -> bool
		{
			return !aId.empty() && aId.size() <= maximum_portable_id_bytes
				&& std::ranges::all_of(aId, [](const char aByte) { return (aByte >= 'a' && aByte <= 'z') || (aByte >= '0' && aByte <= '9') || aByte == '-'; });
		}

		constexpr auto launch_write_options = glz::opts{ .prettify = true };

		[[nodiscard]] auto value_form_name(const launch_value_form aForm) -> std::string { return aForm == launch_value_form::joined ? "joined" : "separate"; }

		[[nodiscard]] auto value_form_of(const std::string_view aName) noexcept -> std::optional<launch_value_form>
		{
			if (aName == "joined") {
				return launch_value_form::joined;
			}
			if (aName == "separate") {
				return launch_value_form::separate;
			}
			return std::nullopt;
		}

		/// RFC-BPR-0134 ([[BPR-2486]]). A profile's differences as the file
		/// writes them: one member a line, indented to sit as a member of an
		/// item of the file's agents or launch profiles, three levels in.
		[[nodiscard]] auto encode_launch(const launch_profile& aProfile) -> std::optional<std::string>
		{
			const auto profile = launch_profile_differences(aProfile);
			auto       wire    = detail::wire_launch{ .Schema = launch_profile_schema, .Base = std::string{ stable_name(profile.Base) }, .Revision = profile.BaseRevision };
			if (!profile.Order.empty()) {
				wire.Order.emplace();
				for (const auto part : profile.Order) {
					wire.Order->emplace_back(stable_name(part));
				}
			}
			if (profile.Folders) {
				wire.Folders = value_form_name(*profile.Folders);
			}
			if (profile.WorkFolder) {
				wire.WorkFolder = value_form_name(*profile.WorkFolder);
			}
			if (profile.Rules) {
				wire.Rules = *profile.Rules == launch_list_form::commas ? "commas" : "one_per_argument";
			}
			if (profile.LongPrint) {
				wire.Print = *profile.LongPrint ? "long" : "short";
			}
			if (profile.WritingSettings) {
				wire.WritingSettings = *profile.WritingSettings ? "sent" : "not_sent";
			}
			if (profile.Instructions) {
				wire.Instructions = std::string{ stable_name(*profile.Instructions) };
			}
			if (profile.Skills) {
				wire.Skills = std::string{ stable_name(*profile.Skills) };
			}
			if (!profile.Yours.empty()) {
				wire.Yours.emplace();
				for (const auto& group : profile.Yours) {
					wire.Yours->push_back({ .After = std::string{ stable_name(group.After) }, .Arguments = group.Arguments });
				}
			}
			auto bytes = std::string{ };
			if (glz::write<launch_write_options>(wire, bytes)) {
				return std::nullopt;
			}
			auto indented = std::string{ };
			for (const auto byte : bytes) {
				indented.push_back(byte);
				if (byte == '\n') {
					indented.append("         ");
				}
			}
			return indented;
		}

		/// Why a profile of the file cannot be applied, or none.
		struct launch_refusal
		{
			configuration_item_problem            Problem = configuration_item_problem::refused_launch_profile;
			std::optional<launch_profile_problem> Rule;
		};

		/// RFC-BPR-0134 ([[BPR-2486]]). A profile of the file, checked on the
		/// way in: a member, part, option, form, schema or revision this
		/// version does not have is a newer BetterPullReview's, and one that
		/// breaks a rule of its own is refused (`inspect_launch_profile`).
		/// Nothing of a refused profile is kept.
		[[nodiscard]] auto decode_launch(const std::string_view aBytes) -> std::expected<launch_profile, launch_refusal>
		{
			const auto newer = std::unexpected(launch_refusal{ .Problem = configuration_item_problem::newer_launch_profile });
			auto       wire  = detail::wire_launch{ };
			if (glz::read<strict_options>(wire, aBytes)) {
				return newer;
			}
			const auto base = parse_launch_standard(wire.Base);
			if (wire.Schema > launch_profile_schema || !base || wire.Revision > launch_standard_revision(*base)) {
				return newer;
			}
			if (wire.Schema == 0U || wire.Revision == 0U) {
				return std::unexpected(launch_refusal{ });
			}
			auto profile         = standard_launch_profile(*base);
			profile.BaseRevision = wire.Revision;
			for (const auto& name : wire.Order.value_or(std::vector<std::string>{ })) {
				const auto part = parse_launch_part(name);
				if (!part) {
					return newer;
				}
				profile.Order.push_back(*part);
			}
			const auto form = [](const std::optional<std::string>& aName, std::optional<launch_value_form>& aInto) {
				if (aName) {
					aInto = value_form_of(*aName);
					return aInto.has_value();
				}
				return true;
			};
			const auto pick = [](const std::optional<std::string>& aName, const std::string_view aYes, const std::string_view aNo, std::optional<bool>& aInto) {
				if (aName) {
					if (*aName != aYes && *aName != aNo) {
						return false;
					}
					aInto = *aName == aYes;
				}
				return true;
			};
			auto commas = std::optional<bool>{ };
			if (!form(wire.Folders, profile.Folders) || !form(wire.WorkFolder, profile.WorkFolder) || !pick(wire.Rules, "commas", "one_per_argument", commas)
				|| !pick(wire.Print, "long", "short", profile.LongPrint) || !pick(wire.WritingSettings, "sent", "not_sent", profile.WritingSettings)) {
				return newer;
			}
			if (commas) {
				profile.Rules = *commas ? launch_list_form::commas : launch_list_form::one_per_argument;
			}
			if (wire.Instructions) {
				profile.Instructions = parse_agent_instruction_delivery(*wire.Instructions);
				if (!profile.Instructions) {
					return newer;
				}
			}
			if (wire.Skills) {
				profile.Skills = parse_skill_delivery(*wire.Skills);
				if (!profile.Skills) {
					return newer;
				}
			}
			for (auto& group : wire.Yours.value_or(std::vector<detail::wire_launch_yours>{ })) {
				const auto after = parse_launch_part(group.After);
				if (!after) {
					return newer;
				}
				profile.Yours.push_back({ .After = *after, .Arguments = std::move(group.Arguments) });
			}
			if (const auto problem = inspect_launch_profile(profile)) {
				if (*problem == launch_profile_problem::newer_revision) {
					return newer;
				}
				return std::unexpected(launch_refusal{ .Rule = problem });
			}
			return profile;
		}

		/// [[BPR-2486]]. \p aProfile with whether it sends its hardening
		/// part said outright, so moving it to another Standard keeps it.
		[[nodiscard]] auto with_hardening_said(launch_profile aProfile, const bool aAccepted) -> launch_profile
		{
			if (protocol_of(aProfile.Base) == agent_protocol::claude_stream_json) {
				aProfile.WritingSettings = !aAccepted || sends_writing_settings(aProfile);
			}
			return aProfile;
		}

		[[nodiscard]] auto valid_version_text(const std::string_view aText) noexcept -> bool
		{
			return !aText.empty() && aText.size() <= maximum_prompt_version_bytes && plain(aText);
		}

		[[nodiscard]] auto digest_of_hex(const std::string_view aHex) -> std::optional<std::array<std::uint8_t, 32>>
		{
			if (aHex.size() != 64U) {
				return std::nullopt;
			}
			auto       digest = std::array<std::uint8_t, 32>{ };
			const auto nibble = [](const char aByte) -> int {
				return aByte >= '0' && aByte <= '9' ? aByte - '0' : aByte >= 'a' && aByte <= 'f' ? aByte - 'a' + 10
																								 : -1;
			};
			for (std::size_t index = 0U; index < digest.size(); ++index) {
				const auto high = nibble(aHex[index * 2U]);
				const auto low  = nibble(aHex[(index * 2U) + 1U]);
				if (high < 0 || low < 0) {
					return std::nullopt;
				}
				digest[index] = static_cast<std::uint8_t>((high << 4) | low);
			}
			return digest;
		}

		[[nodiscard]] auto valid_prompt_text(const prompt_kind aKind, const std::string_view aText) -> bool
		{
			if (aText.empty()) {
				return false;
			}
			if (aKind == prompt_kind::review_skill) {
				return inspect_review_skill(aText).has_value();
			}
			const auto limit = aKind == prompt_kind::question ? maximum_review_skill_bytes : maximum_writing_instruction_bytes;
			return aText.size() <= limit && valid_writing_utf8(aText);
		}

		[[nodiscard]] auto valid_host(const std::string_view aHost) noexcept -> bool
		{
			return !aHost.empty() && aHost.size() <= maximum_host_bytes
				&& std::ranges::all_of(aHost, [](const char aByte) { return (aByte >= 'a' && aByte <= 'z') || (aByte >= 'A' && aByte <= 'Z') || (aByte >= '0' && aByte <= '9') || aByte == '-' || aByte == '.' || aByte == ':'; });
		}

		[[nodiscard]] auto valid_login(const std::string_view aLogin) noexcept -> bool
		{
			return !aLogin.empty() && aLogin.size() <= maximum_login_bytes
				&& std::ranges::all_of(aLogin, [](const char aByte) { return (aByte >= 'a' && aByte <= 'z') || (aByte >= 'A' && aByte <= 'Z') || (aByte >= '0' && aByte <= '9') || aByte == '-' || aByte == '_'; });
		}

		/// "owner/name": one slash, neither part empty, GitHub's characters.
		[[nodiscard]] auto valid_repository_name(const std::string_view aName) noexcept -> bool
		{
			const auto slash = aName.find('/');
			if (slash == std::string_view::npos) {
				return false;
			}
			const auto owner = aName.substr(0U, slash);
			const auto name  = aName.substr(slash + 1U);
			if (owner.starts_with('.') || name == "." || name == "..") {
				return false;
			}
			return aName.size() <= maximum_repository_name_bytes && slash != std::string_view::npos && slash != 0U && slash + 1U < aName.size()
				&& aName.find('/', slash + 1U) == std::string_view::npos
				&& std::ranges::all_of(aName, [](const char aByte) { return (aByte >= 'a' && aByte <= 'z') || (aByte >= 'A' && aByte <= 'Z') || (aByte >= '0' && aByte <= '9') || aByte == '-' || aByte == '_' || aByte == '.' || aByte == '/'; });
		}

		[[nodiscard]] auto same_host(const std::string_view aLeft, const std::string_view aRight) noexcept -> bool
		{
			return aLeft.size() == aRight.size() && std::ranges::equal(aLeft, aRight, [](const char aA, const char aB) {
					   const auto lower = [](const char aByte) { return aByte >= 'A' && aByte <= 'Z' ? static_cast<char>(aByte - 'A' + 'a') : aByte; };
					   return lower(aA) == lower(aB);
				   });
		}

		[[nodiscard]] auto same_account(const portable_account& aLeft, const portable_account& aRight) noexcept -> bool
		{
			return same_host(aLeft.Host, aRight.Host) && same_host(aLeft.Login, aRight.Login);
		}

		/// The account signed in here on `aHost`, if any.
		[[nodiscard]] auto signed_in_on(const profile_facts& aHere, const std::string_view aHost) -> const portable_account*
		{
			const auto found = std::ranges::find_if(aHere.SignedIn, [aHost](const portable_account& aAccount) { return same_host(aAccount.Host, aHost); });
			return found == aHere.SignedIn.end() ? nullptr : &*found;
		}

		/// The entry an imported agent's own values make, with a stand-in
		/// program where it needs one, for the profile's validators.
		[[nodiscard]] auto inspect_portable(const portable_agent& aAgent) -> std::optional<agent_entry_refusal>
		{
			auto entry                  = imported_entry(aAgent, agent_import_choice{ .Program = needs_program(aAgent) ? "/bound-on-import" : "" }, nullptr);
			entry.StrictRunChecks       = true;
			entry.RelyOnLauncherSandbox = aAgent.RelyOnLauncherSandbox;
			if (!aAgent.ProgramName.empty() && (aAgent.ProgramName.size() > 255U || !plain(aAgent.ProgramName) || aAgent.ProgramName.find_first_of("/\\") != std::string::npos)) {
				return agent_entry_refusal::invalid_program;
			}
			return inspect_agent_entry(entry);
		}

		/// [[BPR-2198]]. Identity starts unchosen; each repository not here
		/// yet starts chosen unless it can only be saved and no account is
		/// signed in on its host ("Sign in to use").
		void plan_profile_sections(const decoded_configuration& aFile, const profile_facts& aHere, configuration_import_plan& aPlan)
		{
			if (aFile.Identity) {
				auto identity    = identity_import_plan{ };
				identity.Renames = aFile.Identity->ProfileName != aHere.ProfileName;
				for (const auto& account : aFile.Identity->Accounts) {
					const auto signedIn = std::ranges::any_of(aHere.SignedIn, [&account](const portable_account& aKnown) { return same_account(aKnown, account); });
					identity.Accounts.push_back(signedIn ? account_standing::signed_in : account_standing::sign_in_to_use);
				}
				const auto remembered = std::ranges::all_of(aFile.Identity->Accounts, [&aHere](const portable_account& aAccount) {
					return same_host(aAccount.Host, "github.com") || std::ranges::any_of(aHere.Remembered, [&aAccount](const portable_account& aKnown) { return same_host(aKnown.Host, aAccount.Host); });
				});
				identity.Standing     = !identity.Renames && remembered ? import_standing::unchanged : import_standing::updated;
				identity.Default      = false;
				aPlan.Identity        = identity;
			}
			for (const auto& repository : aFile.Repositories) {
				auto&      plan     = aPlan.Repositories.emplace_back();
				const auto saved    = !repository.Saved || std::ranges::any_of(aHere.Repositories, [&repository](const portable_repository& aKnown) {
					return aKnown.Saved && aKnown.Repository == repository.Repository && same_host(aKnown.Host, repository.Host);
				});
				const auto followed = !repository.Followed || std::ranges::any_of(aHere.Repositories, [&repository](const portable_repository& aKnown) {
					return aKnown.Followed && aKnown.Repository == repository.Repository;
				});
				if (saved && followed) {
					plan.Standing = import_standing::unchanged;
					continue;
				}
				plan.Standing    = import_standing::added;
				plan.SignInToUse = !saved && signed_in_on(aHere, repository.Host) == nullptr;
				// Following needs no account; saving alone does.
				plan.Default = !plan.SignInToUse || !followed;
			}
		}

		// [[BPR-2301]]. The Review section, one member at a time.

		template <class T>
		[[nodiscard]] auto json_of(const T& aValue) -> std::optional<glz::raw_json>
		{
			auto text = std::string{ };
			if (glz::write<glz::opts{ }>(aValue, text)) {
				return std::nullopt;
			}
			return glz::raw_json{ std::move(text) };
		}

		template <class T>
		[[nodiscard]] auto read_member(const glz::raw_json& aValue) -> std::optional<T>
		{
			auto value = T{ };
			if (glz::read<strict_options>(value, aValue.str)) {
				return std::nullopt;
			}
			return value;
		}

		[[nodiscard]] auto surface_setting(const reading_surface aSurface) noexcept -> review_setting
		{
			return static_cast<review_setting>(static_cast<std::size_t>(review_setting::threads_width) + static_cast<std::size_t>(aSurface));
		}

		[[nodiscard]] auto finish_setting(const std::size_t aVerdict) noexcept -> review_setting
		{
			return static_cast<review_setting>(static_cast<std::size_t>(review_setting::finish_comment) + aVerdict);
		}

		[[nodiscard]] auto reading_width_name(const reading_width aWidth) noexcept -> std::string_view
		{
			switch (aWidth) {
			case reading_width::narrow: return "narrow";
			case reading_width::medium: return "medium";
			case reading_width::wide:   return "wide";
			case reading_width::full:   return "full";
			}
			return "wide";
		}

		[[nodiscard]] auto finish_name(const review_finish_return aReturn) noexcept -> std::string_view
		{
			return aReturn == review_finish_return::home ? "home" : "pull_request";
		}

		[[nodiscard]] auto encode_review(const portable_review& aReview) -> std::optional<std::map<std::string, glz::raw_json>>
		{
			auto       members = std::map<std::string, glz::raw_json>{ };
			auto       failed  = false;
			const auto put     = [&members, &failed](const review_setting aSetting, std::optional<glz::raw_json> aValue) {
				if (!aValue) {
					failed = true;
					return;
				}
				members.emplace(std::string{ stable_name(aSetting) }, std::move(*aValue));
			};
			for (std::size_t index = 0U; index < review_choice_count; ++index) {
				const auto setting = static_cast<review_setting>(index);
				const auto names   = review_choice_names(setting);
				if (const auto& choice = aReview.Choices[index]; choice) {
					if (*choice >= names.size()) {
						return std::nullopt;
					}
					put(setting, json_of(std::string{ names[*choice] }));
				}
			}
			if (aReview.ReadingWidth) {
				if (!valid(*aReview.ReadingWidth)) {
					return std::nullopt;
				}
				put(review_setting::reading_width, json_of(std::string{ reading_width_name(*aReview.ReadingWidth) }));
			}
			for (std::size_t index = 0U; index < reading_surface_count; ++index) {
				const auto& surface = aReview.Surfaces[index];
				if (!surface) {
					continue;
				}
				const auto setting = surface_setting(static_cast<reading_surface>(index));
				switch (surface->Kind) {
				case reading_override_kind::reading_width: put(setting, json_of(std::string{ "reading_width" })); break;
				case reading_override_kind::full:          put(setting, json_of(std::string{ "full" })); break;
				case reading_override_kind::width:         put(setting, json_of(reading_override_of(surface->Width).Width)); break;
				}
			}
			if (aReview.LabelColumns) {
				auto labels = std::vector<std::string>{ };
				for (const auto label : labels_of(*aReview.LabelColumns)) {
					labels.emplace_back(stable_name(label));
				}
				put(review_setting::label_columns, json_of(labels));
			}
			if (aReview.CenterRibbonWidth) {
				put(review_setting::center_ribbon_width, json_of(*aReview.CenterRibbonWidth));
			}
			for (std::size_t index = 0U; index < aReview.FinishReview.size(); ++index) {
				if (const auto& finish = aReview.FinishReview[index]; finish) {
					put(finish_setting(index), json_of(std::string{ finish_name(*finish) }));
				}
			}
			if (failed) {
				return std::nullopt;
			}
			return members;
		}

		[[nodiscard]] auto setting_named(const std::string_view aName) noexcept -> std::optional<review_setting>
		{
			for (std::size_t index = 0U; index < review_setting_count; ++index) {
				if (stable_name(static_cast<review_setting>(index)) == aName) {
					return static_cast<review_setting>(index);
				}
			}
			return std::nullopt;
		}

		[[nodiscard]] auto ordinal_of(const std::span<const std::string_view> aNames, const std::string_view aName) noexcept -> std::optional<std::uint8_t>
		{
			const auto found = std::ranges::find(aNames, aName);
			return found == aNames.end() ? std::nullopt : std::optional{ static_cast<std::uint8_t>(found - aNames.begin()) };
		}

		/// A member name as the import may show it: plain text, cut to the
		/// portable ID bound.
		[[nodiscard]] auto shown_name(const std::string_view aName) -> std::string
		{
			auto name = std::string{ };
			for (const auto byte : aName) {
				if (name.size() >= maximum_portable_id_bytes) {
					break;
				}
				name.push_back(static_cast<unsigned char>(byte) < 0x20U || byte == 0x7F || static_cast<unsigned char>(byte) >= 0x80U ? '?' : byte);
			}
			return name;
		}

		/// One surface's width: `reading_width`, `full`, or pixels held to
		/// Narrow's 720 and 3840 (`reading_override_of`).
		[[nodiscard]] auto read_surface(const glz::raw_json& aValue, bool& aHeld) -> std::optional<reading_override>
		{
			if (const auto name = read_member<std::string>(aValue)) {
				if (*name == "reading_width") {
					return reading_override{ };
				}
				if (*name == "full") {
					return reading_override{ .Kind = reading_override_kind::full };
				}
				return std::nullopt;
			}
			const auto pixels = read_member<std::int64_t>(aValue);
			if (!pixels) {
				return std::nullopt;
			}
			const auto held = *pixels < static_cast<std::int64_t>(minimum_reading_override) ? minimum_reading_override
				: *pixels > static_cast<std::int64_t>(maximum_reading_override)             ? maximum_reading_override
																							: static_cast<std::uint32_t>(*pixels);
			aHeld           = static_cast<std::int64_t>(held) != *pixels;
			return reading_override_of(held);
		}

		[[nodiscard]] auto decode_review(const std::map<std::string, glz::raw_json>& aMembers) -> decoded_review
		{
			auto  decoded = decoded_review{ };
			auto& review  = decoded.Review;
			for (const auto& [name, value] : aMembers) {
				const auto setting = setting_named(name);
				auto       known   = false;
				auto       held    = false;
				if (setting) {
					const auto index = static_cast<std::size_t>(*setting);
					if (index < review_choice_count) {
						const auto text       = read_member<std::string>(value);
						review.Choices[index] = text ? ordinal_of(review_choice_names(*setting), *text) : std::nullopt;
						known                 = review.Choices[index].has_value();
					} else if (*setting == review_setting::reading_width) {
						static constexpr auto widths = std::array{ reading_width::narrow, reading_width::medium, reading_width::wide, reading_width::full };
						const auto            text   = read_member<std::string>(value);
						for (const auto width : widths) {
							if (text && *text == reading_width_name(width)) {
								review.ReadingWidth = width;
							}
						}
						known = review.ReadingWidth.has_value();
					} else if (*setting == review_setting::threads_width || *setting == review_setting::discuss_width || *setting == review_setting::reports_width) {
						auto& surface = review.Surfaces[index - static_cast<std::size_t>(review_setting::threads_width)];
						surface       = read_surface(value, held);
						known         = surface.has_value();
					} else if (*setting == review_setting::label_columns) {
						if (const auto labels = read_member<std::vector<std::string>>(value); labels && labels->empty()) {
							review.LabelColumns = feedback_label_columns{ };
							known               = true;
						} else if (labels && labels->size() <= maximum_feedback_label_columns_text) {
							auto text = std::string{ };
							for (const auto& label : *labels) {
								text += (text.empty() ? "" : ",") + label;
							}
							const auto reading  = read_feedback_label_columns(text);
							review.LabelColumns = reading.Columns;
							held                = reading.Unknown > 0U || reading.Repeated > 0U;
							known               = true;
						}
					} else if (*setting == review_setting::center_ribbon_width) {
						if (const auto pixels = read_member<std::int64_t>(value); pixels && *pixels >= 0 && *pixels <= std::int64_t{ std::numeric_limits<std::uint32_t>::max() }) {
							review.CenterRibbonWidth = static_cast<std::uint32_t>(*pixels);
							known                    = true;
						}
					} else {
						auto&      finish = review.FinishReview[index - static_cast<std::size_t>(review_setting::finish_comment)];
						const auto text   = read_member<std::string>(value);
						finish            = !text ? std::nullopt : *text == "home" ? std::optional{ review_finish_return::home }
							: *text == "pull_request"                              ? std::optional{ review_finish_return::pull_request }
																				   : std::nullopt;
						known             = finish.has_value();
					}
				}
				if (!known) {
					decoded.Ignored.push_back(shown_name(name));
				} else if (held) {
					decoded.Adjusted.push_back(*setting);
				}
			}
			std::ranges::sort(decoded.Adjusted);
			return decoded;
		}
	} // namespace

	auto stable_name(const profile_settings_section aSection) noexcept -> std::string_view
	{
		switch (aSection) {
		case profile_settings_section::agents:          return "agents";
		case profile_settings_section::prompts:         return "prompts";
		case profile_settings_section::workflows:       return "workflows";
		case profile_settings_section::identity:        return "identity";
		case profile_settings_section::repositories:    return "repositories";
		case profile_settings_section::theme:           return "theme";
		case profile_settings_section::review:          return "review";
		case profile_settings_section::launch_profiles: return "launch_profiles";
		}
		return "agents";
	}

	auto stable_name(const review_setting aSetting) noexcept -> std::string_view
	{
		switch (aSetting) {
		case review_setting::open_in:                return "open_in";
		case review_setting::mark_read:              return "mark_read";
		case review_setting::return_comparison:      return "return_comparison";
		case review_setting::comments_filter:        return "comments_filter";
		case review_setting::drawer_controls:        return "drawer_controls";
		case review_setting::feedback_marks:         return "feedback_marks";
		case review_setting::label_helper:           return "label_helper";
		case review_setting::overview_counts:        return "overview_counts";
		case review_setting::line_details:           return "line_details";
		case review_setting::markdown_images:        return "markdown_images";
		case review_setting::others_drafts:          return "others_drafts";
		case review_setting::reading_width:          return "reading_width";
		case review_setting::threads_width:          return "threads_width";
		case review_setting::discuss_width:          return "discuss_width";
		case review_setting::reports_width:          return "reports_width";
		case review_setting::label_columns:          return "label_columns";
		case review_setting::center_ribbon_width:    return "center_ribbon_width";
		case review_setting::finish_comment:         return "finish_comment";
		case review_setting::finish_approve:         return "finish_approve";
		case review_setting::finish_request_changes: return "finish_request_changes";
		}
		return "open_in";
	}

	auto carries_anything(const portable_review& aReview) noexcept -> bool
	{
		const auto set = [](const auto& aValue) { return aValue.has_value(); };
		return std::ranges::any_of(aReview.Choices, set) || aReview.ReadingWidth || std::ranges::any_of(aReview.Surfaces, set) || aReview.LabelColumns || aReview.CenterRibbonWidth
			|| std::ranges::any_of(aReview.FinishReview, set);
	}

	auto plan_review_import(const decoded_review& aFile, const std::size_t aChanges) noexcept -> review_import_plan
	{
		if (!carries_anything(aFile.Review)) {
			return { .Standing = import_standing::refused, .Default = false };
		}
		if (aChanges == 0U) {
			return { .Standing = import_standing::unchanged, .Default = false };
		}
		return { .Standing = import_standing::updated, .Default = true };
	}

	auto exported_by_default(const profile_settings_section aSection) noexcept -> bool
	{
		// [[BPR-2486]]. An exported agent already carries its launch profile;
		// one on its own is shared on purpose.
		return aSection != profile_settings_section::identity && aSection != profile_settings_section::launch_profiles;
	}

	auto portable_identity_of(const profile_facts& aFacts) -> portable_identity
	{
		auto identity        = portable_identity{ };
		identity.ProfileName = aFacts.ProfileName;
		const auto add       = [&identity](const portable_account& aAccount) {
			if (!aAccount.Host.empty() && !aAccount.Login.empty()
				&& std::ranges::none_of(identity.Accounts, [&aAccount](const portable_account& aKnown) { return same_account(aKnown, aAccount); })) {
				identity.Accounts.push_back(aAccount);
			}
		};
		std::ranges::for_each(aFacts.SignedIn, add);
		std::ranges::for_each(aFacts.Remembered, add);
		std::ranges::sort(identity.Accounts);
		return identity;
	}

	auto portable_repositories_of(const profile_facts& aFacts) -> std::vector<portable_repository>
	{
		// A saved repository and a follow of the same name stay two items: one
		// names its host, the other follows it on any host.
		auto repositories = std::vector<portable_repository>{ };
		for (const auto& repository : aFacts.Repositories) {
			const auto known = std::ranges::find_if(repositories, [&repository](const portable_repository& aKnown) {
				return same_host(aKnown.Host, repository.Host) && aKnown.Repository == repository.Repository;
			});
			if (known == repositories.end()) {
				repositories.push_back(repository);
			} else {
				known->Saved    = known->Saved || repository.Saved;
				known->Followed = known->Followed || repository.Followed;
			}
		}
		std::ranges::sort(repositories);
		return repositories;
	}

	auto stable_name(const portable_prompt_origin aOrigin) noexcept -> std::string_view
	{
		return aOrigin == portable_prompt_origin::built_in ? "built-in" : "edited";
	}

	auto stable_name(const configuration_file_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case configuration_file_refusal::too_large:           return "too_large";
		case configuration_file_refusal::not_text:            return "not_text";
		case configuration_file_refusal::malformed:           return "malformed";
		case configuration_file_refusal::not_a_configuration: return "not_a_configuration";
		case configuration_file_refusal::unsupported_version: return "unsupported_version";
		case configuration_file_refusal::too_many_items:      return "too_many_items";
		}
		return "malformed";
	}

	auto describe(const configuration_file_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case configuration_file_refusal::too_large:           return "The file is larger than 1 MiB.";
		case configuration_file_refusal::not_text:            return "The file is not UTF-8 text.";
		case configuration_file_refusal::malformed:           return "The file is not Profile Settings this version can read: its JSON is malformed or has fields it does not know.";
		case configuration_file_refusal::not_a_configuration: return "The file is not a BetterPullReview Profile Settings file.";
		case configuration_file_refusal::unsupported_version: return "The file was written by a newer version of BetterPullReview.";
		case configuration_file_refusal::too_many_items:      return "The file lists more items than a Profile Settings file may hold.";
		}
		return "The file cannot be read.";
	}

	auto stable_name(const configuration_item_problem aProblem) noexcept -> std::string_view
	{
		switch (aProblem) {
		case configuration_item_problem::unsupported_protocol:   return "unsupported_protocol";
		case configuration_item_problem::unsupported_purpose:    return "unsupported_purpose";
		case configuration_item_problem::duplicate:              return "duplicate";
		case configuration_item_problem::invalid_agent:          return "invalid_agent";
		case configuration_item_problem::fixed_result:           return "fixed_result";
		case configuration_item_problem::unknown_feature:        return "unknown_feature";
		case configuration_item_problem::feature_not_carried:    return "feature_not_carried";
		case configuration_item_problem::invalid_prompt:         return "invalid_prompt";
		case configuration_item_problem::newer_launch_profile:   return "newer_launch_profile";
		case configuration_item_problem::refused_launch_profile: return "refused_launch_profile";
		}
		return "invalid_agent";
	}

	auto describe(const configuration_item_problem aProblem) noexcept -> std::string_view
	{
		switch (aProblem) {
		case configuration_item_problem::unsupported_protocol: return "Uses an agent kind this version does not support.";
		case configuration_item_problem::unsupported_purpose:  return "A prompt this version does not have.";
		case configuration_item_problem::duplicate:            return "Listed twice in the file; only the first is used.";
		case configuration_item_problem::invalid_agent:        return "Has a setting this version refuses.";
		case configuration_item_problem::fixed_result:         return "A flow prompt has a fixed Result. Restore its original Result.";
		case configuration_item_problem::unknown_feature:      return "The prompt names an unknown /bpr: Feature.";
		case configuration_item_problem::feature_not_carried:  return "The Result cannot carry this Feature.";
		case configuration_item_problem::invalid_prompt:       return "Its text is empty, too long, not UTF-8, or not a review skill.";
		case configuration_item_problem::newer_launch_profile:
			return "Its launch profile names something this version does not have: it was written by a newer BetterPullReview. Nothing of it is applied.";
		case configuration_item_problem::refused_launch_profile: return "Its launch profile breaks one of BetterPullReview's launch checks. Nothing of it is applied.";
		}
		return "Cannot be applied.";
	}

	auto stable_name(const agent_field aField) noexcept -> std::string_view
	{
		switch (aField) {
		case agent_field::name:              return "name";
		case agent_field::protocol:          return "protocol";
		case agent_field::program:           return "program";
		case agent_field::arguments:         return "arguments";
		case agent_field::check_arguments:   return "check_arguments";
		case agent_field::model:             return "model";
		case agent_field::effort:            return "effort";
		case agent_field::strict_run_checks: return "strict_run_checks";
		case agent_field::launcher_sandbox:  return "launcher_sandbox";
		case agent_field::scratch_starts:    return "scratch_starts";
		case agent_field::builds_and_tests:  return "builds_and_tests";
		case agent_field::mcp_servers:       return "mcp_servers";
		case agent_field::web_search:        return "web_search";
		case agent_field::instructions:      return "instructions";
		case agent_field::skills:            return "skills";
		case agent_field::launch:            return "launch";
		}
		return "name";
	}

	auto stable_name(const configuration_apply_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case configuration_apply_refusal::unusable_item:    return "unusable_item";
		case configuration_apply_refusal::duplicate_choice: return "duplicate_choice";
		case configuration_apply_refusal::unbound_program:  return "unbound_program";
		case configuration_apply_refusal::unknown_target:   return "unknown_target";
		case configuration_apply_refusal::refused_list:     return "refused_list";
		}
		return "unusable_item";
	}

	auto stable_name(const import_standing aStanding) noexcept -> std::string_view
	{
		switch (aStanding) {
		case import_standing::added:     return "added";
		case import_standing::updated:   return "updated";
		case import_standing::unchanged: return "unchanged";
		case import_standing::refused:   return "refused";
		}
		return "refused";
	}

	auto portable_ids(const std::span<const std::string> aNames) -> std::vector<std::string>
	{
		auto ids  = std::vector<std::string>{ };
		auto seen = std::set<std::string>{ };
		for (const auto& name : aNames) {
			auto base = std::string{ };
			for (const auto byte : name) {
				const auto lower = static_cast<char>(byte >= 'A' && byte <= 'Z' ? byte - 'A' + 'a' : byte);
				if ((lower >= 'a' && lower <= 'z') || (lower >= '0' && lower <= '9')) {
					base.push_back(lower);
				} else if (!base.empty() && base.back() != '-') {
					base.push_back('-');
				}
			}
			while (!base.empty() && base.back() == '-') {
				base.pop_back();
			}
			base.resize(std::min(base.size(), maximum_portable_id_bytes - 4U));
			if (base.empty()) {
				base = "agent";
			}
			auto id = base;
			for (auto suffix = 2U; seen.contains(id); ++suffix) {
				id = base + "-" + std::to_string(suffix);
			}
			seen.insert(id);
			ids.push_back(std::move(id));
		}
		return ids;
	}

	auto portable_agent_of(const agent_entry& aEntry, std::string aPortableId) -> portable_agent
	{
		auto agent                  = portable_agent{ };
		agent.PortableId            = std::move(aPortableId);
		agent.Name                  = aEntry.Name;
		agent.Protocol              = aEntry.Protocol;
		agent.Preset                = aEntry.Preset;
		agent.Arguments             = aEntry.Arguments;
		agent.CheckArguments        = aEntry.CheckArguments;
		agent.Model                 = aEntry.Model;
		agent.Effort                = aEntry.Effort;
		agent.StrictRunChecks       = aEntry.StrictRunChecks;
		agent.ScratchStarts         = aEntry.ScratchStarts;
		agent.BuildsAndTests        = aEntry.BuildsAndTests;
		agent.McpServers            = aEntry.McpServers;
		agent.WebSearch             = aEntry.WebSearch;
		agent.Instructions          = aEntry.Instructions;
		agent.Skills                = aEntry.Skills;
		agent.RelyOnLauncherSandbox = aEntry.RelyOnLauncherSandbox;
		agent.ProgramName           = needs_program(agent) ? file_name(aEntry.Program) : std::string{ };
		// [[BPR-2486]]. Only where it differs from its Standard.
		agent.Launch = fit_entry_launch(aEntry).Launch;
		return agent;
	}

	auto portable_launch_profile_of(const agent_entry& aEntry) -> std::optional<portable_launch_profile>
	{
		auto profile = entry_launch_profile(fit_entry_launch(aEntry));
		if (!profile) {
			return std::nullopt;
		}
		return portable_launch_profile{ .Name = aEntry.Name, .Profile = launch_profile_differences(std::move(*profile)) };
	}

	auto launch_needs_tick(const launch_profile& aProfile) -> bool { return !sends_writing_settings(aProfile); }

	auto entry_with_launch_profile(agent_entry aEntry, const launch_profile& aProfile, const bool aAcceptHardening) -> std::optional<agent_entry>
	{
		if (!standard_for(aEntry.Protocol, !aEntry.Preset) || protocol_of(aProfile.Base) != aEntry.Protocol) {
			return std::nullopt;
		}
		// What travels: order, spelling, delivery and the reviewer's own
		// arguments. The fixed arguments, Check and capabilities stay.
		auto launch         = with_hardening_said(aProfile, aAcceptHardening);
		aEntry.Instructions = launch.Instructions.value_or(agent_instruction_delivery::system_prompt);
		aEntry.Skills       = launch.Skills.value_or(skill_delivery::native);
		launch.Instructions.reset();
		launch.Skills.reset();
		aEntry.Launch = std::move(launch);
		aEntry        = fit_entry_launch(std::move(aEntry));
		if (inspect_agent_entry(aEntry)) {
			return std::nullopt;
		}
		return aEntry;
	}

	auto portable_prompt_of(const local_prompt& aPrompt, const bool aBuiltIn) -> portable_prompt
	{
		auto prompt    = portable_prompt{ };
		prompt.Purpose = aPrompt.Purpose;
		if (aBuiltIn || aPrompt.Override.empty()) {
			prompt.Origin               = portable_prompt_origin::built_in;
			prompt.Text                 = aPrompt.BuiltIn;
			prompt.WrittenAgainst       = aPrompt.BuiltInVersion;
			prompt.WrittenAgainstDigest = aPrompt.BuiltInDigest;
			return prompt;
		}
		prompt.Origin         = portable_prompt_origin::edited;
		prompt.Text           = aPrompt.Override;
		prompt.WrittenAgainst = aPrompt.WrittenAgainst;
		if (aPrompt.WrittenAgainst == aPrompt.BuiltInVersion) {
			prompt.WrittenAgainstDigest = aPrompt.BuiltInDigest;
		}
		return prompt;
	}

	auto encode_agent_configuration(const agent_configuration& aConfiguration) -> std::optional<std::string>
	{
		const auto asMember = [](const std::string& aJson) {
			auto indented = std::string{ };
			for (const auto byte : aJson) {
				indented.push_back(byte);
				if (byte == '\n') {
					indented.append("   ");
				}
			}
			return glz::raw_json{ std::move(indented) };
		};
		const auto guide = encode_prompt_guide();
		if (!guide) {
			return std::nullopt;
		}
		auto file       = detail::wire_file{ };
		file.Guide      = asMember(*guide);
		file.Format     = std::string{ agent_configuration_format };
		file.Version    = agent_configuration_version;
		file.ExportedBy = aConfiguration.ExportedBy;
		// RFC-BPR-0125 AC24. The pack is left out when it holds no prompt.
		if (!aConfiguration.PromptMacros.empty()) {
			auto pack = encode_prompt_pack(aConfiguration.PromptPack, aConfiguration.PromptMacros);
			if (!pack) {
				return std::nullopt;
			}
			// Indented to sit as a member of the file, one level in.
			file.PromptPack = asMember(*pack);
		}
		if (!aConfiguration.Label.empty()) {
			file.Label = aConfiguration.Label;
		}
		for (const auto& agent : aConfiguration.Agents) {
			auto wire            = detail::wire_agent{ };
			wire.PortableId      = agent.PortableId;
			wire.Name            = agent.Name;
			wire.Protocol        = std::string{ stable_name(agent.Protocol) };
			wire.Preset          = agent.Preset ? std::optional{ std::string{ stable_name(*agent.Preset) } } : std::nullopt;
			wire.ProgramName     = agent.ProgramName.empty() ? std::nullopt : std::optional{ agent.ProgramName };
			wire.Arguments       = agent.Arguments;
			wire.CheckArguments  = agent.CheckArguments;
			wire.Model           = agent.Model;
			wire.Effort          = agent.Effort;
			wire.StrictRunChecks = agent.StrictRunChecks;
			wire.ScratchStarts   = agent.ScratchStarts;
			wire.BuildsAndTests  = agent.BuildsAndTests;
			wire.McpServers      = std::string{ stable_name(agent.McpServers) };
			wire.WebSearch       = std::string{ stable_name(agent.WebSearch) };
			wire.Instructions    = std::string{ stable_name(agent.Instructions) };
			wire.LauncherSandbox = agent.RelyOnLauncherSandbox ? std::optional{ true } : std::nullopt;
			wire.Skills          = agent.Skills == skill_delivery::copy ? std::optional{ std::string{ stable_name(agent.Skills) } } : std::nullopt;
			// [[BPR-2486]]. Its delivery is `instructions` and `skills` above.
			if (agent.Launch) {
				auto launch = *agent.Launch;
				launch.Instructions.reset();
				launch.Skills.reset();
				if (launch_profile_differs(launch)) {
					auto bytes = encode_launch(launch);
					if (!bytes) {
						return std::nullopt;
					}
					wire.Launch = glz::raw_json{ std::move(*bytes) };
				}
			}
			file.Agents.push_back(std::move(wire));
		}
		if (!aConfiguration.LaunchProfiles.empty()) {
			auto items = std::vector<detail::wire_launch_item>{ };
			for (const auto& item : aConfiguration.LaunchProfiles) {
				auto bytes = encode_launch(item.Profile);
				if (!bytes) {
					return std::nullopt;
				}
				items.push_back({ .Name = item.Name, .Launch = glz::raw_json{ std::move(*bytes) } });
			}
			file.LaunchProfiles = std::move(items);
		}
		for (const auto& prompt : aConfiguration.Prompts) {
			auto wire        = detail::wire_prompt{ };
			wire.Purpose     = prompt.Purpose;
			const auto flows = flow_definitions();
			if (const auto flow = std::ranges::find(flows, prompt.Purpose, &flow_definition::Id); flow != flows.end()) {
				wire.Result = std::string{ stable_name(flow->Result) };
			}
			wire.Origin               = std::string{ stable_name(prompt.Origin) };
			wire.WrittenAgainst       = prompt.WrittenAgainst;
			wire.WrittenAgainstSha256 = prompt.WrittenAgainstDigest ? std::optional{ lower_hex(std::span<const std::uint8_t>{ *prompt.WrittenAgainstDigest }) } : std::nullopt;
			wire.Text                 = prompt.Text;
			file.Prompts.push_back(std::move(wire));
		}
		if (!aConfiguration.Workflows.empty()) {
			auto       workflows = encode_workflows(aConfiguration.Workflows);
			const auto carried   = [&aConfiguration](const workflow_action& aAction) {
				return aAction.Binding != workflow_binding::agent || std::ranges::find(aConfiguration.Agents, aAction.Agent, &portable_agent::PortableId) != aConfiguration.Agents.end();
			};
			const auto agentsCarried = std::ranges::all_of(aConfiguration.Workflows, [&carried](const workflow_configuration& aWorkflow) { return std::ranges::all_of(aWorkflow.Actions, carried); });
			if (!workflows || !agentsCarried) {
				return std::nullopt;
			}
			file.Workflows = glz::raw_json{ std::move(*workflows) };
		}
		if (aConfiguration.Identity) {
			auto identity        = detail::wire_profile_identity{ };
			identity.ProfileName = aConfiguration.Identity->ProfileName;
			for (const auto& account : aConfiguration.Identity->Accounts) {
				identity.Accounts.push_back({ .Host = account.Host, .Login = account.Login });
			}
			file.Identity = std::move(identity);
		}
		if (!aConfiguration.Repositories.empty()) {
			auto repositories = std::vector<detail::wire_profile_repository>{ };
			for (const auto& repository : aConfiguration.Repositories) {
				repositories.push_back({ .Host = repository.Host.empty() ? std::nullopt : std::optional{ repository.Host }, .Repository = repository.Repository, .Saved = repository.Saved, .Followed = repository.Followed });
			}
			file.Repositories = std::move(repositories);
		}
		if (aConfiguration.Theme) {
			auto theme = detail::wire_theme{ .Base = std::string{ stable_name(aConfiguration.Theme->Base) }, .Colors = { } };
			for (auto& entry : theme_entries(aConfiguration.Theme->Palette)) {
				theme.Colors.emplace(std::move(entry.Role), std::move(entry.Color));
			}
			file.Theme = std::move(theme);
		}
		if (aConfiguration.Review) {
			auto review = encode_review(*aConfiguration.Review);
			if (!review) {
				return std::nullopt;
			}
			file.Review = std::move(*review);
		}
		auto bytes = std::string{ };
		if (glz::write<write_options>(file, bytes) || bytes.size() + 1U > maximum_agent_configuration_bytes) {
			return std::nullopt;
		}
		bytes.push_back('\n');
		return bytes;
	}

	auto decode_agent_configuration(const std::string_view aBytes, const std::span<const local_prompt> aRecognized) -> std::expected<decoded_configuration, configuration_file_refusal>
	{
		if (aBytes.size() > maximum_agent_configuration_bytes) {
			return std::unexpected(configuration_file_refusal::too_large);
		}
		if (!utf8::valid(aBytes)) {
			return std::unexpected(configuration_file_refusal::not_text);
		}
		// RFC-BPR-0125 AC24: a prompt's condition patterns sit eleven deep.
		// [[BPR-2283]]: the Theme's colours are one object of a member a role.
		const auto limits = json_preflight_limits{ .Depth = 12U, .ObjectMembers = appearance_role_count + 32U, .ArrayElements = maximum_configuration_repositories, .Values = 50'000U, .StringBytes = maximum_review_skill_bytes * 6U };
		if (const auto report = json_preflight(aBytes, limits); report.Result != json_preflight_result::valid) {
			if (report.Result == json_preflight_result::structural_limit) {
				return std::unexpected(configuration_file_refusal::too_many_items);
			}
			// [[BPR-2283]]. Text that is not JSON and never names the format
			// (a `.bprtheme` document, a note) is not Profile Settings at all.
			return std::unexpected(aBytes.find(agent_configuration_format) == std::string_view::npos ? configuration_file_refusal::not_a_configuration : configuration_file_refusal::malformed);
		}
		auto head = detail::wire_head{ };
		if (glz::read<head_options>(head, aBytes)) {
			return std::unexpected(configuration_file_refusal::malformed);
		}
		if (head.Format != agent_configuration_format) {
			return std::unexpected(configuration_file_refusal::not_a_configuration);
		}
		// [[BPR-2283]] (owner, 2026-11-19: "don't keep legacy support"). A
		// file written before version 3 is not one this version reads.
		if (head.Version > agent_configuration_version) {
			return std::unexpected(configuration_file_refusal::unsupported_version);
		}
		if (head.Version < oldest_agent_configuration_version) {
			return std::unexpected(configuration_file_refusal::not_a_configuration);
		}
		auto file = detail::wire_file_read{ };
		if (glz::read<strict_options>(file, aBytes)) {
			return std::unexpected(configuration_file_refusal::malformed);
		}
		// [[BPR-2301]]. Version 3 predates the Review section.
		if (file.Review && head.Version < 4U) {
			return std::unexpected(configuration_file_refusal::malformed);
		}
		// [[BPR-2486]]. Version 4 predates launch profiles.
		const auto launches = head.Version > last_agent_configuration_version_without_launch;
		if ((file.LaunchProfiles && !launches) || (file.LaunchProfiles && file.LaunchProfiles->size() > maximum_configuration_launch_profiles)) {
			return std::unexpected(!launches ? configuration_file_refusal::malformed : configuration_file_refusal::too_many_items);
		}
		if (file.Agents.size() > maximum_configuration_agents || file.Prompts.size() > maximum_configuration_prompts
			|| (file.Identity && file.Identity->Accounts.size() > maximum_configuration_accounts)
			|| (file.Repositories && file.Repositories->size() > maximum_configuration_repositories)) {
			return std::unexpected(configuration_file_refusal::too_many_items);
		}
		auto decoded    = decoded_configuration{ };
		decoded.Version = head.Version;
		// RFC-BPR-0125 AC24. A prompt pack this version cannot read makes the
		// file malformed.
		if (file.PromptPack) {
			auto pack = decode_prompt_pack(file.PromptPack->str, head.Version >= first_flow_configuration_version);
			if (!pack) {
				return std::unexpected(configuration_file_refusal::malformed);
			}
			decoded.PromptPack = std::move(*pack);
		}
		decoded.Label      = file.Label.value_or(std::string{ });
		decoded.ExportedBy = file.ExportedBy;
		if (decoded.Label.size() > maximum_agent_configuration_label_bytes || !plain(decoded.Label) || decoded.ExportedBy.size() > maximum_agent_configuration_label_bytes
			|| !plain(decoded.ExportedBy)) {
			return std::unexpected(configuration_file_refusal::malformed);
		}
		auto ids = std::set<std::string>{ };
		for (const auto& rawAgent : file.Agents) {
			auto wire = detail::wire_agent{ };
			if (glz::read<head_options>(wire, rawAgent.str)) {
				return std::unexpected(configuration_file_refusal::malformed);
			}
			auto item                        = decoded_agent{ };
			item.Agent.PortableId            = wire.PortableId;
			item.Agent.Name                  = wire.Name;
			item.Agent.ProgramName           = wire.ProgramName.value_or(std::string{ });
			item.Agent.Arguments             = std::move(wire.Arguments);
			item.Agent.CheckArguments        = std::move(wire.CheckArguments);
			item.Agent.Model                 = wire.Model;
			item.Agent.Effort                = wire.Effort;
			item.Agent.StrictRunChecks       = wire.StrictRunChecks;
			item.Agent.ScratchStarts         = wire.ScratchStarts;
			item.Agent.BuildsAndTests        = wire.BuildsAndTests;
			item.Agent.RelyOnLauncherSandbox = wire.LauncherSandbox.value_or(false);
			// [[BPR-2139]], [[BPR-2140]], [[BPR-2436]]. A value this version
			// does not know makes the file malformed, as any other unknown
			// value does. An omitted web_search field (older export) reads Off.
			const auto mcp          = parse_agent_mcp_servers(wire.McpServers);
			const auto webSearch    = wire.WebSearch ? parse_agent_web_search(*wire.WebSearch) : std::optional{ agent_web_search::off };
			const auto instructions = parse_agent_instruction_delivery(wire.Instructions);
			const auto skills       = wire.Skills ? parse_skill_delivery(*wire.Skills) : std::optional{ skill_delivery::native };
			if (!mcp || !webSearch || !instructions || !skills) {
				return std::unexpected(configuration_file_refusal::malformed);
			}
			item.Agent.McpServers   = *mcp;
			item.Agent.WebSearch    = *webSearch;
			item.Agent.Instructions = *instructions;
			item.Agent.Skills       = *skills;
			if (wire.Launch && !launches) {
				return std::unexpected(configuration_file_refusal::malformed);
			}
			const auto protocol = protocol_of(wire.Protocol);
			const auto preset   = wire.Preset ? preset_of(*wire.Preset) : std::nullopt;
			if (!protocol || (wire.Preset && !preset)) {
				item.Problem     = configuration_item_problem::unsupported_protocol;
				item.Unsupported = !protocol ? wire.Protocol : *wire.Preset;
			} else {
				item.Agent.Protocol = *protocol;
				item.Agent.Preset   = preset;
				// [[BPR-2486]]. Its launch profile, checked on the way in;
				// one refused refuses the agent whole.
				auto launch = wire.Launch ? std::optional{ decode_launch(wire.Launch->str) } : std::nullopt;
				if (launch && launch->has_value()) {
					const auto said    = [](const auto& aSaid, const auto aHas) { return !aSaid || *aSaid == aHas; };
					const auto matches = protocol_of((*launch)->Base) == item.Agent.Protocol && said((*launch)->Instructions, item.Agent.Instructions)
						&& said((*launch)->Skills, item.Agent.Skills);
					if (matches) {
						(*launch)->Instructions.reset();
						(*launch)->Skills.reset();
						item.Agent.Launch = std::move(**launch);
					} else {
						launch = std::unexpected(launch_refusal{ });
					}
				}
				if (!valid_portable_id(item.Agent.PortableId)) {
					item.Problem = configuration_item_problem::invalid_agent;
				} else if (launch && !launch->has_value()) {
					item.Problem       = launch->error().Problem;
					item.LaunchProblem = launch->error().Rule;
				} else if (const auto refusal = inspect_portable(item.Agent)) {
					item.Problem = configuration_item_problem::invalid_agent;
					item.Refusal = refusal;
				}
			}
			if (!ids.insert(wire.PortableId).second && !item.Problem) {
				item.Problem = configuration_item_problem::duplicate;
			}
			decoded.Agents.push_back(std::move(item));
		}
		// [[BPR-2486]]. Each launch profile on its own, checked on the way
		// in; one this version cannot read or refuses is listed and cannot
		// be applied.
		for (const auto& raw : file.LaunchProfiles.value_or(std::vector<glz::raw_json>{ })) {
			auto wire = detail::wire_launch_item{ };
			auto item = decoded_launch_profile{ };
			if (glz::read<strict_options>(wire, raw.str)) {
				item.Problem = configuration_item_problem::newer_launch_profile;
			} else if (wire.Name.empty() || wire.Name.size() > maximum_agent_entry_name_bytes || !plain(wire.Name)) {
				item.Problem = configuration_item_problem::refused_launch_profile;
			} else if (auto profile = decode_launch(wire.Launch.str); !profile) {
				item.Item.Name     = wire.Name;
				item.Problem       = profile.error().Problem;
				item.LaunchProblem = profile.error().Rule;
			} else {
				item.Item = { .Name = wire.Name, .Profile = std::move(*profile) };
			}
			decoded.LaunchProfiles.push_back(std::move(item));
		}
		auto purposes = std::set<std::size_t>{ };
		for (auto& wire : file.Prompts) {
			auto item           = decoded_prompt{ };
			item.Prompt.Purpose = wire.Purpose;
			item.Prompt.Text    = std::move(wire.Text);
			const auto local    = std::ranges::find(aRecognized, wire.Purpose, &local_prompt::Purpose);
			const auto flows    = head.Version >= first_flow_configuration_version;
			if (local == aRecognized.end() || (flows && local->RecoveryOnly)
				|| (!flows && (local->Kind == prompt_kind::flow || local->Kind == prompt_kind::question))) {
				item.Problem = configuration_item_problem::unsupported_purpose;
				decoded.Prompts.push_back(std::move(item));
				continue;
			}
			item.Local        = static_cast<std::size_t>(local - aRecognized.begin());
			const auto origin = wire.Origin == stable_name(portable_prompt_origin::built_in) ? std::optional{ portable_prompt_origin::built_in }
				: wire.Origin == stable_name(portable_prompt_origin::edited)                 ? std::optional{ portable_prompt_origin::edited }
																							 : std::nullopt;
			const auto digest = wire.WrittenAgainstSha256 ? digest_of_hex(*wire.WrittenAgainstSha256) : std::nullopt;
			if (!origin || (wire.WrittenAgainst && !valid_version_text(*wire.WrittenAgainst)) || (wire.WrittenAgainstSha256 && !digest)
				|| !valid_prompt_text(local->Kind, item.Prompt.Text)) {
				item.Problem = configuration_item_problem::invalid_prompt;
			} else {
				item.Prompt.Origin               = *origin;
				item.Prompt.WrittenAgainst       = wire.WrittenAgainst;
				item.Prompt.WrittenAgainstDigest = digest;
			}
			if (flows && !item.Problem) {
				const auto definitions = flow_definitions();
				const auto flow        = std::ranges::find(definitions, wire.Purpose, &flow_definition::Id);
				if (wire.Result && (flow == definitions.end() || *wire.Result != stable_name(flow->Result))) {
					item.Problem = configuration_item_problem::fixed_result;
				} else if (flow != definitions.end()) {
					for (const auto& mark : feature_reference_marks(item.Prompt.Text, flow->Result)) {
						if (mark.Mark != feature_mark::repeated) {
							item.Problem = mark.Mark == feature_mark::unknown ? configuration_item_problem::unknown_feature : configuration_item_problem::feature_not_carried;
							break;
						}
					}
				}
			}
			if (!purposes.insert(*item.Local).second && !item.Problem) {
				item.Problem = configuration_item_problem::duplicate;
			}
			decoded.Prompts.push_back(std::move(item));
		}
		if (file.Workflows) {
			auto agents = std::vector<std::string>{ };
			std::ranges::transform(decoded.Agents, std::back_inserter(agents), [](const decoded_agent& aAgent) { return aAgent.Agent.PortableId; });
			auto workflows = decode_workflows(file.Workflows->str, agents);
			if (!workflows) {
				return std::unexpected(configuration_file_refusal::malformed);
			}
			decoded.Workflows = std::move(*workflows);
		}
		// [[BPR-2198]]. A host, login or name this version would not accept
		// makes the file malformed: these sections are plain names, and one
		// that is not is not a file to trust in part.
		if (file.Identity) {
			auto identity = portable_identity{ .ProfileName = file.Identity->ProfileName, .Accounts = { } };
			if (identity.ProfileName.empty() || identity.ProfileName.size() > maximum_bpr_profile_label_bytes || !plain(identity.ProfileName)) {
				return std::unexpected(configuration_file_refusal::malformed);
			}
			for (const auto& account : file.Identity->Accounts) {
				if (!valid_host(account.Host) || !valid_login(account.Login)) {
					return std::unexpected(configuration_file_refusal::malformed);
				}
				identity.Accounts.push_back({ .Host = account.Host, .Login = account.Login });
			}
			decoded.Identity = std::move(identity);
		}
		for (const auto& wire : file.Repositories.value_or(std::vector<detail::wire_profile_repository>{ })) {
			const auto host = wire.Host.value_or(std::string{ });
			if ((!host.empty() && !valid_host(host)) || !valid_repository_name(wire.Repository) || (!wire.Saved && !wire.Followed) || (wire.Saved && host.empty())) {
				return std::unexpected(configuration_file_refusal::malformed);
			}
			decoded.Repositories.push_back({ .Host = host, .Repository = wire.Repository, .Saved = wire.Saved, .Followed = wire.Followed });
		}
		// [[BPR-2283]]. A theme the theme reader refuses is listed refused.
		if (file.Theme) {
			auto entries = std::vector<theme_entry>{ };
			for (const auto& [role, color] : file.Theme->Colors) {
				entries.push_back({ .Role = role, .Color = color });
			}
			auto read  = import_theme_entries(file.Theme->Base, entries);
			auto theme = decoded_theme{ .Theme = std::nullopt, .Rejections = std::move(read.Rejections) };
			if (theme.Rejections.empty() && read.Palette && read.Base) {
				theme.Theme = portable_theme{ .Base = *read.Base, .Palette = *read.Palette };
			}
			decoded.Theme = std::move(theme);
		}
		if (file.Review) {
			decoded.Review = decode_review(*file.Review);
		}
		return decoded;
	}

	auto plan_theme_import(const decoded_theme& aFile, const std::optional<appearance_palette>& aReadable, const appearance_palette& aHere) -> theme_import_plan
	{
		if (!aFile.Theme || !aReadable) {
			return { .Standing = import_standing::refused, .Default = false };
		}
		if (*aReadable == aHere) {
			return { .Standing = import_standing::unchanged, .Default = false };
		}
		return { .Standing = import_standing::updated, .Default = true };
	}

	auto encode_theme_settings(const portable_theme& aTheme, std::string aExportedBy) -> std::optional<std::string>
	{
		auto file       = agent_configuration{ };
		file.ExportedBy = std::move(aExportedBy);
		file.Theme      = aTheme;
		return encode_agent_configuration(file);
	}

	auto colliding_agent(const std::span<const agent_entry> aAgents, const portable_agent& aAgent) noexcept -> const agent_entry*
	{
		const auto named = std::ranges::find(aAgents, aAgent.Name, &agent_entry::Name);
		if (named != aAgents.end()) {
			return &*named;
		}
		// Settings offers a popular agent only until it is added: an imported
		// Claude Code or Codex meets the one already there.
		if (aAgent.Preset && *aAgent.Preset != setup_agent::plain_text_harness) {
			return find_preset_entry(aAgents, *aAgent.Preset);
		}
		return nullptr;
	}

	auto compatible_agent(const agent_entry& aLocal, const portable_agent& aAgent) noexcept -> bool { return aLocal.Protocol == aAgent.Protocol; }

	auto keeps_agent_identity(const agent_entry& aBefore, const agent_entry& aAfter) noexcept -> bool
	{
		return aBefore.Protocol == aAfter.Protocol && aBefore.Program == aAfter.Program && aBefore.Arguments == aAfter.Arguments
			&& aBefore.StrictRunChecks == aAfter.StrictRunChecks;
	}

	auto agent_differences(const agent_entry& aBefore, const agent_entry& aAfter) -> std::vector<agent_field>
	{
		auto       fields = std::vector<agent_field>{ };
		const auto differ = [&fields](const bool aDiffers, const agent_field aField) {
			if (aDiffers) {
				fields.push_back(aField);
			}
		};
		differ(aBefore.Name != aAfter.Name, agent_field::name);
		differ(aBefore.Protocol != aAfter.Protocol || aBefore.Preset != aAfter.Preset, agent_field::protocol);
		differ(aBefore.Program != aAfter.Program, agent_field::program);
		differ(aBefore.Arguments != aAfter.Arguments, agent_field::arguments);
		differ(aBefore.CheckArguments != aAfter.CheckArguments, agent_field::check_arguments);
		differ(aBefore.Model != aAfter.Model, agent_field::model);
		differ(aBefore.Effort != aAfter.Effort, agent_field::effort);
		differ(aBefore.StrictRunChecks != aAfter.StrictRunChecks, agent_field::strict_run_checks);
		differ(aBefore.ScratchStarts != aAfter.ScratchStarts, agent_field::scratch_starts);
		differ(aBefore.BuildsAndTests != aAfter.BuildsAndTests, agent_field::builds_and_tests);
		differ(aBefore.McpServers != aAfter.McpServers, agent_field::mcp_servers);
		differ(aBefore.WebSearch != aAfter.WebSearch, agent_field::web_search);
		differ(aBefore.Instructions != aAfter.Instructions, agent_field::instructions);
		differ(aBefore.RelyOnLauncherSandbox != aAfter.RelyOnLauncherSandbox, agent_field::launcher_sandbox);
		differ(aBefore.Skills != aAfter.Skills, agent_field::skills);
		differ(fit_entry_launch(aBefore).Launch != fit_entry_launch(aAfter).Launch, agent_field::launch);
		return fields;
	}

	auto imported_entry(const portable_agent& aAgent, const agent_import_choice& aChoice, const agent_entry* const aTarget) -> agent_entry
	{
		auto entry           = agent_entry{ };
		entry.Id             = aTarget != nullptr ? aTarget->Id : 0U;
		entry.Name           = aChoice.Name.empty() ? aAgent.Name : aChoice.Name;
		entry.Protocol       = aAgent.Protocol;
		entry.Preset         = aAgent.Preset;
		entry.Program        = aChoice.Program.empty() && aTarget != nullptr ? aTarget->Program : aChoice.Program;
		entry.Arguments      = aAgent.Arguments;
		entry.CheckArguments = aAgent.CheckArguments;
		entry.Model          = aAgent.Model;
		entry.Effort         = aAgent.Effort;
		// RFC-BPR-0107: imported settings never silently relax a check, and a
		// popular agent stays strict.
		entry.StrictRunChecks = aAgent.Preset.has_value() || aAgent.StrictRunChecks || !aChoice.AcceptRelaxedChecks;
		// X17: builds stay off unless accepted; a requested Off is applied,
		// otherwise the recipient's own starting state.
		entry.BuildsAndTests = aAgent.BuildsAndTests && aChoice.AcceptBuilds;
		entry.ScratchStarts  = aAgent.ScratchStarts && (aTarget == nullptr || aTarget->ScratchStarts);
		// [[BPR-2139]], [[BPR-2140]]. Shown in the preview like any other
		// setting and applied as the file says.
		entry.McpServers   = aAgent.McpServers;
		entry.WebSearch    = aAgent.WebSearch;
		entry.Instructions = aAgent.Instructions;
		entry.Skills       = aAgent.Skills;
		// [[BPR-2307]]. Codex's own sandbox is never turned off by a file
		// alone: only a custom agent's, and only when accepted.
		entry.RelyOnLauncherSandbox = !aAgent.Preset.has_value() && aAgent.RelyOnLauncherSandbox && aChoice.AcceptLauncherSandbox;
		// RFC-BPR-0134 ([[BPR-2486]]). The file's launch profile, or its
		// Standard when it has none; a hardening part it leaves not sent is
		// sent unless accepted (AC05).
		if (aAgent.Launch) {
			entry.Launch = with_hardening_said(*aAgent.Launch, aChoice.AcceptHardening);
		}
		return fit_entry_launch(std::move(entry));
	}

	auto apply_agent_configuration(const std::span<const agent_entry> aAgents, const std::span<const local_prompt> aLocal, const decoded_configuration& aFile,
								   const std::span<const agent_import_choice> aAgentChoices, const std::span<const std::size_t> aPrompts,
								   const std::span<const launch_profile_import_choice> aLaunchProfiles) -> std::expected<agent_configuration_result, configuration_apply_error>
	{
		auto result    = agent_configuration_result{ };
		result.Agents  = { aAgents.begin(), aAgents.end() };
		result.Prompts = { aLocal.begin(), aLocal.end() };
		auto chosen    = std::set<std::size_t>{ };
		for (const auto& choice : aAgentChoices) {
			const auto fail = [&choice](const configuration_apply_refusal aRefusal, std::optional<agent_entry_refusal> aEntry = std::nullopt) {
				return std::unexpected(configuration_apply_error{ .Refusal = aRefusal, .Item = choice.Item, .Entry = aEntry });
			};
			if (choice.Item >= aFile.Agents.size() || aFile.Agents[choice.Item].Problem) {
				return fail(configuration_apply_refusal::unusable_item);
			}
			if (!chosen.insert(choice.Item).second) {
				return fail(configuration_apply_refusal::duplicate_choice);
			}
			const auto& agent  = aFile.Agents[choice.Item].Agent;
			const auto  target = std::ranges::find(result.Agents, choice.Target, &agent_entry::Id);
			switch (choice.Action) {
			case agent_import_action::leave: break;
			case agent_import_action::use_existing:
				if (target == result.Agents.end() || !compatible_agent(*target, agent)) {
					return fail(configuration_apply_refusal::unknown_target);
				}
				++result.AgentsApplied;
				break;
			case agent_import_action::add: {
				if (needs_program(agent) && choice.Program.empty()) {
					return fail(configuration_apply_refusal::unbound_program);
				}
				auto entry = imported_entry(agent, choice, nullptr);
				if (const auto refusal = inspect_agent_entry(entry); refusal == agent_entry_refusal::invalid_program || refusal == agent_entry_refusal::no_program) {
					return fail(configuration_apply_refusal::unbound_program, refusal);
				}
				auto added = add_agent_entry(std::move(result.Agents), std::move(entry));
				if (!added) {
					return fail(configuration_apply_refusal::refused_list, added.error());
				}
				result.Agents = std::move(*added);
				++result.AgentsApplied;
				break;
			}
			case agent_import_action::replace: {
				if (target == result.Agents.end()) {
					return fail(configuration_apply_refusal::unknown_target);
				}
				auto entry = imported_entry(agent, choice, &*target);
				if (keeps_agent_identity(*target, entry)) {
					entry.Identity = target->Identity;
				} else {
					result.Detached.push_back(target->Id);
				}
				auto updated = update_agent_entry(std::move(result.Agents), std::move(entry));
				if (!updated) {
					return fail(updated.error() == agent_entry_refusal::invalid_program || updated.error() == agent_entry_refusal::no_program ? configuration_apply_refusal::unbound_program
																																			  : configuration_apply_refusal::refused_list,
								updated.error());
				}
				result.Agents = std::move(*updated);
				result.Replaced.push_back(choice.Target);
				++result.AgentsApplied;
				break;
			}
			}
		}
		// [[BPR-2486]]. A launch profile on its own, applied to the agent the
		// reviewer picked; after the agents, so it may name one just added.
		auto profiles = std::set<std::size_t>{ };
		for (const auto& choice : aLaunchProfiles) {
			const auto fail = [&choice](const configuration_apply_refusal aRefusal, std::optional<agent_entry_refusal> aEntry = std::nullopt) {
				return std::unexpected(configuration_apply_error{ .Refusal = aRefusal, .Item = choice.Item, .Entry = aEntry });
			};
			if (choice.Item >= aFile.LaunchProfiles.size() || aFile.LaunchProfiles[choice.Item].Problem) {
				return fail(configuration_apply_refusal::unusable_item);
			}
			if (!profiles.insert(choice.Item).second) {
				return fail(configuration_apply_refusal::duplicate_choice);
			}
			const auto target = std::ranges::find(result.Agents, choice.Target, &agent_entry::Id);
			if (target == result.Agents.end()) {
				return fail(configuration_apply_refusal::unknown_target);
			}
			auto applied = entry_with_launch_profile(*target, aFile.LaunchProfiles[choice.Item].Item.Profile, choice.AcceptHardening);
			if (!applied) {
				return fail(configuration_apply_refusal::unknown_target);
			}
			// Its identity, its conversations and its kept check stay: only
			// how it is started changes.
			*target = std::move(*applied);
			++result.LaunchProfilesApplied;
		}
		if (const auto refusal = inspect_agent_entries(result.Agents)) {
			return std::unexpected(configuration_apply_error{ .Refusal = configuration_apply_refusal::refused_list, .Entry = refusal });
		}
		auto used = std::set<std::size_t>{ };
		for (const auto index : aPrompts) {
			if (index >= aFile.Prompts.size() || aFile.Prompts[index].Problem || !aFile.Prompts[index].Local || *aFile.Prompts[index].Local >= result.Prompts.size()
				|| result.Prompts[*aFile.Prompts[index].Local].Purpose != aFile.Prompts[index].Prompt.Purpose) {
				return std::unexpected(configuration_apply_error{ .Refusal = configuration_apply_refusal::unusable_item, .Item = index });
			}
			if (!used.insert(index).second) {
				return std::unexpected(configuration_apply_error{ .Refusal = configuration_apply_refusal::duplicate_choice, .Item = index });
			}
			const auto& prompt = aFile.Prompts[index].Prompt;
			auto&       local  = result.Prompts[*aFile.Prompts[index].Local];
			if (local.RecoveryOnly) {
				if (prompt.Origin != portable_prompt_origin::edited || aFile.Version >= first_flow_configuration_version) {
					return std::unexpected(configuration_apply_error{ .Refusal = configuration_apply_refusal::unusable_item, .Item = index });
				}
				result.Recovered.push_back(prompt);
				continue;
			}
			// The shipped text needs no override: Restore default still works,
			// and a later default reaches it.
			if (prompt.Text == local.BuiltIn) {
				local.Override.clear();
				local.WrittenAgainst.reset();
			} else {
				local.Override       = prompt.Text;
				local.WrittenAgainst = prompt.WrittenAgainst;
			}
			++result.PromptsApplied;
		}
		return result;
	}

	auto plan_configuration_import(const decoded_configuration& aFile, const std::span<const agent_entry> aAgents, const std::span<const local_prompt> aPrompts,
								   const std::span<const local_workflow> aWorkflows, const profile_facts& aHere) -> configuration_import_plan
	{
		auto plan = configuration_import_plan{ };
		for (std::size_t index = 0U; index < aFile.Agents.size(); ++index) {
			const auto& item  = aFile.Agents[index];
			auto&       agent = plan.Agents.emplace_back();
			if (item.Problem) {
				continue;
			}
			for (const auto& entry : aAgents) {
				if (compatible_agent(entry, item.Agent)) {
					agent.StandIns.push_back(entry.Id);
				}
			}
			const auto named = std::ranges::find(aAgents, item.Agent.Name, &agent_entry::Name);
			if (named == aAgents.end()) {
				// A popular agent is run as found; any other needs its program.
				agent.Standing     = import_standing::added;
				agent.NeedsProgram = !item.Agent.Preset || *item.Agent.Preset == setup_agent::plain_text_harness || item.Agent.Protocol == agent_protocol::external_terminal;
				agent.Default      = { .Item = index, .Action = agent_import_action::add };
				continue;
			}
			agent.Meets = named->Id;
			// Unchanged: replacing it, with its own relaxed checks and builds,
			// would change nothing.
			const auto same  = agent_import_choice{ .Item                  = index,
													.Action                = agent_import_action::replace,
													.Target                = named->Id,
													.AcceptRelaxedChecks   = !named->StrictRunChecks,
													.AcceptBuilds          = named->BuildsAndTests,
													.AcceptLauncherSandbox = named->RelyOnLauncherSandbox,
													.AcceptHardening       = !sends_writing_settings(entry_launch_profile(*named).value_or(launch_profile{ .Base = launch_standard::claude_code })) };
			const auto after = imported_entry(item.Agent, same, &*named);
			if (compatible_agent(*named, item.Agent) && agent_differences(*named, after).empty()) {
				agent.Standing = import_standing::unchanged;
				agent.Default  = { .Item = index, .Action = agent_import_action::leave };
			} else {
				// An entry of the same name but another kind cannot take the
				// file's settings: it starts left out and Update is not offered.
				agent.Standing = import_standing::updated;
				agent.Default  = compatible_agent(*named, item.Agent) ? agent_import_choice{ .Item = index, .Action = agent_import_action::replace, .Target = named->Id }
																	  : agent_import_choice{ .Item = index, .Action = agent_import_action::leave };
			}
		}
		for (const auto& item : aFile.Prompts) {
			auto& prompt = plan.Prompts.emplace_back();
			if (item.Problem || !item.Local || *item.Local >= aPrompts.size()) {
				continue;
			}
			const auto& local = aPrompts[*item.Local];
			if (local.RecoveryOnly) {
				prompt.Default  = item.Prompt.Origin == portable_prompt_origin::edited;
				prompt.Standing = prompt.Default ? import_standing::updated : import_standing::unchanged;
				continue;
			}
			const auto& mine = local.Override.empty() ? local.BuiltIn : local.Override;
			prompt.Standing  = item.Prompt.Text == mine ? import_standing::unchanged : import_standing::updated;
			prompt.Default   = prompt.Standing == import_standing::updated;
		}
		for (const auto& item : aFile.Workflows) {
			auto& workflow = plan.Workflows.emplace_back();
			if (item.Problem) {
				continue;
			}
			const auto local = std::ranges::find_if(aWorkflows, [&item](const local_workflow& aLocal) { return aLocal.Workflow.PortableId == item.Workflow.PortableId; });
			if (local == aWorkflows.end()) {
				workflow.Standing = import_standing::added;
				workflow.Default  = workflow_import_action::add;
				continue;
			}
			workflow.Local       = static_cast<std::size_t>(local - aWorkflows.begin());
			workflow.Differences = workflow_differences(local->Workflow, item.Workflow);
			workflow.Standing    = workflow.Differences.empty() ? import_standing::unchanged : import_standing::updated;
			workflow.Default     = workflow.Differences.empty() ? workflow_import_action::leave : workflow_import_action::replace;
		}
		// [[BPR-2486]]. A launch profile may go to any agent of its protocol;
		// none is chosen to begin with.
		for (const auto& item : aFile.LaunchProfiles) {
			auto& profile = plan.LaunchProfiles.emplace_back();
			if (item.Problem) {
				continue;
			}
			profile.Standing = import_standing::added;
			for (const auto& entry : aAgents) {
				if (entry.Protocol == protocol_of(item.Item.Profile.Base) && standard_for(entry.Protocol, !entry.Preset)) {
					profile.Targets.push_back(entry.Id);
				}
			}
		}
		plan_profile_sections(aFile, aHere, plan);
		return plan;
	}

	auto profile_changes(const decoded_configuration& aFile, const configuration_import_plan& aPlan, const bool aIdentity, const std::span<const std::size_t> aRepositories,
						 const profile_facts& aHere) -> profile_settings_changes
	{
		auto changes = profile_settings_changes{ };
		if (aIdentity && aFile.Identity && aPlan.Identity && aPlan.Identity->Standing != import_standing::refused) {
			if (aPlan.Identity->Renames) {
				changes.Rename = aFile.Identity->ProfileName;
			}
			// github.com needs no server remembered; an enterprise server
			// this profile does not know yet is remembered with the login to
			// sign in as. Signing in stays the reviewer's.
			for (const auto& account : aFile.Identity->Accounts) {
				const auto known = std::ranges::any_of(aHere.Remembered, [&account](const portable_account& aKnown) { return same_host(aKnown.Host, account.Host); });
				if (!same_host(account.Host, "github.com") && !known) {
					changes.RememberServers.push_back(account);
				}
			}
		}
		for (const auto index : aRepositories) {
			if (index >= aFile.Repositories.size() || index >= aPlan.Repositories.size() || aPlan.Repositories[index].Standing != import_standing::added) {
				continue;
			}
			const auto& repository = aFile.Repositories[index];
			const auto  has        = [&aHere, &repository](const bool aSaved) {
				return std::ranges::any_of(aHere.Repositories, [&](const portable_repository& aKnown) {
					return aKnown.Repository == repository.Repository && (aSaved ? aKnown.Saved && same_host(aKnown.Host, repository.Host) : aKnown.Followed);
				});
			};
			if (repository.Saved && !has(true)) {
				if (const auto* const account = signed_in_on(aHere, repository.Host)) {
					changes.Save.push_back({ .Account = *account, .Repository = repository.Repository });
				}
			}
			if (repository.Followed && !has(false)) {
				changes.Follow.push_back(repository.Repository);
			}
		}
		return changes;
	}
} // namespace bpr::core
