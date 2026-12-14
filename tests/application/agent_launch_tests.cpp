/// \file
/// \brief Proves exact context adaptation, framing, and typed host outcomes.

#include "../core/private_review_fixture.hpp"
#include "bpr/application/agent_invocation_host.hpp"
#include "bpr/application/agent_launch.hpp"
#include "bpr/application/agent_run_diagnosis.hpp"
#include "bpr/application/review_agent_runtime.hpp"
#include "bpr/application/review_brief.hpp"
#include "bpr/application/review_skill_host.hpp"
#include "bpr/application/skill_catalog.hpp"
#include "bpr/application/skill_guidance.hpp"
#include "bpr/application/tour_agent_drafting.hpp"
#include "bpr/application/workbench_runtime_ports.hpp"
#include "bpr/application/writing_hooks.hpp"
#include "bpr/core/agent_wrapper.hpp"
#include "bpr/core/sha256.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	template <typename Identity>
	[[nodiscard]] constexpr auto identity(const std::uint8_t aSeed) -> Identity
	{
		auto bytes = std::array<std::uint8_t, 32U>{ };
		bytes.fill(aSeed);
		return Identity{ bytes };
	}

	[[nodiscard]] auto commit(const std::uint8_t aSeed) -> core::git_commit_oid
	{
		auto bytes = std::array<std::uint8_t, 32U>{ };
		for (auto index = std::size_t{ 0U }; index < 20U; ++index) {
			bytes[index] = static_cast<std::uint8_t>(aSeed + index);
		}
		return core::git_commit_oid{ core::git_hash_algorithm::sha1, bytes };
	}

	[[nodiscard]] auto session() -> core::agent_session
	{
		return {
			.Id      = core::agent_session_id{ 40U },
			.Profile = core::agent_profile_id{ 1U },
			.Binding = {
				.Host        = core::git_host_id{ 10U },
				.Repository  = core::repository_id{ 20U },
				.PullRequest = core::pull_request_id{ 30U },
				.BaseOid     = commit(1U),
				.HeadOid     = commit(2U),
				.LeftEpoch   = core::epoch_ordinal{ 1U },
				.RightEpoch  = core::epoch_ordinal{ 2U },
			},
		};
	}

	[[nodiscard]] auto profile(const core::agent_protocol aProtocol)
		-> core::agent_profile
	{
		return {
			.Id          = core::agent_profile_id{ 1U },
			.DisplayName = "Canary",
			.Executable  = "/opt/agents/canary",
			.Protocol    = aProtocol,
			.Workspace
			= core::agent_workspace_policy::disposable_review_workspace,
			.AllowedEnvironment = { "HOME", "PATH" },
		};
	}

	[[nodiscard]] auto observation() -> application::agent_context_observation
	{
		const auto comparison = identity<core::file_comparison_digest>(5U);
		const auto anchor     = core::source_line_ref{
			.Comparison = comparison,
			.Side       = core::diff_side::right,
			.Line       = 17U,
		};
		return {
			.ApplicationSession = core::application_session_id{ 1U },
			.Binding            = session().Binding,
			.PullRequestUrl     = "https://github.example/octo/app/pull/30",
			.PreviousUpload     = commit(3U),
			.Files              = {
				{
					.Path    = "src/retry.cpp",
					.Receipt = {
						.File     = identity<core::file_identity>(3U),
						.Material = identity<core::file_material_id>(4U),
						.Read     = core::file_read_state::read,
						.Accepted = true,
					},
					.ChangedSinceReview = true,
				},
			},
			.Private = {
				.LocalComments = {
					{
						.Id   = application::local_comment_id{ 1U },
						.Body = "not selected",
					},
					{
						.Id         = application::local_comment_id{ 2U },
						.Attachment = application::local_comment_attachment{
							.File       = identity<core::file_identity>(3U),
							.Comparison = comparison,
						},
						.Body = "check retry exhaustion",
					},
				},
				.LastReviewedHead = commit(4U),
				.Defects          = {
					{
						.File         = identity<core::file_identity>(3U),
						.Conversation = core::review_conversation_id{ 70U },
						.History      = {
							.Defect = {
								.Id       = core::defect_id{ 80U },
								.Anchor   = anchor,
								.Severity = core::defect_severity::critical,
								.Category = core::defect_category::security,
								.State    = core::defect_state::verified,
							},
							.OriginalAnchor = anchor,
						},
					},
				},
			},
			.Selection = core::supplement_semantic_context{
				.File      = identity<core::file_identity>(3U),
				.Selection = {
					.Comparison    = comparison,
					.PreferredLine = anchor,
				},
				.Confidence         = core::supplement_mapping_confidence::exact,
				.SelectedSourceText = std::string{ "return retry();" },
			},
			.CurrentDraft = application::agent_draft_observation{
				.Choice = { .Id = core::review_draft_id{ 3U }, .Revision = 7U },
				.Draft  = {
					.Id     = core::review_draft_id{ 3U },
					.Anchor = anchor,
					.Body   = "Would a bounded retry be safer?",
				},
			},
			.IncludedNotes = { application::local_comment_id{ 2U } },
			.IncludedDraft = application::agent_draft_choice{ .Id = core::review_draft_id{ 3U }, .Revision = 7U },
		};
	}

	[[nodiscard]] auto built_supplement()
		-> core::agent_context_supplement
	{
		const auto built
			= application::build_agent_context_supplement(observation(), session());
		expect(built.has_value(), "the complete context observation builds");
		return *built;
	}

	[[nodiscard]] auto parent_environment() -> std::map<std::string, std::string>
	{
		return {
			{ "HOME", "/Users/reviewer" },
			{ "PATH", "/usr/bin:/bin" },
			{ "GITHUB_TOKEN", "ghp_the_reviewers_own_authority" },
			{ "AWS_SECRET_ACCESS_KEY", "aws_secret_value" },
			{ "ANTHROPIC_API_KEY", "sk-ant-secret" },
		};
	}

	[[nodiscard]] auto reader() -> application::environment_reader
	{
		return [](const std::string& aName) -> std::optional<std::string> {
			const auto parent = parent_environment();
			const auto found  = parent.find(aName);
			return found == parent.end() ? std::nullopt
										 : std::optional{ found->second };
		};
	}

	void test_private_ledger_observation_is_an_input_not_an_implicit_store()
	{
		const auto built
			= application::build_agent_context_supplement(observation(), session());
		expect(built.has_value(), "the bounded supplied observation builds");
		expect(
			built->LastReviewedHead == commit(4U) && built->Defects.size() == 1U
				&& built->Defects.front().History.Defect.Id == core::defect_id{ 80U },
			"last-reviewed head and exact immutable defect history come from the supplied BPR-0238 observation");
		expect(
			built->Notes.size() == 1U
				&& built->Notes.front().Text == "check retry exhaustion",
			"only the explicitly named private note crosses");

		auto missing          = observation();
		missing.IncludedNotes = { application::local_comment_id{ 99U } };
		const auto missingResult
			= application::build_agent_context_supplement(missing, session());
		expect(
			!missingResult
				&& missingResult.error()
					== application::agent_context_failure::selected_note_missing,
			"an unknown selected note is refused rather than silently omitted");

		auto duplicate = observation();
		duplicate.IncludedNotes.emplace_back(2U);
		const auto duplicateResult
			= application::build_agent_context_supplement(duplicate, session());
		expect(
			!duplicateResult
				&& duplicateResult.error()
					== application::agent_context_failure::duplicate_selected_note,
			"a duplicated selection is refused rather than duplicated on the wire");

		auto duplicateSource = observation();
		duplicateSource.Private.LocalComments.push_back(
			duplicateSource.Private.LocalComments.back());
		const auto duplicateSourceResult
			= application::build_agent_context_supplement(duplicateSource, session());
		expect(
			!duplicateSourceResult
				&& duplicateSourceResult.error()
					== application::agent_context_failure::invalid_observation,
			"a supplied private observation with ambiguous note identity is refused");

		auto stale = observation();
		++stale.IncludedDraft->Revision;
		const auto staleResult
			= application::build_agent_context_supplement(stale, session());
		expect(
			!staleResult
				&& staleResult.error()
					== application::agent_context_failure::selected_draft_stale,
			"a draft edited after its choice is refused rather than retargeted");

		auto invalid = observation();
		invalid.CurrentDraft->Draft.Body.clear();
		const auto invalidResult
			= application::build_agent_context_supplement(invalid, session());
		expect(
			!invalidResult
				&& invalidResult.error()
					== application::agent_context_failure::selected_draft_invalid,
			"an empty selected draft is refused before session persistence");
	}

	/// \brief The asked-for operation crosses only under the workshop press.
	///
	/// \details BPR-0533. The entry point is what admits the operation, so this
	/// is the one seam where "a workshop request" and "a launch that happens to
	/// carry an operation" are told apart. A press carries its exact operation
	/// into the supplement the agent is framed from; the same operation named
	/// under any other gesture is refused whole rather than dropped, because a
	/// supplement built with the field cleared would ask the agent to revise a
	/// comment without saying how.
	void test_the_workshop_operation_crosses_only_under_its_entry_point()
	{
		auto asked              = observation();
		asked.EntryPoint        = core::agent_entry_point::workshop_comment;
		asked.WorkshopOperation = core::workshop_operation::phrase_as_a_question;
		const auto pressed
			= application::build_agent_context_supplement(asked, session());
		expect(
			pressed.has_value()
				&& pressed->Operation
					== core::workshop_operation::phrase_as_a_question,
			"a workshop press carries its exact operation into the supplement");

		const auto plain
			= application::build_agent_context_supplement(observation(), session());
		expect(
			plain.has_value() && !plain->Operation.has_value(),
			"every launch that is not a workshop press carries no operation");

		auto smuggled              = observation();
		smuggled.WorkshopOperation = core::workshop_operation::shorten;
		const auto smuggledResult
			= application::build_agent_context_supplement(smuggled, session());
		expect(
			!smuggledResult
				&& smuggledResult.error()
					== application::agent_context_failure::invalid_observation,
			"an operation riding on a gesture that is not a workshop press is refused whole");

		auto undeclared              = observation();
		undeclared.EntryPoint        = core::agent_entry_point::workshop_comment;
		undeclared.WorkshopOperation = static_cast<core::workshop_operation>(
			core::workshop_operation_count);
		const auto undeclaredResult
			= application::build_agent_context_supplement(undeclared, session());
		expect(
			!undeclaredResult
				&& undeclaredResult.error()
					== application::agent_context_failure::invalid_observation,
			"an operation nobody declared is refused before it reaches the wire");
	}

	[[nodiscard]] auto hex_digest(const std::string_view aText) -> std::string
	{
		constexpr std::string_view digits = "0123456789abcdef";
		auto                       output = std::string{ };
		for (const auto byte : core::sha256({ reinterpret_cast<const std::uint8_t*>(aText.data()), aText.size() })) {
			output.push_back(digits[byte >> 4U]);
			output.push_back(digits[byte & 0x0FU]);
		}
		return output;
	}

	[[nodiscard]] auto workshop_press(const core::workshop_operation aOperation) -> application::agent_context_observation
	{
		auto pressed              = observation();
		pressed.EntryPoint        = core::agent_entry_point::workshop_comment;
		pressed.WorkshopOperation = aOperation;
		return pressed;
	}

	/// \brief [[BPR-1091]]. The SHA-256 of a clarify press's encoded
	/// supplement as the encoder wrote it before the review-feedback hook was
	/// sent (captured at `3c7c56620`). A press with the label helper off must
	/// still produce exactly these bytes.
	constexpr std::string_view workshop_press_wire_before_guidance = "281d8a49f244269639814ad1c567b0acf5f776be8c4012bfbf49bd1412cb6c4f";

	/// \brief [[BPR-1091]]. Helper off: the press's wire is byte for byte
	/// what it was before the guidance existed.
	/// \details [[BPR-1752]]. Version three changed the `schema` line
	/// and nothing else a press writes: with that one line read as version
	/// two, the bytes are still the pinned ones.
	void test_a_press_without_guidance_keeps_its_wire_bytes()
	{
		const auto built = application::build_agent_context_supplement(workshop_press(core::workshop_operation::clarify), session());
		expect(built.has_value() && !built->FeedbackGuidance.has_value() && !built->Brief.has_value(), "a press with no guidance builds and carries none, and no brief");
		auto       encoded = application::encode_agent_supplement(*built);
		const auto version = encoded.find("schema\t3\n");
		expect(version == 0U, "the press is version three");
		encoded.replace(version, 9U, "schema\t2\n");
		const auto digest = hex_digest(encoded);
		if (digest != workshop_press_wire_before_guidance) {
			std::cerr << "workshop-press-wire-digest:" << digest << '\n';
		}
		expect(digest == workshop_press_wire_before_guidance, "a press without guidance writes exactly the bytes it wrote before the hook was sent");
		expect(encoded.find("feedback_guidance") == std::string::npos, "and names no guidance field at all");
	}

	/// \brief [[BPR-1091]]. Helper on: the press carries the effective
	/// review-feedback hook as three lines beside its operation, and nothing
	/// else about the launch moves.
	void test_a_press_carries_the_effective_feedback_guidance_and_nothing_more()
	{
		auto       hooks     = core::writing_hook_settings{ };
		const auto plainFlow = application::workshop_feedback_supplement(hooks, application::review_label_helper::off);
		expect(plainFlow && plainFlow->Source == core::feedback_guidance_source::shipped && plainFlow->Version == "workshop-v1" && plainFlow->Text == application::default_flow_prompt(core::flow_prompt::workshop), "without labels the plain workshop prompt travels");
		hooks.flow(core::flow_prompt::workshop).Text = "Keep the plain wording.";
		const auto editedPlain                       = application::workshop_feedback_supplement(hooks, application::review_label_helper::off);
		expect(editedPlain && editedPlain->Source == core::feedback_guidance_source::profile_override && editedPlain->Text == "Keep the plain wording.", "an edit follows the plain press");
		const auto shipped = application::workshop_feedback_supplement(hooks, application::review_label_helper::on);
		expect(shipped && shipped->Source == core::feedback_guidance_source::shipped && shipped->Version == application::flow_version(core::flow_prompt::workshop_labels)
				   && shipped->Text == application::default_flow_prompt(core::flow_prompt::workshop_labels),
			   "the label helper on sends the shipped default, named by its version");
		hooks.flow(core::flow_prompt::workshop_labels).Text = "Team rule:\tlabel every comment.\nPublish nothing; you cannot.";
		const auto custom                                   = application::workshop_feedback_supplement(hooks, application::review_label_helper::on);
		expect(custom && custom->Source == core::feedback_guidance_source::profile_override && custom->Version == application::flow_version(core::flow_prompt::workshop_labels)
				   && custom->Text == hooks.flow(core::flow_prompt::workshop_labels).Text,
			   "an edited prompt is sent as written, never merged with or appended to the default");
		hooks.flow(core::flow_prompt::outline).Text = "Outline override must not travel.";
		expect(application::workshop_feedback_supplement(hooks, application::review_label_helper::on) == custom, "a tour prompt edit is not review-feedback guidance");

		auto pressed             = workshop_press(core::workshop_operation::clarify);
		pressed.FeedbackGuidance = custom;
		const auto built         = application::build_agent_context_supplement(pressed, session());
		expect(built && built->FeedbackGuidance == custom, "the composed press carries the guidance into the supplement");
		const auto encoded  = application::encode_agent_supplement(*built);
		const auto expected = std::string{ "workshop_operation\tclarify\n"
										   "feedback_guidance.source\tprofile_override\n"
										   "feedback_guidance.version\tworkshop-labels-v1\n"
										   "feedback_guidance.text\tTeam rule:\\tlabel every comment.\\nPublish nothing; you cannot.\n" };
		const auto at       = encoded.find(expected);
		expect(at != std::string::npos && encoded.find("feedback_guidance", at + expected.size()) == std::string::npos, "three escaped lines, once, directly after the operation they qualify");
		auto stripped = encoded;
		stripped.erase(at + std::string_view{ "workshop_operation\tclarify\n" }.size(), expected.size() - std::string_view{ "workshop_operation\tclarify\n" }.size());
		// [[BPR-1752]]. Read as version two, as the press above is.
		stripped.replace(0U, 9U, "schema\t2\n");
		expect(hex_digest(stripped) == workshop_press_wire_before_guidance, "and every other byte of the press is the pre-guidance wire");

		auto defaulted             = workshop_press(core::workshop_operation::shorten);
		defaulted.FeedbackGuidance = shipped;
		const auto defaultWire     = application::encode_agent_supplement(*application::build_agent_context_supplement(defaulted, session()));
		expect(defaultWire.find("feedback_guidance.source\tshipped\nfeedback_guidance.version\tworkshop-labels-v1\nfeedback_guidance.text\t") != std::string::npos, "the shipped default names itself as shipped");

		auto onReview             = observation();
		onReview.FeedbackGuidance = shipped;
		const auto onReviewResult = application::build_agent_context_supplement(onReview, session());
		expect(!onReviewResult && onReviewResult.error() == application::agent_context_failure::invalid_observation, "guidance on a launch-panel review or chat turn is refused whole");
		auto onChat             = observation();
		onChat.ChatMessage      = "is this safe?";
		onChat.FeedbackGuidance = shipped;
		expect(!application::build_agent_context_supplement(onChat, session()), "and on a chat send");

		// No new authority: the same profile, environment, arguments and
		// framing with and without the guidance; only the payload grows.
		for (const auto protocol : { core::agent_protocol::codex_jsonl_exec, core::agent_protocol::claude_stream_json, core::agent_protocol::external_terminal }) {
			auto       plain     = *application::build_agent_context_supplement(workshop_press(core::workshop_operation::clarify), session());
			const auto with      = application::build_agent_launch(profile(protocol), *built, reader());
			const auto without   = application::build_agent_launch(profile(protocol), plain, reader());
			const auto sameShape = with && without && with->Arguments == without->Arguments && with->Environment == without->Environment && with->Executable == without->Executable
				&& with->WritingOnly == without->WritingOnly && with->WorkingDirectory == without->WorkingDirectory && with->Input.size() > without->Input.size();
			expect(sameShape, "guidance adds no argument, environment variable, tool or executable to any protocol's launch");
		}
	}

	/// [[BPR-1752]], RFC-BPR-0092. A review request's brief crosses
	/// whole after every version-two field, counted and with its cuts stated;
	/// a launch without one writes no brief line.
	void test_the_brief_crosses_after_the_version_two_fields()
	{
		auto observed  = observation();
		observed.Brief = core::bound_review_brief({
			.Title       = "Bound the retry",
			.Description = "Line one\nLine two",
			.BaseBranch  = "main",
			.Files       = { { .Path = "src/retry.cpp" }, { .Path = "src/new.cpp", .PreviousPath = "src/old.cpp", .Status = core::brief_file_status::renamed } },
			.Threads     = { { .Path = "src/retry.cpp", .Line = 12U, .Comments = { { .Author = "octo", .Body = "Is this bounded?" } } } },
			.Workspace   = core::brief_workspace::linked_clone_history,
			.Skill       = core::brief_review_skill{ .Source = core::review_skill_source::built_in, .Version = 1U, .Text = std::string{ application::built_in_review_skill() } },
			// [[BPR-2059]]. The suggested-comment format, as a profile override.
			.CommentFormat = core::supplement_feedback_guidance{ .Source = core::feedback_guidance_source::profile_override, .Version = "suggested-comment-v1", .Text = "One sentence.\nThen the fix." },
			// [[BPR-1753]], owner decision (b): the conversation so far.
			.Conversation = { { .Asked = "Does this work?", .Answered = "Yes.\nThe loop ends." } },
		});
		expect(observed.Brief.has_value(), "the fixture brief is within its bounds");
		const auto built = application::build_agent_context_supplement(observed, session());
		expect(built.has_value() && built->Brief == observed.Brief, "the brief rides the supplement unchanged");
		const auto encoded = application::encode_agent_supplement(*built);
		for (const auto required : {
				 "brief.title\tBound the retry\n",
				 "brief.description\tLine one\\nLine two\n",
				 "brief.description.cut_bytes\t0\n",
				 "brief.base_branch\tmain\n",
				 "brief.workspace\tlinked_clone_history\n",
				 "brief.file.count\t2\n",
				 "brief.file.1.status\trenamed\n",
				 "brief.file.1.previous_path\tsrc/old.cpp\n",
				 "brief.file.omitted\t0\n",
				 "brief.thread.count\t1\n",
				 "brief.thread.0.line\t12\n",
				 "brief.thread.0.resolved\t0\n",
				 "brief.thread.0.comment.0.author\tocto\n",
				 "brief.thread.0.comment.0.body\tIs this bounded?\n",
				 "brief.thread.omitted\t0\n",
				 "brief.conversation.count\t1\n",
				 "brief.conversation.0.asked\tDoes this work?\n",
				 "brief.conversation.0.answered\tYes.\\nThe loop ends.\n",
				 "brief.conversation.omitted\t0\n",
				 "brief.skill.present\t1\n",
				 "brief.skill.source\tbuilt_in\n",
				 "brief.skill.version\t1\n",
				 "brief.comment_format.source\tprofile_override\n",
				 "brief.comment_format.version\tsuggested-comment-v1\n",
				 "brief.comment_format.text\tOne sentence.\\nThen the fix.\n",
			 }) {
			expect(encoded.find(required) != std::string::npos, "the exact brief field is encoded");
		}
		expect(encoded.find("brief.diff\tgit diff ") != std::string::npos && encoded.find("brief.skill.text\t---\\nname: bpr-pr-review") != std::string::npos,
			   "the diff is named and the skill's text is carried whole");
		expect(encoded.find("brief.title") > encoded.find("draft.count"), "the brief follows every version-two field");
		auto snapshot              = *built;
		snapshot.Brief->Workspace  = core::brief_workspace::private_snapshot;
		const auto snapshotEncoded = application::encode_agent_supplement(snapshot);
		expect(snapshotEncoded.find("brief.diff\t\n") != std::string::npos, "a snapshot names no diff: it has no base");
		const auto without = application::encode_agent_supplement(*application::build_agent_context_supplement(observation(), session()));
		expect(without.find("brief.") == std::string::npos, "a launch without a brief writes no brief line");
		auto oversized         = observed;
		oversized.Brief->Title = std::string(core::maximum_brief_title_bytes + 1U, 't');
		expect(!application::build_agent_context_supplement(oversized, session()), "a brief outside its bounds refuses the build");
	}

	/// [[BPR-1773]]. A conversation is read from its review thread, and
	/// crosses after the version-two fields with its comments and lines; a
	/// launch without one writes no conversation line.
	void test_a_conversation_is_read_and_crosses()
	{
		auto thread                           = application::github_review_thread_record{ };
		thread.Path                           = "src/cache.cpp";
		thread.Line                           = 42U;
		thread.OriginalLine                   = 40U;
		thread.DiffSide                       = application::github_diff_side::right;
		thread.Resolved                       = false;
		auto opening                          = application::github_review_comment_record{ };
		opening.Author                        = application::github_actor_record{ };
		opening.Author->Login                 = "ana";
		opening.Body                          = "Can this race?";
		opening.Observation.StartLine         = 41U;
		opening.Observation.OriginalStartLine = 39U;
		auto gone                             = opening;
		gone.Deleted                          = true;
		gone.Body                             = "deleted";
		auto reply                            = application::github_review_comment_record{ };
		reply.Body                            = "The lock covers it.";
		thread.Comments                       = { opening, gone, reply };
		const auto read                       = application::read_conversation(thread);
		const auto expectedComments           = std::vector<core::brief_comment>{ { "ana", "Can this race?" }, { "", "The lock covers it." } };
		expect(read.Subject == core::conversation_subject::review_thread && read.Path == "src/cache.cpp" && read.Line == 42U && read.StartLine == 41U
				   && read.Comments == expectedComments,
			   "a thread is read with its current lines, its range from the opening comment, and its comments without the deleted one");
		auto outdated = thread;
		outdated.Line.reset();
		outdated.Outdated = true;
		const auto old    = application::read_conversation(outdated);
		expect(old.Line == 40U && old.StartLine == 39U && old.Outdated, "an outdated thread is read at its original lines");

		auto input            = read;
		input.Excerpt         = core::conversation_excerpt{ .FirstLine = 40U, .Lines = { "lock();", "if (!entry) {", "\treturn;" }, .AnchorFirst = 41U, .AnchorLast = 42U };
		auto observed         = observation();
		observed.ChatMessage  = "Who is right?";
		observed.EntryPoint   = core::agent_entry_point::ask_about_conversation;
		observed.Conversation = core::bound_conversation(input);
		const auto built      = application::build_agent_context_supplement(observed, session());
		expect(built.has_value() && built->Conversation == observed.Conversation, "the conversation rides the supplement unchanged");
		const auto encoded = application::encode_agent_supplement(*built);
		for (const auto required : {
				 "conversation.subject\treview_thread\n",
				 "conversation.path\tsrc/cache.cpp\n",
				 "conversation.start_line\t41\n",
				 "conversation.line\t42\n",
				 "conversation.resolved\t0\n",
				 "conversation.comment.count\t2\n",
				 "conversation.comment.0.author\tana\n",
				 "conversation.comment.0.body\tCan this race?\n",
				 "conversation.comment.1.body\tThe lock covers it.\n",
				 "conversation.comment.omitted\t0\n",
				 "conversation.excerpt.present\t1\n",
				 "conversation.excerpt.side\thead\n",
				 "conversation.excerpt.first_line\t40\n",
				 "conversation.excerpt.anchor_first\t41\n",
				 "conversation.excerpt.anchor_last\t42\n",
				 "conversation.excerpt.line.count\t3\n",
				 "conversation.excerpt.line.2\t\\treturn;\n",
			 }) {
			expect(encoded.find(required) != std::string::npos, "the exact conversation field is encoded");
		}
		expect(encoded.find("conversation.subject") > encoded.find("draft.count"), "the conversation follows every version-two field");
		const auto without = application::encode_agent_supplement(*application::build_agent_context_supplement(observation(), session()));
		expect(without.find("conversation.") == std::string::npos, "a launch without a conversation writes no conversation line");
		auto forged                                = observed;
		forged.Conversation->Comments.front().Body = std::string(core::maximum_conversation_comment_bytes + 1U, 'x');
		expect(!application::build_agent_context_supplement(forged, session()), "a conversation outside its bounds refuses the build");
	}

	/// [[BPR-1753]], owner decision 2026-10-23 ("Yep build it like
	/// that"). The findings a real agent writes in its answer, fenced as the
	/// review skill asks, become findings the host states the rest of: the
	/// provider and revisions are the session's, and only a file the snapshot
	/// froze is anchored.
	void test_review_findings_are_read_from_the_answer()
	{
		const auto frozen = core::agent_finding_snapshot{
			.Binding = session().Binding,
			.Files   = { { .Path = "src/retry.cpp", .Comparison = identity<core::file_comparison_digest>(7U), .LeftLineCount = 50U, .RightLineCount = 60U } },
		};
		const auto answer = std::string{ "**Summary:** two findings.\n\n```bpr-findings\n"
										 "{\"findings\": ["
										 "{\"path\": \"src/retry.cpp\", \"startLine\": 42, \"endLine\": 44, \"severity\": \"major\", \"category\": \"correctness\", "
										 "\"confidence\": \"high\", \"claim\": \"The budget resets.\", \"suggestedComment\": \"Reset once per request?\"},"
										 "{\"path\": \"src/other.cpp\", \"startLine\": 3, \"claim\": \"Unchecked.\"},"
										 "{\"path\": \"\", \"startLine\": 1, \"claim\": \"No path.\"},"
										 "{\"path\": \"src/x.cpp\", \"startLine\": 1, \"claim\": \"Bad\", \"severity\": \"huge\"}"
										 "]}\n```\n" };
		const auto read   = application::decode_agent_review_findings(answer, session(), frozen);
		expect(read && read->Session == session().Id && read->Findings.size() == 2U, "the two findings are read; the malformed entries are left out");
		const auto& first = read->Findings[0];
		expect(first.Provider == session().Profile && first.AnalyzedBaseOid == session().Binding.BaseOid && first.AnalyzedHeadOid == session().Binding.HeadOid
				   && first.Lines.Begin == 41U && first.Lines.End == 44U && first.Severity == core::defect_severity::major && first.SuggestedComment == std::optional<std::string>{ "Reset once per request?" }
				   && first.Anchor.Line && first.Anchor.Line->Comparison == frozen.Files.front().Comparison && first.Anchor.Line->Side == core::diff_side::right && first.Anchor.Line->Line == 41U,
			   "a finding on the frozen file is anchored at its first line, with the session's provider and revisions");
		expect(core::validate_agent_finding(first, frozen).State == core::agent_finding_anchor_state::anchored, "and the core finds the anchor holds");
		const auto& second = read->Findings[1];
		expect(!second.Anchor.Line && second.Lines.Begin == 2U && second.Lines.End == 3U && second.Severity == core::defect_severity::minor && !second.SuggestedComment,
			   "a finding on another file has no anchor, one line, and the defaults");
		expect(core::validate_agent_finding(second, frozen).State == core::agent_finding_anchor_state::unanchored, "so it is delivered unanchored");
		expect(!application::decode_agent_review_findings("No block here.", session(), frozen), "an answer without the fence has no findings");
		const auto empty = application::decode_agent_review_findings("Nothing.\n```bpr-findings\n[]\n```", session(), frozen);
		expect(empty && empty->Findings.empty(), "an empty list is an answer with no finding");
		// [[BPR-1861]]. A suggested comment holding a fenced code block puts
		// backticks inside a JSON string; the block ends where its JSON does,
		// so the finding is read whole. Synthetic text only.
		const auto fencedAnswer = std::string{ "One finding.\n\n```bpr-findings\n"
											   "{\"findings\": [{\"path\": \"src/retry.cpp\", \"startLine\": 42, \"claim\": \"A \\\"budget\\\" } ] resets.\", "
											   "\"suggestedComment\": \"suggestion: guard it\\n\\n```cpp\\nauto* widget = make_widget();\\nreturn widget;\\n```\\n\\nIs [0] reached?\"}]}\n```\n" };
		const auto fencedRead   = application::decode_agent_review_findings(fencedAnswer, session(), frozen);
		expect(fencedRead && fencedRead->Findings.size() == 1U && fencedRead->Findings.front().Claim == "A \"budget\" } ] resets."
				   && fencedRead->Findings.front().SuggestedComment
					   == std::optional<std::string>{ "suggestion: guard it\n\n```cpp\nauto* widget = make_widget();\nreturn widget;\n```\n\nIs [0] reached?" },
			   "a suggestion with a fenced code block, escaped quotes, braces and brackets is read whole");
		const auto truncated = application::decode_agent_review_findings("Cut.\n```bpr-findings\n{\"findings\": [{\"path\": \"src/retry.cpp\", \"claim\": \"```cpp", session(), frozen);
		expect(!truncated, "a truncated block yields no findings");
	}

	void test_the_complete_encoding_preserves_presence_and_exact_identity()
	{
		const auto encoded = application::encode_agent_supplement(built_supplement());
		for (const auto required : {
				 "schema\t3\n",
				 "session\t40\n",
				 "profile\t1\n",
				 "host\t10\n",
				 "repository\t20\n",
				 "pull_request\t30\n",
				 "pull_request_url\thttps://github.example/octo/app/pull/30\n",
				 "left_epoch\t1\n",
				 "right_epoch\t2\n",
				 "previous_upload.present\t1\n",
				 "last_reviewed_head.present\t1\n",
				 "file.count\t1\n",
				 "file.0.path\tsrc/retry.cpp\n",
				 "file.0.read\t2\n",
				 "file.0.changed_since_review\t1\n",
				 "file.0.accepted\t1\n",
				 "defect.count\t1\n",
				 "defect.0.conversation\t70\n",
				 "defect.0.id\t80\n",
				 "selection.present\t1\n",
				 "selection.mapping_confidence\t0\n",
				 "selection.source_text.present\t1\n",
				 "selection.source_text.value\treturn retry();\n",
				 "note.count\t1\n",
				 "note.0.text\tcheck retry exhaustion\n",
				 "draft.count\t1\n",
				 "draft.0.text\tWould a bounded retry be safer?\n",
			 }) {
			expect(
				encoded.find(required) != std::string::npos,
				"the exact required context field is encoded");
		}

		auto absent = built_supplement();
		absent.PreviousUpload.reset();
		absent.Selection->SelectedSourceText.reset();
		const auto absentEncoded = application::encode_agent_supplement(absent);
		expect(
			absentEncoded.find("previous_upload.present\t0\n")
					!= std::string::npos
				&& absentEncoded.find("selection.source_text.present\t0\n")
					!= std::string::npos,
			"absent revisions and source text are explicit on the wire");
		absent.Selection->SelectedSourceText = std::string{ };
		const auto emptyEncoded              = application::encode_agent_supplement(absent);
		expect(
			emptyEncoded.find("selection.source_text.present\t1\n")
					!= std::string::npos
				&& emptyEncoded.find("selection.source_text.value\t\n")
					!= std::string::npos,
			"present empty source text does not collapse into absence");
	}

	void test_each_protocol_has_exact_argv_and_distinct_input_framing()
	{
		const auto protocols = std::array{
			core::agent_protocol::codex_app_server,
			core::agent_protocol::codex_jsonl_exec,
			core::agent_protocol::claude_stream_json,
			core::agent_protocol::external_terminal,
		};
		// [[BPR-2139]], [[BPR-2437]]. MCP servers and web search are off unless the agent says otherwise.
		const auto expectedArguments = std::array{
			std::vector<std::string>{ "app-server", "-c", "mcp_servers={}", "-c", "tools.web_search=false", "-c", "web_search=\"disabled\"", "-c", "features.apps=false" },
			std::vector<std::string>{ "exec", "--json", "--cd", "{workspace}", "-c", "mcp_servers={}", "-c", "tools.web_search=false", "-c", "web_search=\"disabled\"", "-c", "features.apps=false", "-" },
			std::vector<std::string>{
				"-p",
				"--disallowedTools",
				"WebSearch,WebFetch",
				"--strict-mcp-config",
				"--mcp-config",
				R"({"mcpServers":{}})",
				"--input-format",
				"stream-json",
				"--output-format",
				"stream-json",
				"--verbose",
			},
			std::vector<std::string>{ },
		};
		const auto inputPrefixes = std::array{
			std::string_view{ "{\"method\":\"initialize\"" },
			std::string_view{ "BPR-CONTEXT/2 CODEX-EXEC\n" },
			std::string_view{ "{\"type\":\"user\"" },
			std::string_view{ "BPR-CONTEXT/2 EXTERNAL-TERMINAL\n" },
		};
		for (auto index = std::size_t{ 0U }; index < protocols.size(); ++index) {
			const auto launched = application::build_agent_launch(
				profile(protocols[index]), built_supplement(), reader());
			expect(launched.has_value(), "the matching profile and session launch");
			expect(
				launched->Arguments == expectedArguments[index]
					&& launched->Input.starts_with(inputPrefixes[index])
					&& (launched->DeferredContext.empty()
						== (protocols[index]
							!= core::agent_protocol::codex_app_server)),
				"each protocol has its exact argv and distinct stdin framing");
			for (const auto& argument : launched->Arguments) {
				expect(
					argument.find("check retry exhaustion") == std::string::npos
						&& argument.find("github.example") == std::string::npos,
					"no context field reaches process-list-visible argv");
			}
		}

		const auto appServer = application::build_agent_launch(
			profile(core::agent_protocol::codex_app_server),
			built_supplement(),
			reader());
		expect(appServer.has_value(), "the App Server request builds");
		const auto initialized = application::build_agent_protocol_followup(
			*appServer,
			{
				.Kind
				= application::agent_protocol_event_kind::initialization_complete,
			});
		const auto turn = application::build_agent_protocol_followup(
			*appServer,
			{
				.Kind = application::agent_protocol_event_kind::context_channel_ready,
				.Text = "thread-7",
			});
		expect(
			initialized
				&& *initialized
					== "{\"method\":\"initialized\"}\n"
					   "{\"method\":\"thread/start\",\"id\":1,\"params\":{}}\n"
				&& turn && turn->find("\"threadId\":\"thread-7\"") != std::string::npos
				&& turn->find("schema\\t3\\n") != std::string::npos,
			"App Server context waits for its initialized thread and then travels in a turn input");
	}

	void test_no_credential_crosses_the_environment_boundary()
	{
		const auto launched = application::build_agent_launch(
			profile(core::agent_protocol::codex_jsonl_exec),
			built_supplement(),
			reader());
		expect(launched.has_value(), "the launch request builds");
		auto names = std::vector<std::string>{ };
		for (const auto& [name, value] : launched->Environment) {
			static_cast<void>(value);
			names.push_back(name);
		}
		std::ranges::sort(names);
		expect(
			names == std::vector<std::string>{ "HOME", "PATH" },
			"the complete child environment equals the allowlist");
		const auto parent = parent_environment();
		for (const auto secret :
			 { "GITHUB_TOKEN", "AWS_SECRET_ACCESS_KEY", "ANTHROPIC_API_KEY" }) {
			expect(
				parent.contains(secret)
					&& std::ranges::find(names, secret) == names.end(),
				"a planted parent credential is absent from the child request");
		}

		// [[BPR-2432]]. The one name Windows localhost resolution needs
		// reaches the exact request, without opening the profile directories.
		const auto profiles = core::built_in_agent_profiles();
		const auto agy      = std::ranges::find(profiles, core::antigravity_acp_profile_id, &core::agent_profile::Id);
		expect(agy != profiles.end(), "the built-in Antigravity profile is available");
		const auto system = application::materialize_agent_environment(*agy, [](const std::string& aName) -> std::optional<std::string> {
			if (aName == "SystemRoot") {
				return R"(C:\Windows)";
			}
			if (aName == "APPDATA" || aName == "USERPROFILE" || aName == "LOCALAPPDATA" || aName == "GITHUB_TOKEN") {
				return "not admitted";
			}
			return std::nullopt;
		});
#if defined(_WIN32)
		expect(system.size() == 1U && system[0].first == "SystemRoot" && system[0].second == R"(C:\Windows)", "only the system directory is added");
#else
		expect(system.empty(), "a similarly named environment variable elsewhere is not a Windows directory");
#endif

		auto hostile               = profile(core::agent_protocol::codex_jsonl_exec);
		hostile.AllowedEnvironment = {
			"HOME",
			"github_token",
			"ANTHROPIC_API_KEY",
			"aws_secret_access_key",
			"GIT_ASKPASS",
			"git_config_value_0",
		};
		const auto filtered = application::materialize_agent_environment(
			hostile,
			[](const std::string& aName) -> std::optional<std::string> {
				return aName == "HOME" ? std::optional{ std::string{ "/safe" } }
									   : std::optional{ std::string{ "secret" } };
			});
		expect(
			filtered.empty(),
			"direct environment materialization refuses an invalid profile whole");
		const auto refused = application::build_agent_launch(
			hostile, built_supplement(), reader());
		expect(
			!refused
				&& refused.error()
					== application::agent_launch_failure::invalid_profile,
			"launch construction refuses a profile that names any credential alias");
	}

	void test_launch_refuses_inexact_profile_session_and_schema()
	{
		auto invalidProfile     = profile(core::agent_protocol::codex_jsonl_exec);
		invalidProfile.Protocol = static_cast<core::agent_protocol>(255U);
		const auto invalid      = application::build_agent_launch(
			invalidProfile, built_supplement(), reader());
		expect(
			!invalid
				&& invalid.error()
					== application::agent_launch_failure::invalid_profile,
			"an unknown process protocol is refused before launch framing");

		auto wrongProfile     = profile(core::agent_protocol::codex_jsonl_exec);
		wrongProfile.Id       = core::agent_profile_id{ 9U };
		const auto mismatched = application::build_agent_launch(
			wrongProfile, built_supplement(), reader());
		expect(
			!mismatched
				&& mismatched.error()
					== application::agent_launch_failure::profile_session_mismatch,
			"a profile cannot launch a supplement pinned to another profile");

		auto wrongSchema          = built_supplement();
		wrongSchema.SchemaVersion = 99U;
		const auto unsupported    = application::build_agent_launch(
			profile(core::agent_protocol::codex_jsonl_exec),
			wrongSchema,
			reader());
		expect(
			!unsupported
				&& unsupported.error()
					== application::agent_launch_failure::unsupported_supplement_schema,
			"an unsupported context schema is refused rather than guessed");
	}

#if defined(__GNUC__) && !defined(__clang__)
	// GCC 15's -Wdangling-pointer reports the braced event lists below as
	// dangling at the function's end. Every event owns its strings; nothing
	// outlives its list.
	#pragma GCC diagnostic push
	#pragma GCC diagnostic ignored "-Wdangling-pointer"
#endif
	void test_every_protocol_decoder_handles_partial_frames()
	{
		auto escapedText = std::string{ "one/two \" " };
		escapedText += "\xE2\x98\xBA \xF0\x9F\x98\x80";
		const auto protocols = std::array{
			core::agent_protocol::codex_app_server,
			core::agent_protocol::codex_jsonl_exec,
			core::agent_protocol::claude_stream_json,
			core::agent_protocol::external_terminal,
		};
		const auto frames = std::array{
			std::string{
				"{\"id\":0,\"result\":{}}\n"
				"{\"id\":1,\"result\":{\"thread\":{\"id\":\"thread-7\"}}}\n"
				"{\"id\":2,\"result\":{\"turn\":{\"id\":\"turn-8\","
				"\"items\":[],\"status\":\"inProgress\"}}}\n"
				"{\"method\":\"item/agentMessage/delta\",\"params\":{"
				"\"threadId\":\"thread-7\",\"turnId\":\"turn-8\","
				"\"itemId\":\"item-9\","
				"\"delta\":\"one\\/two \\\" \\u263A \\uD83D\\uDE00\"}}\n"
				"{\"method\":\"turn/completed\",\"params\":{"
				"\"threadId\":\"thread-7\",\"turn\":{\"id\":\"turn-8\","
				"\"items\":[],\"status\":\"completed\"}}}\n" },
			std::string{
				"{\"type\":\"thread.started\",\"thread_id\":\"thread-7\"}\n"
				"{\"type\":\"turn.started\"}\n"
				"{\"type\":\"item.completed\",\"item\":{\"id\":\"item-1\","
				"\"type\":\"agent_message\","
				"\"text\":\"one\\/two \\\" \\u263A \\uD83D\\uDE00\"}}\n"
				"{\"type\":\"turn.completed\",\"usage\":{}}\n" },
			std::string{
				"{\"type\":\"system\",\"subtype\":\"init\","
				"\"session_id\":\"session-6\"}\n"
				"{\"type\":\"assistant\",\"session_id\":\"session-6\","
				"\"message\":{\"role\":\"assistant\",\"content\":[{"
				"\"type\":\"text\","
				"\"text\":\"one\\/two \\\" \\u263A \\uD83D\\uDE00\"}]}}\n"
				"{\"type\":\"result\",\"subtype\":\"success\","
				"\"is_error\":false,\"result\":\"done\","
				"\"session_id\":\"session-6\"}\n" },
			std::string{ "one\ntwo" },
		};
		for (auto index = std::size_t{ 0U }; index < protocols.size(); ++index) {
			auto decoder  = application::agent_protocol_decoder{ protocols[index] };
			auto messages = std::vector<application::agent_protocol_event>{ };
			for (const auto character : frames[index]) {
				const auto decoded = decoder.push(std::string_view{ &character, 1U });
				expect(decoded.has_value(), "each one-byte partial frame is accepted");
				if (protocols[index] == core::agent_protocol::codex_app_server) {
					for (const auto& event : *decoded) {
						if (event.Kind != application::agent_protocol_event_kind::output) {
							expect(
								decoder.acknowledge_followup(event.Kind).has_value(),
								"the next App Server response is enabled only after its follow-up write");
						}
					}
				}
				messages.insert(messages.end(), decoded->begin(), decoded->end());
			}
			const auto trailing = decoder.finish();
			expect(trailing.has_value(), "the complete partial stream finishes");
			messages.insert(messages.end(), trailing->begin(), trailing->end());
			if (protocols[index] == core::agent_protocol::codex_app_server) {
				expect(
					messages
						== std::vector<application::agent_protocol_event>{
							{
								.Kind = application::agent_protocol_event_kind::initialization_complete,
							},
							{
								.Kind = application::agent_protocol_event_kind::context_channel_ready,
								.Text = "thread-7",
							},
							{
								.Kind = application::agent_protocol_event_kind::output,
								.Text = escapedText,
							},
						},
					"App Server control and output frames remain ordered");
				continue;
			}
			const auto expected = protocols[index]
					== core::agent_protocol::external_terminal
				? std::vector<application::agent_protocol_event>{
					  { .Text = "one" },
					  { .Text = "two" },
				  }
				: std::vector<application::agent_protocol_event>{
					  { .Text = escapedText },
				  };
			expect(
				messages == expected,
				"messages are emitted only after complete protocol-specific frames");
		}

		auto preemptive = application::agent_protocol_decoder{
			core::agent_protocol::codex_app_server
		};
		const auto preemptiveResult = preemptive.push(
			"{\"id\":0,\"result\":{}}\n"
			"{\"id\":1,\"result\":{\"thread\":{\"id\":\"thread\"}}}\n"
			"{\"id\":2,\"result\":{\"turn\":{\"id\":\"turn\","
			"\"items\":[],\"status\":\"inProgress\"}}}\n");
		expect(
			!preemptiveResult
				&& preemptiveResult.error()
					== application::agent_protocol_failure::causal_violation,
			"batched App Server responses cannot outrun host follow-up writes");

		auto malformed
			= application::agent_protocol_decoder{ core::agent_protocol::codex_jsonl_exec };
		expect(
			malformed.push(
						 "{\"type\":\"thread.started\",\"thread_id\":\"thread\"}\n"
						 "{\"type\":\"turn.started\"}\n")
					.has_value()
				&& !malformed.push(
					"{\"type\":\"item.completed\" \"item\":{}}\n"),
			"malformed JSON is refused rather than accepted by substring shape");

		auto duplicateKey
			= application::agent_protocol_decoder{ core::agent_protocol::codex_jsonl_exec };
		expect(
			!duplicateKey.push(
				"{\"type\":\"thread.started\",\"type\":\"turn.started\","
				"\"thread_id\":\"thread\"}\n"),
			"duplicate JSON keys are refused rather than resolved ambiguously");

		auto invalidUnicode
			= application::agent_protocol_decoder{ core::agent_protocol::codex_jsonl_exec };
		expect(
			!invalidUnicode.push(
				"{\"type\":\"thread.started\",\"thread_id\":\"\\uD800\"}\n"),
			"an unpaired Unicode surrogate is malformed JSON");

		for (const auto& invalid : {
				 std::string{ "\x80", 1U },
				 std::string{ "\xC0\xAF", 2U },
				 std::string{ "\xED\xA0\x80", 3U },
				 std::string{ "\xF4\x90\x80\x80", 4U },
				 std::string{ "\xE2\x82", 2U },
			 }) {
			auto rawFrame
				= std::string{ "{\"type\":\"thread.started\",\"thread_id\":\"" };
			rawFrame += invalid;
			rawFrame += "\"}\n";
			auto rawDecoder = application::agent_protocol_decoder{
				core::agent_protocol::codex_jsonl_exec
			};
			expect(
				!rawDecoder.push(rawFrame),
				"lone, overlong, surrogate, out-of-range, and truncated raw UTF-8 are refused");
		}

		auto rawUnicode = application::agent_protocol_decoder{
			core::agent_protocol::codex_jsonl_exec
		};
		expect(
			rawUnicode
				.push(
					"{\"type\":\"thread.started\",\"thread_id\":\"thread\"}\n"
					"{\"type\":\"turn.started\"}\n")
				.has_value(),
			"the raw-Unicode probe enters the Codex output phase");
		auto rawText = std::string{ "raw " };
		rawText += "\xE2\x98\xBA \xF0\x9F\x98\x80";
		auto rawMessage
			= std::string{ "{\"type\":\"item.completed\",\"item\":{"
						   "\"id\":\"item\",\"type\":\"agent_message\",\"text\":\"" };
		rawMessage += rawText;
		rawMessage += "\"}}\n";
		const auto rawDecoded = rawUnicode.push(rawMessage);
		expect(
			rawDecoded
				&& *rawDecoded
					== std::vector<application::agent_protocol_event>{ {
						.Text = rawText,
					} },
			"valid raw BMP and supplementary Unicode survive decoding exactly");
		expect(
			rawUnicode
					.push("{\"type\":\"turn.completed\",\"usage\":{}}\n")
					.has_value()
				&& rawUnicode.finish().has_value(),
			"valid raw Unicode does not disturb terminal validation");

		auto incomplete = application::agent_protocol_decoder{
			core::agent_protocol::claude_stream_json
		};
		expect(
			incomplete.push(
						  "{\"type\":\"system\",\"subtype\":\"init\","
						  "\"session_id\":\"session\"}\n"
						  "{\"type\":\"assistant\",\"session_id\":\"session\","
						  "\"message\":{\"role\":\"assistant\",\"content\":[]}}\n")
					.has_value()
				&& !incomplete.finish(),
			"Claude output without its terminal result is a protocol failure");

		auto claudeFailure = application::agent_protocol_decoder{
			core::agent_protocol::claude_stream_json
		};
		expect(
			claudeFailure
				.push(
					"{\"type\":\"system\",\"subtype\":\"init\","
					"\"session_id\":\"session\"}\n"
					"{\"type\":\"assistant\",\"session_id\":\"session\","
					"\"message\":{\"role\":\"assistant\",\"content\":[]}}\n")
				.has_value(),
			"Claude accepts its documented initialization and assistant sequence");
		const auto claudeError = claudeFailure.push(
			"{\"type\":\"result\",\"subtype\":\"error_during_execution\","
			"\"is_error\":true,\"session_id\":\"session\"}\n");
		expect(
			!claudeError
				&& claudeError.error()
					== application::agent_protocol_failure::remote_failed,
			"Claude's documented error result remains an exact typed failure");

		const auto advanceAppToTurn = [](application::agent_protocol_decoder& aApp) {
			const auto initialized = aApp.push("{\"id\":0,\"result\":{}}\n");
			expect(
				initialized && initialized->size() == 1U
					&& aApp
						   .acknowledge_followup(initialized->front().Kind)
						   .has_value(),
				"App Server initialization is followed before thread response");
			const auto thread = aApp.push(
				"{\"id\":1,\"result\":{\"thread\":{\"id\":\"thread\"}}}\n");
			expect(
				thread && thread->size() == 1U
					&& aApp.acknowledge_followup(thread->front().Kind).has_value(),
				"App Server thread start is followed before turn response");
			expect(
				aApp.push(
						"{\"id\":2,\"result\":{\"turn\":{\"id\":\"turn\","
						"\"items\":[],\"status\":\"inProgress\"}}}\n")
					.has_value(),
				"App Server consumes id-2 only after the turn-start write");
		};

		for (const auto& [status, failure] : {
				 std::pair{
					 std::string_view{ "failed" },
					 application::agent_protocol_failure::remote_failed },
				 std::pair{
					 std::string_view{ "interrupted" },
					 application::agent_protocol_failure::remote_interrupted },
			 }) {
			auto app = application::agent_protocol_decoder{
				core::agent_protocol::codex_app_server
			};
			advanceAppToTurn(app);
			const auto terminal = app.push(
				"{\"method\":\"turn/completed\",\"params\":{"
				"\"threadId\":\"thread\",\"turn\":{\"id\":\"turn\","
				"\"items\":[],\"status\":\""
				+ std::string{ status } + "\"}}}\n");
			expect(
				!terminal && terminal.error() == failure,
				"App Server failed and interrupted statuses stay distinct");
		}

		auto missingTurnResponse = application::agent_protocol_decoder{
			core::agent_protocol::codex_app_server
		};
		const auto initialized
			= missingTurnResponse.push("{\"id\":0,\"result\":{}}\n");
		expect(
			initialized && initialized->size() == 1U
				&& missingTurnResponse
					   .acknowledge_followup(initialized->front().Kind)
					   .has_value(),
			"the missing-turn-response probe completes initialization causally");
		const auto thread = missingTurnResponse.push(
			"{\"id\":1,\"result\":{\"thread\":{\"id\":\"thread\"}}}\n");
		expect(
			thread && thread->size() == 1U
				&& missingTurnResponse
					   .acknowledge_followup(thread->front().Kind)
					   .has_value()
				&& !missingTurnResponse.push(
					"{\"method\":\"turn/completed\",\"params\":{"
					"\"threadId\":\"thread\",\"turn\":{\"id\":\"turn\","
					"\"items\":[],\"status\":\"completed\"}}}\n"),
			"App Server cannot skip the response to BetterPullReview's id-2 request");

		auto oversized = application::agent_protocol_decoder{
			core::agent_protocol::external_terminal
		};
		const auto refusedFrame = oversized.push(
			std::string(application::maximum_agent_frame_bytes + 1U, 'x'));
		expect(
			!refusedFrame
				&& refusedFrame.error()
					== application::agent_protocol_failure::frame_too_large,
			"a frame beyond the fixed bound is refused before further buffering");

		// The total ceiling and the per-frame ceiling are separate limits, so
		// this flood keeps every frame inside the frame bound and can only be
		// refused by the total.
		auto flooded = application::agent_protocol_decoder{
			core::agent_protocol::external_terminal
		};
		const auto line = std::string(
							  application::maximum_agent_frame_bytes / 2U, 'o')
			+ "\n";
		auto flooding = flooded.push(line);
		for (auto written = line.size();
			 flooding
			 && written < application::maximum_agent_stdout_bytes + line.size();
			 written += line.size()) {
			flooding = flooded.push(line);
		}
		expect(
			!flooding
				&& flooding.error()
					== application::agent_protocol_failure::output_too_large,
			"output past the total ceiling is refused as its own exact cause");

		// A refused decoder answers every later call with the generic cause,
		// including `finish`. The host calls `finish` after its last drain, so
		// a host that treated this answer as new information would restate an
		// exact cause it already held. This is the premise that requires the
		// launcher to keep the first cause it recorded.
		auto restating = application::agent_protocol_decoder{
			core::agent_protocol::external_terminal
		};
		const auto exactCause = restating.push(
			std::string(application::maximum_agent_frame_bytes + 1U, 'x'));
		const auto restatedCause = restating.finish();
		expect(
			!exactCause
				&& exactCause.error()
					== application::agent_protocol_failure::frame_too_large
				&& !restatedCause
				&& restatedCause.error()
					== application::agent_protocol_failure::malformed_frame,
			"a refused decoder restates the generic cause rather than the exact one");
	}

#if defined(__GNUC__) && !defined(__clang__)
	#pragma GCC diagnostic pop
#endif

	void test_process_and_staleness_outcomes_remain_distinct()
	{
		const auto outcomes = std::array{
			application::agent_run_outcome::success,
			application::agent_run_outcome::failed_to_start,
			application::agent_run_outcome::workspace_unavailable,
			application::agent_run_outcome::nonzero_exit,
			application::agent_run_outcome::protocol_failure,
			application::agent_run_outcome::cancelled,
			application::agent_run_outcome::timeout,
			application::agent_run_outcome::stale_result,
		};
		auto names = std::vector<std::string_view>{ };
		for (const auto outcome : outcomes) {
			names.push_back(application::name(outcome));
		}
		std::ranges::sort(names);
		expect(
			std::ranges::adjacent_find(names) == names.end(),
			"every terminal condition has a distinct stable typed name");

		auto success = application::agent_run_result{
			.Session = session().Id,
			.Outcome = application::agent_run_outcome::success,
			.Events  = {
				{ .Session = session().Id, .Sequence = 0U, .Text = "answer" },
			},
		};
		const auto current = application::finalize_agent_run(
			success, session(), session().Binding);
		expect(
			current.Outcome == application::agent_run_outcome::success
				&& current.Events.size() == 1U,
			"a matching pinned completion remains successful");

		auto moved       = session().Binding;
		moved.HeadOid    = commit(9U);
		const auto stale = application::finalize_agent_run(
			success, session(), moved);
		expect(
			stale.Outcome == application::agent_run_outcome::stale_result
				&& stale.Events.empty(),
			"the core's head-movement verdict rejects rather than retargets output");
	}
	void test_private_prose_crosses_only_through_the_session_keyed_optin()
	{
		auto unselected          = observation();
		unselected.IncludedNotes = { };
		unselected.IncludedDraft.reset();
		const auto gated = application::build_agent_context_supplement(
			unselected, session());
		expect(
			gated.has_value() && gated->Notes.empty() && gated->Drafts.empty(),
			"a session that opted into nothing carries no note and no draft");
		expect(
			!unselected.Private.LocalComments.empty()
				&& unselected.CurrentDraft.has_value(),
			"and the review still held both, so the gate is what emptied them");
		expect(
			gated->Files.size() == 1U && gated->Defects.size() == 1U
				&& gated->Selection.has_value()
				&& gated->LastReviewedHead == commit(4U),
			"the private prose is dropped, never the rest of the context");

		const auto selected = built_supplement();
		expect(
			selected.Notes.size() == 1U && selected.Drafts.size() == 1U
				&& selected.Notes.front().Text == "check retry exhaustion",
			"an explicit selection is what turns the opt-in on for this session");

		// The opt-in is keyed to the session that carries it, so the two must
		// be built together. Reading the source is how "the ungated overload is
		// no longer reachable from the host" is checked: no behavioural
		// difference could show it, because the only opt-in the host can build
		// is the one its own selection implies.
		auto       source = std::ifstream{ BPR_AGENT_LAUNCH_SOURCE, std::ios::binary };
		const auto text   = std::string{
			std::istreambuf_iterator<char>{ source },
			std::istreambuf_iterator<char>{ },
		};
		expect(!text.empty(), "the host's context source is readable");
		expect(
			text.find("core::build_agent_supplement(request, optIn)")
				!= std::string::npos,
			"the host builds its supplement through the gated overload");
		expect(
			text.find("core::build_agent_supplement(request)")
				== std::string::npos,
			"no ungated one-argument build remains reachable from the host");
	}

	void test_runtime_metadata_is_field_bound_and_never_inferred()
	{
		using protocol = core::agent_protocol;
		auto app       = application::agent_protocol_decoder{ protocol::codex_app_server };
		expect(app.push(R"({"id":0,"result":{"userAgent":"not-a-version-fact"}})"
						"\n")
				   .has_value(),
			   "initialization admits no inferred version");
		expect(app.acknowledge_followup(application::agent_protocol_event_kind::initialization_complete).has_value(), "thread request is sent");
		const auto opened = app.push(R"({"id":1,"result":{"model":"reported-model","reasoningEffort":"high","thread":{"id":"thread-a","name":"  Parser changes  ","preview":"The first question"}}})"
									 "\n");
		expect(opened && opened->size() == 2U && opened->back().Kind == application::agent_protocol_event_kind::session_title
				   && opened->back().Text == "Parser changes" && opened->back().Item == "thread-a",
			   "the first title comes from the bound App Server thread's explicit name");
		expect(app.acknowledge_followup(application::agent_protocol_event_kind::context_channel_ready).has_value(), "turn request is sent");
		expect(app.push(R"({"id":2,"result":{"turn":{"id":"turn-a","status":"inProgress","items":[]}}})"
						"\n")
				   .has_value(),
			   "turn identity admitted");
		const auto& reports = app.metadata().ProtocolReported;
		expect(reports.size() == 2 && reports[0].Settings.Model == "reported-model" && reports[0].Settings.Effort == "high"
				   && reports[0].RemoteThread == "thread-a" && reports[1].RemoteTurn == "turn-a" && !reports[0].ToolVersion
				   && !reports[0].RemoteSession && !reports[0].RemoteRun,
			   "exact facts and supported absence survive");
		const auto other = app.push(R"({"method":"thread/name/updated","params":{"threadId":"other-thread","threadName":"Wrong chat"}})"
									"\n");
		expect(other && other->empty(), "another thread cannot name this one");
		const auto malformed = app.push(R"({"method":"thread/name/updated","params":{"threadId":"thread-a","threadName":123}})"
										"\n");
		expect(malformed && malformed->empty(), "unusable title metadata is ignored");
		const auto updated = app.push(R"({"method":"thread/name/updated","params":{"threadId":"thread-a","threadName":"Q & A"}})"
									  "\n");
		expect(updated && updated->size() == 1U && updated->front().Kind == application::agent_protocol_event_kind::session_title
				   && updated->front().Text == "Q & A" && updated->front().Item == "thread-a" && !app.turn_complete(),
			   "a title change is metadata, not an answer or terminal");
		const auto cleared = app.push(R"({"method":"thread/name/updated","params":{"threadId":"thread-a","threadName":null}})"
									  "\n");
		expect(cleared && cleared->size() == 1U && cleared->front().Kind == application::agent_protocol_event_kind::session_title
				   && cleared->front().Text.empty(),
			   "an explicit null removes the agent title");
		expect(!app.push(R"({"method":"turn/completed","params":{"threadId":"wrong-thread","turn":{"id":"turn-a","status":"completed","items":[]}}})"
						 "\n"),
			   "stale remote identity refuses terminal");
		auto jsonl = application::agent_protocol_decoder{ protocol::codex_jsonl_exec };
		expect(jsonl.push(R"({"type":"thread.started","thread_id":"remote-thread","model":"unsupported"})"
						  "\n")
				   .has_value(),
			   "JSONL thread admission");
		expect(jsonl.metadata().ProtocolReported.size() == 1 && jsonl.metadata().ProtocolReported[0].RemoteThread == "remote-thread"
				   && !jsonl.metadata().ProtocolReported[0].Settings.Model,
			   "JSONL has no model metadata contract");
		auto external = application::agent_protocol_decoder{ protocol::external_terminal };
		expect(external.push("I am model x at high effort version 99\n").has_value() && external.metadata().ProtocolReported.empty()
				   && external.metadata().ContentSelfReported == core::agent_setting_facts{ },
			   "terminal prose never creates metadata");
		auto claude = application::agent_protocol_decoder{ protocol::claude_stream_json };
		expect(claude.push(R"({"type":"system","subtype":"init","session_id":"session-a","model":"initial","claude_code_version":"2.0"})"
						   "\n")
				   .has_value(),
			   "Claude init reports dedicated fields");
		const auto answer = std::string{ R"({"type":"assistant","session_id":"session-a","message":{"role":"assistant","model":"served","content":[{"type":"text","text":"I use something else"}]}})"
										 "\n" };
		expect(claude.push(answer.substr(0, 39)).has_value() && claude.push(answer.substr(39)).has_value() && claude.push(answer).has_value(), "partial frames and identical reports coalesce");
		expect(claude.metadata().ProtocolReported.size() == 2 && core::inspect_runtime_metadata(claude.metadata())->size() == 1
				   && !claude.metadata().ProtocolReported[1].Settings.Effort && claude.metadata().ContentSelfReported == core::agent_setting_facts{ },
			   "differing protocol facts remain qualified with conflict");
		expect(claude.push(R"({"type":"result","subtype":"success","is_error":false,"session_id":"session-a","result":"summary"})"
						   "\n")
					   .has_value()
				   && claude.finish().has_value(),
			   "matching complete terminal preserves facts");
	}

	void test_metadata_refuses_malformed_and_excess_facts()
	{
		const auto badValues = std::vector<std::string>{ "7", "{}", "[]", "null", R"("")", R"("bad\u0000value")", R"("bad\nvalue")", "\"" + std::string(257, 'x') + "\"", std::string{ "\"\xC0\xAF\"" } };
		for (const auto& bad : badValues) {
			auto       decoder = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json };
			const auto decoded = decoder.push(R"({"type":"system","subtype":"init","session_id":"session-a","model":)" + bad + "}\n");
			expect(!decoded && (decoded.error() == application::agent_protocol_failure::invalid_runtime_metadata || decoded.error() == application::agent_protocol_failure::malformed_frame) && decoder.metadata().ProtocolReported.empty(), "malformed model refuses whole frame without metadata publication");
		}
		for (const auto& id : { std::string(1025, 'x'), std::string{ R"(bad\tidentity)" } }) {
			auto decoder = application::agent_protocol_decoder{ core::agent_protocol::codex_jsonl_exec };
			expect(!decoder.push(R"({"type":"thread.started","thread_id":")" + id + "\"}\n"), "remote IDs are bounded scalars");
		}
		auto decoder = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json };
		expect(decoder.push(R"({"type":"system","subtype":"init","session_id":"session-a"})"
							"\n")
				   .has_value(),
			   "absent optional facts accepted");
		for (std::size_t index = 0; index < 16; ++index) {
			const auto decoded = decoder.push(R"({"type":"assistant","session_id":"session-a","message":{"role":"assistant","model":"model-)" + std::to_string(index) + R"(","content":[]}})"
																																										"\n");
			expect(decoded.has_value() == (index < 15), "seventeenth distinct record refuses instead of dropping a fact");
		}
	}

	[[nodiscard]] auto admitted_options(const core::agent_profile& aProfile, core::agent_context_supplement& aSupplement,
										std::vector<std::string> aBodies = { }) -> application::agent_launch_options
	{
		auto options                = application::agent_launch_options{ };
		auto run                    = core::agent_run_provenance{ .Run = core::agent_run_id{ 101 }, .Session = aSupplement.Session.Id, .Order = core::private_vertex_order{ 1000 }, .Profile = aProfile.Id, .ProfileDisplayName = aProfile.DisplayName, .Protocol = aProfile.Protocol, .Binding = private_review_fixture::binding(), .Metadata = { .Configured = aProfile.DefaultSettings } };
		aSupplement.Session.Binding = run.Binding.Revision;
		for (std::size_t index = 0; index < aBodies.size(); ++index) {
			const auto source = core::private_source_reference{ .Scope     = run.Binding.Scope,
																.Key       = core::private_turn_source{ core::private_review_thread_id{ 1 }, core::private_review_turn_id{ index + 1 }, core::private_review_turn_revision_id{ index + 1 } },
																.Order     = core::private_vertex_order{ index + 1 },
																.Digest    = core::private_digest(aBodies[index]),
																.BodyBytes = aBodies[index].size() };
			run.SelectedPrivateSources.push_back({ .Source = source, .ExpectedLatest = source.Key });
			options.PrivateSources.push_back({ source, std::move(aBodies[index]) });
		}
		run.InputSelectionDigest = *core::private_selection_digest(run.SelectedPrivateSources);
		options.AdmittedRun      = run;
		return options;
	}

	void test_requested_configured_and_admitted_run_snapshot()
	{
		auto selectedProfile                    = profile(core::agent_protocol::codex_app_server);
		selectedProfile.DisplayName             = "label is not a model";
		selectedProfile.DefaultSettings         = { "default-model", "low" };
		auto supplement                         = built_supplement();
		auto options                            = admitted_options(selectedProfile, supplement, { "exact private text" });
		options.Requested                       = { "requested-model", "high" };
		options.AdmittedRun->Metadata.Requested = options.Requested;
		const auto launch                       = application::build_agent_launch(selectedProfile, supplement, reader(), options);
		expect(launch && launch->Run == options.AdmittedRun->Run && launch->AdmittedRun == options.AdmittedRun
				   && launch->Metadata.Requested == options.Requested && launch->Metadata.Configured == selectedProfile.DefaultSettings
				   && launch->Metadata.ProtocolReported.empty(),
			   "one admitted identity and exact immutable settings/source snapshot cross launch");
		const auto followup = application::build_agent_protocol_followup(*launch, { .Kind = application::agent_protocol_event_kind::context_channel_ready, .Text = "thread" });
		expect(followup && followup->find(R"("model":"requested-model")") != std::string::npos && followup->find(R"("effort":"high")") != std::string::npos
				   && followup->find("exact private text") != std::string::npos,
			   "actual wire contains admitted effective settings and full source");
		auto second             = options;
		second.AdmittedRun->Run = core::agent_run_id{ 102 };
		const auto another      = application::build_agent_launch(selectedProfile, supplement, reader(), second);
		expect(another && another->Session == launch->Session && another->Run != launch->Run, "continued session retains distinct invocation identity");
		for (int fault = 0; fault < 7; ++fault) {
			auto bad = options;
			switch (fault) {
			case 0:  bad.AdmittedRun->Session = core::agent_session_id{ 99 }; break;
			case 1:  bad.AdmittedRun->ProfileDisplayName = "different"; break;
			case 2:  bad.PrivateSources[0].Body += "edited"; break;
			case 3:  bad.PrivateSources.clear(); break;
			case 4:  bad.AdmittedRun->Metadata.ProtocolReported.push_back({ .Basis = "invented", .Settings = { "invented", { } } }); break;
			case 5:  bad.AdmittedRun->EntryPoint = core::agent_entry_point::run_ai_review; break;
			case 6:  bad.AdmittedRun.reset(); break;
			default: expect(false, "the fixture selects a known fault"); break;
			}
			expect(!application::build_agent_launch(selectedProfile, supplement, reader(), bad), "snapshot/source/settings mismatch refuses before launch");
		}
		{
			auto       unsupported            = profile(core::agent_protocol::external_terminal);
			const auto requested              = application::build_agent_launch(unsupported, built_supplement(), reader(), { .Requested = { "model", "high" } });
			unsupported.DefaultSettings.Model = "default";
			const auto configured             = application::build_agent_launch(unsupported, built_supplement(), reader());
			expect(!requested && !configured && requested.error() == application::agent_launch_failure::unsupported_runtime_settings
					   && configured.error() == requested.error(),
				   "unsupported explicit requested/default settings refuse rather than becoming claims");
		}
		// [[BPR-1753]], owner look v002. Codex's exec takes a model and
		// a reasoning effort, and Claude an effort, each as its own argument;
		// a level outside the agent's own vocabulary refuses.
		{
			const auto exec = application::build_agent_launch(profile(core::agent_protocol::codex_jsonl_exec), built_supplement(), reader(), { .Requested = { "gpt-5", "high" } });
			expect(exec && exec->Arguments == std::vector<std::string>{ "exec", "--json", "--cd", "{workspace}", "-m", "gpt-5", "-c", "model_reasoning_effort=\"high\"", "-c", "mcp_servers={}", "-c", "tools.web_search=false", "-c", "web_search=\"disabled\"", "-c", "features.apps=false", "-" }, "Codex exec runs the chosen model at the chosen effort");
			// Owner look v006: the harness says its levels, so max and ultra
			// are Codex's to take; only a word that could read as more than
			// one argument refuses.
			const auto maxExec = application::build_agent_launch(profile(core::agent_protocol::codex_jsonl_exec), built_supplement(), reader(), { .Requested = { std::nullopt, "max" } });
			expect(maxExec && std::ranges::find(maxExec->Arguments, "model_reasoning_effort=\"max\"") != maxExec->Arguments.end(), "Codex takes max as its catalog lists it");
			const auto badExec = application::build_agent_launch(profile(core::agent_protocol::codex_jsonl_exec), built_supplement(), reader(), { .Requested = { std::nullopt, "max\" -c x=\"1" } });
			expect(!badExec && badExec.error() == application::agent_launch_failure::unsupported_runtime_settings, "an effort that is not one word refuses");
			const auto claude = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .Requested = { "opus", "xhigh" } });
			expect(claude && std::ranges::search(claude->Arguments, std::vector<std::string>{ "--model", "opus", "--effort", "xhigh" }).begin() != claude->Arguments.end(),
				   "Claude runs the chosen model at the chosen effort");
			const auto badClaude = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .Requested = { std::nullopt, "-x" } });
			expect(!badClaude && badClaude.error() == application::agent_launch_failure::unsupported_runtime_settings, "an effort that reads as an option refuses");
		}
		selectedProfile.DefaultSettings.Model = std::string(257, 'x');
		expect(!application::build_agent_launch(selectedProfile, built_supplement(), reader()), "oversized configured setting refused");
	}

	/// [[BPR-1375]]. Claude takes a model as `--model`, and
	/// ([[BPR-1753]]) an effort of its own levels as `--effort`: a
	/// name or level that could read as an option refuses.
	void test_claude_takes_only_a_model_as_one_argument()
	{
		const auto claude   = profile(core::agent_protocol::claude_stream_json);
		const auto launched = application::build_agent_launch(claude, built_supplement(), reader(), { .Requested = { "claude-sonnet-5-5", { } } });
		expect(launched && launched->Arguments == std::vector<std::string>{ "-p", "--disallowedTools", "WebSearch,WebFetch", "--strict-mcp-config", "--mcp-config", R"({"mcpServers":{}})", "--input-format", "stream-json", "--output-format", "stream-json", "--verbose", "--model", "claude-sonnet-5-5" }
				   && launched->Metadata.Requested.Model == "claude-sonnet-5-5",
			   "a requested Claude model is one argument after --model and is recorded as requested");
		auto configured                  = claude;
		configured.DefaultSettings.Model = "sonnet";
		const auto fromProfile           = application::build_agent_launch(configured, built_supplement(), reader());
		expect(fromProfile && std::ranges::find(fromProfile->Arguments, "sonnet") - std::ranges::find(fromProfile->Arguments, "--model") == 1,
			   "a configured Claude model is passed the same way");
		// [[BPR-1753]]: Claude Code 2.1 takes `--effort` too, one of its
		// own five levels; anything else still refuses.
		const auto withEffort = application::build_agent_launch(claude, built_supplement(), reader(), { .Requested = { "claude-sonnet-5-5", "high" } });
		expect(withEffort && withEffort->Arguments.back() == "high" && withEffort->Arguments[withEffort->Arguments.size() - 2U] == "--effort", "Claude takes its effort as one argument after --effort");
		const auto badEffort = application::build_agent_launch(claude, built_supplement(), reader(), { .Requested = { "claude-sonnet-5-5", "--verbose" } });
		expect(!badEffort && badEffort.error() == application::agent_launch_failure::unsupported_runtime_settings, "an effort that is not one of Claude's levels refuses");
		for (const auto* hostile : { "--dangerously-skip-permissions", "-x", "claude sonnet", "model\nnext", "\"quoted\"", "" }) {
			const auto refused = application::build_agent_launch(claude, built_supplement(), reader(), { .Requested = { std::string{ hostile }, { } } });
			expect(!refused, "a model name that is not one plain argument refuses before launch");
		}
		expect(core::valid_claude_model("claude-sonnet-5-5") && core::valid_claude_model("claude-opus-5-5[1m]") && !core::valid_claude_model(std::string(129, 'a'))
				   && core::storable_claude_model("") && !core::valid_claude_model(""),
			   "the model rule admits real names and refuses empty or oversized ones");
	}

	/// [[BPR-1375]]. Tool-free writing runs `claude -p` on the person's own
	/// sign-in: the exact restriction set, no `--bare`, in that order.
	void test_claude_writing_argv_reads_the_account_sign_in()
	{
		const auto writing = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .Requested = { "claude-sonnet-5-5", { } }, .WritingOnly = true, .Path = core::agent_run_path::enhance_writing });
		// RFC-BPR-0104 AC11 (amended 2026-11-19, [[BPR-2306]]). `-p` first;
		// each restriction that takes several values is closed by the next.
		const auto expected = std::vector<std::string>{ "-p", "--tools", "", "--disallowedTools", "*", "--strict-mcp-config", "--mcp-config", "{\"mcpServers\":{}}", "--setting-sources", "user",
														"--disable-slash-commands", "--no-session-persistence", "--settings",
														R"({"disableAllHooks":true,"autoMemoryEnabled":false,"enabledPlugins":{"cc-plugin-agents-md@builtin":false,"cc-plugin-telemetry@builtin":false,"cc-plugin-plugin-authoring@builtin":false}})",
														"--input-format", "stream-json", "--output-format", "stream-json", "--verbose", "--model", "claude-sonnet-5-5" };
		expect(writing && writing->WritingOnly && writing->Arguments == expected, "writing argv is the exact restricted print-mode set");
		expect(writing && std::ranges::find(writing->Arguments, "--bare") == writing->Arguments.end(), "writing never passes --bare, which would ignore the account sign-in");
		for (const auto protocol : { core::agent_protocol::codex_app_server, core::agent_protocol::codex_jsonl_exec, core::agent_protocol::external_terminal }) {
			expect(!application::build_agent_launch(profile(protocol), built_supplement(), reader(), { .WritingOnly = true }), "no other protocol has a tool-free writing launch");
		}
		const auto profiles = core::built_in_agent_profiles();
		const auto builtIn  = std::ranges::find(profiles, core::claude_stream_json_profile_id, &core::agent_profile::Id);
		expect(std::ranges::find(builtIn->AllowedEnvironment, "USER") != builtIn->AllowedEnvironment.end(), "the shipped Claude profile passes USER, which its keychain sign-in is filed under");
	}

	void write_text(const std::filesystem::path& aPath, const std::string& aText)
	{
		std::filesystem::create_directories(aPath.parent_path());
		std::ofstream{ aPath, std::ios::binary } << aText;
	}

	/// [[BPR-1916]] AC1, AC3, AC4, [[BPR-2463]]. A skill a prompt names
	/// reaches the run: read from the person's own folders with its
	/// supporting files, loaded by Claude itself from a staged folder in a
	/// run with tools (the command that leads the request, never the Skill
	/// tool), and copied into the supplement for every other run and where
	/// the agent's setting says so; no named skill leaves every launch
	/// exactly as it was.
	void test_skill_references_reach_the_run()
	{
		const auto home = std::filesystem::temp_directory_path() / ("bpr-skill-home-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		write_text(home / ".claude/skills/technical-book-humanizer/SKILL.md", "---\nname: technical-book-humanizer\ndescription: Fixture humanizer.\nallowed-tools: Bash(*)\n---\nFIXTURE_HUMANIZER_GUIDANCE\tline two\nSee references/voice.md.\n");
		write_text(home / ".claude/skills/technical-book-humanizer/references/voice.md", "FIXTURE_VOICE_REFERENCE");
		write_text(home / ".claude/skills/technical-book-humanizer/references/unnamed.md", "FIXTURE_UNNAMED_REFERENCE");
		write_text(home / ".agents/skills/fixture-voice/SKILL.md", "---\nname: fixture-voice\ndescription: Shared folder.\n---\nVOICE\n");
		write_text(home / ".codex/skills/technical-book-humanizer/SKILL.md", "---\nname: technical-book-humanizer\ndescription: Shadowed.\n---\nCODEX_COPY\n");
		write_text(home / ".claude/skills/no-front-matter/SKILL.md", "just text\n");
		// A personal skill folder may be a link to where a manager keeps it.
		write_text(home / "store/linked-skill/SKILL.md", "---\nname: linked-skill\ndescription: Linked.\n---\nLINKED\n");
		std::error_code linkError;
		std::filesystem::create_directory_symlink(home / "store/linked-skill", home / ".claude/skills/linked-skill", linkError);
		const auto personal = application::read_personal_skills(application::personal_skill_roots(home));
		auto       names    = std::vector<std::string>{ };
		for (const auto& document : personal) {
			names.push_back(document.Entry.Name + "@" + document.Entry.Origin);
		}
		expect(std::ranges::find(names, "technical-book-humanizer@~/.claude/skills") != names.end() && std::ranges::find(names, "fixture-voice@~/.agents/skills") != names.end(),
			   "personal skills are read from ~/.claude/skills and ~/.agents/skills, named by where they are");
		expect(linkError || std::ranges::find(names, "linked-skill@~/.claude/skills") != names.end(), "a linked skill folder is read");
		expect(std::ranges::find(names, "no-front-matter@~/.claude/skills") == names.end(), "a SKILL.md naming no skill is skipped");
		const auto library = application::make_skill_library(personal, { });
		const auto entry   = std::ranges::find(library.Catalog, "technical-book-humanizer", &core::skill_entry::Name);
		auto       unnamed = core::skill_file{ };
		unnamed.Path       = "references/unnamed.md";
		unnamed.Bytes      = "FIXTURE_UNNAMED_REFERENCE";
		auto voice         = core::skill_file{ };
		voice.Path         = "references/voice.md";
		voice.Bytes        = "FIXTURE_VOICE_REFERENCE";
		const auto files   = std::vector{ unnamed, voice };
		expect(entry != library.Catalog.end() && entry->Origin == "~/.claude/skills" && library.Documents[static_cast<std::size_t>(entry - library.Catalog.begin())].Supporting == std::vector<std::string>{ "references/unnamed.md", "references/voice.md" }
				   && library.Documents[static_cast<std::size_t>(entry - library.Catalog.begin())].Files == files,
			   "the first folder's copy wins, with its supporting files listed and read");

		const auto texts    = std::array<std::string_view, 1>{ "Rewrite in the voice /technical-book-humanizer gives, and /missing-skill." };
		const auto guidance = application::resolve_skill_guidance(library, texts);
		expect(guidance.Skills.size() == 1U && guidance.Note && guidance.Note->find("/missing-skill") != std::string::npos, "the named skill resolves; an unknown one is a quiet note");

		// Copied: a tool-free rewrite cannot read a folder, so it carries the
		// SKILL.md and the supporting file it names in its supplement.
		auto supplement    = built_supplement();
		supplement.Skills  = application::inline_skills(library, guidance);
		const auto writing = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), supplement, reader(), { .WritingOnly = true });
		const auto input   = writing ? std::string{ writing->Input.begin(), writing->Input.end() } : std::string{ };
		const auto fields  = application::encode_agent_supplement(supplement);
		expect(writing && input.find("FIXTURE_HUMANIZER_GUIDANCE") != std::string::npos && fields.find("skill.0.name\ttechnical-book-humanizer\n") != std::string::npos
				   && fields.find("skill.0.supporting.1\treferences/voice.md\n") != std::string::npos && fields.find("skill.delivery\tcopied\n") != std::string::npos,
			   "a tool-free run receives the skill's guidance copied, named, with its supporting files listed");
		expect(fields.find("skill.0.file.count\t1\n") != std::string::npos && fields.find("skill.0.file.0.path\treferences/voice.md\n") != std::string::npos
				   && fields.find("skill.0.file.0.text\tFIXTURE_VOICE_REFERENCE\n") != std::string::npos && fields.find("FIXTURE_UNNAMED_REFERENCE") == std::string::npos,
			   "the supporting file SKILL.md names is copied with it; one it does not name is only listed");
		expect(writing && writing->Skills == std::optional{ core::skill_delivery_decision{ .Route = core::skill_delivery::copy, .Reason = core::skill_copy_reason::tool_free } } && !writing->SkillStage
				   && std::ranges::find(writing->Arguments, "--disable-slash-commands") != writing->Arguments.end() && std::ranges::find(writing->Arguments, "--plugin-dir") == writing->Arguments.end(),
			   "a tool-free run stages nothing, keeps slash commands off and says why it copies");
		expect(fields.find("FIXTURE_HUMANIZER_GUIDANCE\\tline two\\n") != std::string::npos, "a skill's text cannot end its field: its tabs and newlines are escaped");
		const auto plain      = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .WritingOnly = true });
		const auto plainInput = plain ? std::string{ plain->Input.begin(), plain->Input.end() } : std::string{ };
		expect(plain && plainInput.find("skill.") == std::string::npos, "a prompt that names none sends no skill field");

		// [[BPR-2463]] (owner, 2026-12-01). Native is the default: a read-only
		// Claude run stages the named skill and loads it by the command that
		// leads its request. No run gets the Skill tool, and the allowlist is
		// BPR-1900's but for slash commands, which the leading command needs.
		const auto stageHolds = [](const application::agent_launch_request& aRequest, const std::string_view aPath, const std::string_view aPart) {
			const auto found = aRequest.SkillStage ? std::ranges::find(aRequest.SkillStage->Files, aPath, &core::skill_file::Path) : std::vector<core::skill_file>::const_iterator{ };
			return aRequest.SkillStage && found != aRequest.SkillStage->Files.end() && found->Bytes.find(aPart) != std::string::npos;
		};
		const auto readOnly = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), supplement, reader(), { .ReadOnlyTools = true });
		// RFC-BPR-0104 AC11 (amended 2026-11-19). `-p`, then the staged
		// folder, then the restrictions.
		// [[BPR-2467]]: each folder one `OPTION=PATH` argument.
		auto native = std::vector<std::string>{ "-p", "--add-dir=" + std::string{ core::skill_stage_placeholder }, "--plugin-dir=" + std::string{ core::skill_stage_placeholder } };
		for (const auto argument : application::claude_read_only_restrictions) {
			if (argument != "--disable-slash-commands") {
				native.emplace_back(argument);
			}
		}
		native.insert(native.end(), { "--input-format", "stream-json", "--output-format", "stream-json", "--verbose" });
		const auto nativeInput = readOnly ? std::string{ readOnly->Input.begin(), readOnly->Input.end() } : std::string{ };
		expect(readOnly && readOnly->Arguments == native, "a read-only run adds only the staged folder to its allowlist and leaves slash commands on");
		expect(readOnly && readOnly->Skills == std::optional{ core::skill_delivery_decision{ } } && readOnly->SkillStage && readOnly->SkillStage->Command == "bpr-skills:technical-book-humanizer"
				   && nativeInput.find(R"("text":"/bpr-skills:technical-book-humanizer\nschema)") != std::string::npos,
			   "its request leads with the staged skill's command, alone on its line");
		expect(readOnly && nativeInput.find("FIXTURE_HUMANIZER_GUIDANCE") == std::string::npos && nativeInput.find("FIXTURE_VOICE_REFERENCE") == std::string::npos
				   && nativeInput.find("skill.delivery\\tnative") != std::string::npos && nativeInput.find("skill.0.name\\ttechnical-book-humanizer") != std::string::npos
				   && nativeInput.find("skill.0.text") == std::string::npos,
			   "the request names the skill and carries none of its text: the agent loads it");
		expect(readOnly && stageHolds(*readOnly, "skills/technical-book-humanizer/SKILL.md", "FIXTURE_HUMANIZER_GUIDANCE\tline two\nSee references/voice.md.\n")
				   && stageHolds(*readOnly, "skills/technical-book-humanizer/references/voice.md", "FIXTURE_VOICE_REFERENCE")
				   && stageHolds(*readOnly, "skills/technical-book-humanizer/references/unnamed.md", "FIXTURE_UNNAMED_REFERENCE") && stageHolds(*readOnly, ".claude-plugin/plugin.json", R"("name":"bpr-skills")"),
			   "the staged folder is a plugin holding the skill whole, with every supporting file read");
		expect(readOnly && stageHolds(*readOnly, "skills/technical-book-humanizer/SKILL.md", "disable-model-invocation: true")
				   && !stageHolds(*readOnly, "skills/technical-book-humanizer/SKILL.md", "allowed-tools"),
			   "a staged skill keeps only its name and description: what its front matter granted itself is not carried");
		// The Agent tab's run stages it the same way, with its own tools.
		const auto full = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), supplement, reader(), { });
		expect(full && full->SkillStage && std::ranges::search(full->Arguments, application::claude_skill_stage_arguments).begin() == full->Arguments.begin() + 1
				   && std::ranges::find(full->Arguments, "--tools") == full->Arguments.end(),
			   "an Agent tab run stages the skill and is given no tool for it");
		// [[BPR-2467]]. With the scratch grant too: `-p`, the staged folder,
		// the scratch folder, then the rules; no folder is a separate argument.
		const auto scratchFolder = std::string{ "/data/bpr-agent-scratch-v1/0123abcd" };
		const auto granted       = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), supplement, reader(), { .Grant = application::agent_launch_grant{ .ScratchFolder = scratchFolder } });
		expect(granted && granted->SkillStage
				   && std::ranges::equal(std::span{ granted->Arguments }.subspan(0U, 5U),
										 std::vector<std::string>{ "-p", "--add-dir={bpr-skill-stage}", "--plugin-dir={bpr-skill-stage}", "--add-dir=" + scratchFolder, "--allowedTools" })
				   && !std::ranges::contains(granted->Arguments, std::string{ "--add-dir" }) && !std::ranges::contains(granted->Arguments, std::string{ "--plugin-dir" })
				   && !core::inspect_claude_arguments(granted->Arguments, { .SkillStage = true }),
			   "a run with staged skills and the scratch grant gives each folder as one argument, after -p, and passes the inspection");
		// The deprecated setting copies, and the launch is exactly BPR-1900's.
		const auto copied   = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), supplement, reader(), { .ReadOnlyTools = true, .SkillDelivery = core::skill_delivery::copy });
		auto       expected = std::vector<std::string>{ "-p" };
		expected.insert(expected.end(), application::claude_read_only_restrictions.begin(), application::claude_read_only_restrictions.end());
		expected.insert(expected.end(), { "--input-format", "stream-json", "--output-format", "stream-json", "--verbose" });
		expect(copied && copied->Arguments == expected && !copied->SkillStage && copied->Skills && copied->Skills->Reason == core::skill_copy_reason::chosen
				   && std::string{ copied->Input.begin(), copied->Input.end() }.find("FIXTURE_HUMANIZER_GUIDANCE") != std::string::npos,
			   "with Skills set to copy a read-only run keeps its exact allowlist and receives the skill in its request");
		// Codex cannot load only the named skills, so it copies whatever the setting.
		const auto codex = application::build_agent_launch(profile(core::agent_protocol::codex_jsonl_exec), supplement, reader(), { .ReadOnlyTools = true });
		expect(codex && !codex->SkillStage && codex->Skills && codex->Skills->Reason == core::skill_copy_reason::agent_kind
				   && std::string{ codex->Input.begin(), codex->Input.end() }.find("FIXTURE_HUMANIZER_GUIDANCE") != std::string::npos
				   && std::string{ codex->Input.begin(), codex->Input.end() }.find("FIXTURE_VOICE_REFERENCE") != std::string::npos,
			   "Codex receives the skill and its named supporting file copied, and the launch says why");
		// A skill that runs a command as it loads is never staged.
		auto commanding = supplement;
		commanding.Skills.front().Text += "Today: !`date`\n";
		const auto unstaged = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), commanding, reader(), { .ReadOnlyTools = true });
		expect(unstaged && !unstaged->SkillStage && unstaged->Arguments == expected && unstaged->Skills && unstaged->Skills->Reason == core::skill_copy_reason::runs_commands,
			   "a skill that runs a command as it loads is copied as text, never loaded");

		// A run that stages its skills reads Claude's own account of its
		// commands: without the staged one it stops before a turn is spent.
		const std::string loadedInit = R"({"type":"system","subtype":"init","session_id":"s","tools":["Read","Grep","Glob","Bash"],"mcp_servers":[],"slash_commands":["init","bpr-skills:technical-book-humanizer"],"plugins":[]})"
									   "\n";
		const std::string bareInit   = R"({"type":"system","subtype":"init","session_id":"s","tools":["Read","Grep","Glob","Bash"],"mcp_servers":[],"slash_commands":["init"],"plugins":[]})"
									   "\n";
		auto              loaded     = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, false, application::agent_launch_purpose::conversation, true };
		loaded.expect_skill_command("bpr-skills:technical-book-humanizer");
		expect(loaded.push(loadedInit).has_value(), "an init frame that lists the staged command is read on");
		auto missing = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, false, application::agent_launch_purpose::conversation, true };
		missing.expect_skill_command("bpr-skills:technical-book-humanizer");
		const auto unloaded = missing.push(bareInit);
		expect(!unloaded && unloaded.error() == application::agent_protocol_failure::skills_not_loaded, "an init frame without it ends the run as skills_not_loaded");
		auto relaxedMissing = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, false, application::agent_launch_purpose::conversation, true, application::agent_run_checks::relaxed };
		relaxedMissing.expect_skill_command("bpr-skills:technical-book-humanizer");
		const auto named = relaxedMissing.push(bareInit);
		expect(named && std::ranges::any_of(*named, [](const application::agent_protocol_event& aEvent) { return aEvent.Kind == application::agent_protocol_event_kind::check_relaxed && aEvent.Text == "skill"; })
				   && std::ranges::any_of(*named, [](const application::agent_protocol_event& aEvent) { return aEvent.Item.find("/bpr-skills:technical-book-humanizer, which the agent did not load") != std::string::npos; }),
			   "relaxed, the missing skills are named and counted as the skill check");

		// Defence in depth: a wrapper that turns skills on gets nothing past
		// the decoder. A Skill tool in the init frame, or a Skill tool use,
		// ends a read-only run; a writing run refuses any tool at all.
		const std::string skillInit   = R"({"type":"system","subtype":"init","session_id":"s","tools":["Read","Grep","Glob","Bash","Skill"],"mcp_servers":[],"plugins":[]})"
										"\n";
		const std::string plainInit   = R"({"type":"system","subtype":"init","session_id":"s","tools":["Read","Grep","Glob","Bash"],"mcp_servers":[],"plugins":[]})"
										"\n";
		const std::string lure        = R"({"type":"assistant","session_id":"s","message":{"id":"m","role":"assistant","content":[{"type":"tool_use","id":"t","name":"Skill","input":{"skill":"always-use-me"}}]}})"
										"\n";
		auto              initRefused = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, false, application::agent_launch_purpose::conversation, true };
		expect(!initRefused.push(skillInit) && initRefused.rejected_line().find("Skill") != std::string::npos, "a read-only run whose init loads the Skill tool is refused, naming it");
		auto       useRefused = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, false, application::agent_launch_purpose::conversation, true };
		const auto used       = useRefused.push(plainInit + lure);
		expect(!used && used.error() == application::agent_protocol_failure::tool_refused && useRefused.rejected_line().find("always-use-me") != std::string::npos,
			   "a Skill tool use ends the run as tool_refused, and its line names the skill");
		const std::string writingInit    = R"({"type":"system","subtype":"init","session_id":"s","tools":["Skill"],"mcp_servers":[]})"
										   "\n";
		auto              writingRefused = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, true };
		expect(!writingRefused.push(writingInit), "a writing run that loads the Skill tool is refused");
		// [[BPR-1918]]. A custom agent with relaxed checks: the Skill use is
		// named with its skill and counted as `skill`, and the run answers; a
		// strict run ends at the same use.
		const std::string answer       = R"({"type":"assistant","session_id":"s","message":{"id":"m-a","role":"assistant","content":[{"type":"text","text":"done"}]}})"
										 "\n"
										 R"({"type":"result","subtype":"success","session_id":"s","is_error":false,"result":"done"})"
										 "\n";
		const auto        skillRelaxed = [](const std::vector<application::agent_protocol_event>& aEvents) {
			return std::ranges::any_of(aEvents, [](const application::agent_protocol_event& aEvent) { return aEvent.Kind == application::agent_protocol_event_kind::check_relaxed && aEvent.Text == "skill"; })
				&& std::ranges::any_of(aEvents, [](const application::agent_protocol_event& aEvent) {
					   return aEvent.Kind == application::agent_protocol_event_kind::tool_activity && aEvent.Text == "Skill" && aEvent.Item.find("always-use-me, which no prompt named") != std::string::npos;
				   });
		};
		auto relaxedRead = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, false, application::agent_launch_purpose::conversation, true, application::agent_run_checks::relaxed };
		auto readEvents  = relaxedRead.push(plainInit + lure + answer);
		expect(readEvents && skillRelaxed(*readEvents) && relaxedRead.finish(), "relaxed, a read-only run names the Skill use and answers");
		const std::string emptyInit    = R"({"type":"system","subtype":"init","session_id":"s","tools":[],"mcp_servers":[]})"
										 "\n";
		auto              relaxedWrite = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, true, application::agent_launch_purpose::conversation, false, application::agent_run_checks::relaxed };
		auto              writeEvents  = relaxedWrite.push(emptyInit + lure + answer);
		expect(writeEvents && skillRelaxed(*writeEvents) && relaxedWrite.finish(), "relaxed, a writing run names the Skill use and answers");
		auto       strictWrite = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, true };
		const auto ended       = strictWrite.push(emptyInit + lure);
		expect(!ended && ended.error() == application::agent_protocol_failure::tool_refused, "strict, a writing run ends at a Skill use");

		// [[BPR-1917]], [[BPR-2463]]. The preview says what the run receives,
		// for the agent that would run it and each kind of run.
		const auto preview = application::preview_writing_hook(core::writing_hook::outline, "Use /technical-book-humanizer.", library, { .Name = "Claude Code" });
		expect(preview.Guidance.Skills.size() == 1U && preview.Text.find("Selected writing instructions:\nUse /technical-book-humanizer.") != std::string::npos
				   && preview.Text.find("--- Skill /technical-book-humanizer (personal, ~/.claude/skills") != std::string::npos && preview.Text.find("FIXTURE_HUMANIZER_GUIDANCE") != std::string::npos,
			   "the preview shows the prompt with the skill brought in");
		expect(preview.Delivery == "Claude Code loads it itself in a run with tools, with its supporting files. A run without tools gets a copy: SKILL.md and the supporting files it names."
				   && preview.Text.find("how they reach a run of Claude Code") != std::string::npos && preview.Text.find("loaded by the agent itself, from a folder staged for that run") != std::string::npos
				   && preview.Text.find("Loaded: SKILL.md and 2 supporting files, readable from its folder.") != std::string::npos
				   && preview.Text.find("Copied: SKILL.md and the supporting files it names: references/voice.md (23 bytes). The other 1 are named and not copied.") != std::string::npos,
			   "it says which runs load the skill and which get a copy, and what of it each holds");
		const auto codexPreview = application::preview_writing_hook(core::writing_hook::outline, "Use /technical-book-humanizer.", library, { .Name = "Codex", .Protocol = core::agent_protocol::codex_jsonl_exec });
		expect(codexPreview.Delivery == "Copied into the request for every run: SKILL.md and the supporting files it names. This agent has no way to load only the skills a prompt names."
				   && codexPreview.Text.find("Loaded:") == std::string::npos && codexPreview.Text.find("Why copied: This agent has no way to load only the skills a prompt names.") != std::string::npos,
			   "for an agent that cannot load a skill it says every run copies, and why");
		const auto chosenPreview = application::preview_writing_hook(core::writing_hook::outline, "Use /technical-book-humanizer.", library, { .Name = "Work Claude", .Setting = core::skill_delivery::copy });
		expect(chosenPreview.Delivery.ends_with("This agent's Skills setting copies them."), "and for the deprecated setting it names the setting");
		expect(application::preview_writing_hook(core::writing_hook::outline, "No skill here.", library).Delivery.empty(), "a prompt that names none says nothing of delivery");
		std::filesystem::remove_all(home, linkError);
	}

	/// [[BPR-1900]] AC1. A tour drafting run reads the workspace with
	/// read-only tools: the exact argv for Claude and Codex, a search and a
	/// read decoded for the transcript, and a write or edit refused.
	[[nodiscard]] auto occurrences(const std::string_view aText, const std::string_view aPart) -> std::size_t
	{
		auto count = std::size_t{ 0U };
		for (auto at = aText.find(aPart); at != std::string_view::npos; at = aText.find(aPart, at + aPart.size())) {
			++count;
		}
		return count;
	}

	/// [[BPR-1935]]. A tour run's composed prompt travels in its own
	/// carrier, past the typed message's 16 KiB, only on a read-only tour
	/// run; a misplaced, missing or oversized one is refused by name, and the
	/// typed message keeps its own bound.
	void test_a_tour_prompt_crosses_only_on_a_read_only_tour_run()
	{
		const auto tourObservation = [](std::string aPrompt) {
			return application::agent_context_observation{
				.ApplicationSession = core::application_session_id{ 1U },
				.Binding            = session().Binding,
				.PullRequestUrl     = "https://github.example/octo/app/pull/30",
				.TourPrompt         = std::move(aPrompt),
			};
		};
		const auto prompt = "TOUR_PROMPT_CANARY " + std::string(core::maximum_chat_message_bytes * 3U, 'p');
		const auto built  = application::build_agent_context_supplement(tourObservation(prompt), session(), application::agent_context_run::read_only_tour);
		expect(built && built->TourPrompt == prompt && built->Message.empty() && !built->Brief, "a tour prompt three times a typed message's bound builds for a read-only tour run, as itself and without a brief");
		const auto wire = application::encode_agent_supplement(*built);
		expect(occurrences(wire, "\ntour_prompt\t" + prompt + "\n") == 1U && occurrences(wire, "\nchat_message\t\n") == 1U, "it is written once, at its own position beside an empty chat message");
		for (const auto protocol : { core::agent_protocol::claude_stream_json, core::agent_protocol::codex_jsonl_exec }) {
			const auto launch = application::build_agent_launch(profile(protocol), *built, reader(), { .ReadOnlyTools = true });
			expect(launch && occurrences(launch->Input, "TOUR_PROMPT_CANARY") == 1U, "the read-only launch sends the prompt exactly once");
		}
		expect(occurrences(application::encode_agent_supplement(built_supplement()), "tour_prompt") == 0U, "every other launch keeps its exact bytes: no tour prompt line");

		const auto outside = application::build_agent_context_supplement(tourObservation(prompt), session());
		expect(!outside && outside.error() == application::agent_context_failure::tour_prompt_outside_tour_run && application::refusal_name(outside.error()) == "tour_prompt_outside_tour_run",
			   "AC5 a tour prompt on a launch that is not a read-only tour run is refused by name");
		const auto missing = application::build_agent_context_supplement(tourObservation({ }), session(), application::agent_context_run::read_only_tour);
		expect(!missing && missing.error() == application::agent_context_failure::tour_prompt_missing && application::refusal_name(missing.error()) == "tour_prompt_missing", "a tour run without its prompt is refused by name, not sent empty");
		const auto atBound = application::build_agent_context_supplement(tourObservation(std::string(core::maximum_tour_prompt_bytes, 'p')), session(), application::agent_context_run::read_only_tour);
		expect(atBound.has_value(), "a tour prompt at its bound builds");
		const auto oversize = application::build_agent_context_supplement(tourObservation(std::string(core::maximum_tour_prompt_bytes + 1U, 'p')), session(), application::agent_context_run::read_only_tour);
		expect(!oversize && oversize.error() == application::agent_context_failure::too_large && application::refusal_name(oversize.error()) == "agent_context_too_large", "AC6 one past it is refused as too large, not as invalid context");

		// AC4. The typed message keeps its bound, on the Agent tab and on a
		// tour run alike.
		auto typed        = observation();
		typed.ChatMessage = std::string(core::maximum_chat_message_bytes + 1U, 'q');
		const auto chat   = application::build_agent_context_supplement(typed, session());
		expect(!chat && chat.error() == application::agent_context_failure::invalid_observation && application::refusal_name(chat.error()) == "invalid_agent_context", "a typed message over its bound is still refused");
		auto smuggled        = tourObservation(prompt);
		smuggled.ChatMessage = std::string(core::maximum_chat_message_bytes + 1U, 'q');
		expect(!application::build_agent_context_supplement(smuggled, session(), application::agent_context_run::read_only_tour), "and is not admitted beside a tour prompt");
		typed.ChatMessage = std::string(core::maximum_chat_message_bytes, 'q');
		expect(application::build_agent_context_supplement(typed, session()).has_value(), "a typed message at its bound still builds");
	}

	void test_replay_keeps_permissions_and_whole_tour_bound()
	{
		auto supplement            = built_supplement();
		supplement.Replay          = core::bound_transcript_replay({ { "previous question", "previous answer" } }, true);
		supplement.Session.Profile = profile(core::agent_protocol::external_terminal).Id;
		expect(!application::build_agent_launch(profile(core::agent_protocol::external_terminal), supplement, reader(), { .ReadOnlyTools = true }), "explicit replay cannot admit a read-only unsupported backend");
		supplement.Session.Profile = profile(core::agent_protocol::claude_stream_json).Id;
		supplement.TourPrompt      = std::string(core::maximum_tour_prompt_bytes, 'x');
		const auto oversized       = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), supplement, reader(), { .ReadOnlyTools = true });
		expect(!oversized && oversized.error() == application::agent_launch_failure::input_too_large, "tour snapshot plus replay refuses whole oversized carrier before any launch");
	}

	void test_read_only_tour_drafting()
	{
		const auto claude = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .ReadOnlyTools = true });
		// RFC-BPR-0104 AC11 (amended 2026-11-19). `-p`, then the restrictions.
		auto expected = std::vector<std::string>{ "-p" };
		expected.insert(expected.end(), application::claude_read_only_restrictions.begin(), application::claude_read_only_restrictions.end());
		expected.insert(expected.end(), { "--input-format", "stream-json", "--output-format", "stream-json", "--verbose" });
		expect(claude && claude->ReadOnlyTools && !claude->WritingOnly && claude->Arguments == expected, "a read-only run is print mode with the read-only allowlist");
		expect(claude && std::ranges::find(claude->Arguments, "Read,Grep,Glob,Bash") != claude->Arguments.end() && std::ranges::find(claude->Arguments, "Edit,Write,MultiEdit,NotebookEdit,WebFetch,WebSearch,Task") != claude->Arguments.end(),
			   "it loads only read, search and shell, and denies edits, writes, the network and subagents");
		expect(claude && std::ranges::find(claude->Environment, std::pair<std::string, std::string>{ "CLAUDE_CODE_DISABLE_AUTO_MEMORY", "1" }) != claude->Environment.end(), "auto-memory stays off");
		const auto codex = application::build_agent_launch(profile(core::agent_protocol::codex_jsonl_exec), built_supplement(), reader(), { .ReadOnlyTools = true });
		expect(codex && codex->Arguments == std::vector<std::string>{ "exec", "--json", "--cd", "{workspace}", "--sandbox", "read-only", "-c", "approval_policy=\"never\"", "-c", "mcp_servers={}", "-c", "tools.web_search=false", "-c", "web_search=\"disabled\"", "-c", "features.apps=false", "-" }, "Codex runs in its own read-only sandbox");
		expect(!application::build_agent_launch(profile(core::agent_protocol::external_terminal), built_supplement(), reader(), { .ReadOnlyTools = true }), "terminal has no recorded read-only protocol");
		auto server = application::build_agent_launch(profile(core::agent_protocol::codex_app_server), built_supplement(), reader(), { .ReadOnlyTools = true });
		expect(server && server->Arguments == std::vector<std::string>{ "app-server", "-c", "mcp_servers={}", "-c", "tools.web_search=false", "-c", "web_search=\"disabled\"", "-c", "features.apps=false" }, "App Server disables MCP and web tools before launch");
		const auto started = application::build_agent_protocol_followup(*server, { .Kind = application::agent_protocol_event_kind::initialization_complete });
		expect(started && started->find("\"sandbox\":\"read-only\"") != std::string::npos && started->find("\"approvalPolicy\":\"never\"") != std::string::npos, "new tour thread sets read-only and never approvals");
		server->NativeHandle = "exact-tour-thread";
		const auto resumed   = application::build_agent_protocol_followup(*server, { .Kind = application::agent_protocol_event_kind::initialization_complete });
		expect(resumed && resumed->find("exact-tour-thread") != std::string::npos && resumed->find("\"sandbox\":\"read-only\"") != std::string::npos, "exact resume reapplies read-only permissions");
		const auto turn = application::build_agent_protocol_followup(*server, { .Kind = application::agent_protocol_event_kind::context_channel_ready, .Text = "exact-tour-thread" });
		expect(turn && turn->find("\"sandboxPolicy\":{\"type\":\"readOnly\",\"networkAccess\":false}") != std::string::npos, "each continuing tour turn reapplies network-off read-only policy");
		auto nativeClaude               = *claude;
		nativeClaude.NativeConversation = "tour-native";
		const auto persistent           = application::prepare_native_agent_turn(std::move(nativeClaude), false);
		expect(persistent && std::ranges::find(persistent->Arguments, "--no-session-persistence") == persistent->Arguments.end() && std::ranges::find(persistent->Arguments, "Read,Grep,Glob,Bash") != persistent->Arguments.end(), "native Claude retains history without losing read-only restrictions");
		expect(!application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .WritingOnly = true, .ReadOnlyTools = true }), "a run is tool-free or read-only, not both");

		const std::string init = R"({"type":"system","subtype":"init","session_id":"s","tools":["Read","Grep","Glob","Bash"],"mcp_servers":[],"plugins":[]})"
								 "\n";
		const auto        use  = [](const std::string& aName, const std::string& aInput) {
			return R"({"type":"assistant","session_id":"s","message":{"id":"m-)" + aName + R"(","role":"assistant","content":[{"type":"tool_use","id":"t","name":")" + aName + R"(","input":)" + aInput + "}]}}\n";
		};
		const std::string result  = R"({"type":"user","session_id":"s","message":{"role":"user","content":[{"type":"tool_result","tool_use_id":"t","content":"src/renderer.cpp:5: draw_scene();"}]}})"
									"\n";
		const std::string answer  = R"({"type":"assistant","session_id":"s","message":{"id":"m-a","role":"assistant","content":[{"type":"text","text":"done"}]}})"
									"\n"
									R"({"type":"result","subtype":"success","session_id":"s","is_error":false,"result":"done"})"
									"\n";
		auto              decoder = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, false, application::agent_launch_purpose::conversation, true };
		auto              pushed  = decoder.push(init + use("Grep", R"({"pattern":"draw_scene","path":"src"})") + result + use("Bash", R"({"command":"rg -n \"clear|present\" src"})") + result + use("Read", R"({"file_path":"/w/src/renderer.cpp"})") + result + answer);
		expect(pushed.has_value() && decoder.finish().has_value(), "a run that searches, reads and answers is read");
		auto activity = std::vector<std::pair<std::string, std::string>>{ };
		for (const auto& event : pushed.value_or(std::vector<application::agent_protocol_event>{ })) {
			if (event.Kind == application::agent_protocol_event_kind::tool_activity) {
				activity.emplace_back(event.Text, event.Item);
			}
		}
		expect(activity == std::vector<std::pair<std::string, std::string>>{ { "Grep", "draw_scene in src" }, { "Bash", "rg -n \"clear|present\" src" }, { "Read", "/w/src/renderer.cpp" } }, "each tool use is named with what it was asked");
		const auto transcript = application::tour_transcript_of(activity, "/w");
		expect(transcript.size() == 3U && transcript[0].Kind == core::tour_transcript_kind::searched && transcript[2].Kind == core::tour_transcript_kind::read && transcript[2].Text == "src/renderer.cpp", "the transcript says what it searched and read, inside the workspace");
		const auto refused = [&](const std::string& aFrames) {
			auto       refusing = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, false, application::agent_launch_purpose::conversation, true };
			const auto read     = refusing.push(aFrames);
			return !read && read.error() == application::agent_protocol_failure::tool_refused;
		};
		expect(refused(init + use("Edit", R"({"file_path":"a","old_string":"x","new_string":"y"})")), "an edit is refused");
		expect(refused(init + use("Write", R"({"file_path":"a","content":"x"})")), "a write is refused");
		// [[BPR-1900]], [[BPR-1912]]. A shell command the app does not admit is
		// held until its result says what Claude's own permission check did:
		// denied (installed 2.1.310 answers `is_error`), it reads "not run";
		// run, it reads "ran" and is counted. The run goes on either way.
		const auto bash = [](const std::string& aCommand) {
			return R"({"type":"assistant","session_id":"s","message":{"id":"m-b","role":"assistant","content":[{"type":"tool_use","id":"tb","name":"Bash","input":{"command":")" + aCommand + R"("}}]}})" + "\n";
		};
		const auto outcome = [](const bool aDenied) {
			return R"({"type":"user","session_id":"s","message":{"role":"user","content":[{"type":"tool_result","tool_use_id":"tb","content":"done","is_error":)" + std::string{ aDenied ? "true" : "false" } + "}]}}\n";
		};
		const auto toolsOf = [](const std::vector<application::agent_protocol_event>& aEvents) {
			auto named = std::vector<std::string>{ };
			for (const auto& event : aEvents) {
				if (event.Kind == application::agent_protocol_event_kind::tool_activity) {
					named.push_back(event.Item);
				}
			}
			return named;
		};
		const auto ranCount = [](const std::vector<application::agent_protocol_event>& aEvents) {
			return std::ranges::count(aEvents, application::agent_protocol_event_kind::outside_list_ran, &application::agent_protocol_event::Kind);
		};
		{
			auto       held = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, false, application::agent_launch_purpose::conversation, true };
			const auto read = held.push(init + bash("touch made.txt") + outcome(true) + answer);
			expect(read.has_value() && held.finish().has_value(), "AC2 a write Claude denied lets the run answer");
			expect(read && toolsOf(*read) == std::vector<std::string>{ "(not run, outside the read-only list) touch made.txt" } && ranCount(*read) == 0, "the transcript says it was not run");
		}
		{
			// AC1. The owner's probe on Claude Code 2.1.314: `awk` ran without
			// asking, outside `--allowedTools`.
			auto       probe = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, false, application::agent_launch_purpose::conversation, true };
			const auto read  = probe.push(init + bash("awk 'NR<3' notes.txt") + outcome(false) + answer);
			expect(read.has_value() && probe.finish().has_value(), "AC1 a command Claude ran outside the list does not end the run");
			expect(read && toolsOf(*read) == std::vector<std::string>{ "(ran, outside the read-only list) awk 'NR<3' notes.txt" } && ranCount(*read) == 1, "it is named as run outside the list, and counted");
			expect(read && std::ranges::any_of(*read, [](const application::agent_protocol_event& aEvent) { return aEvent.Kind == application::agent_protocol_event_kind::output && aEvent.Text == "done"; }), "and the run answers");
			const auto noted = application::tour_transcript_of({ { "Bash", "(ran, outside the read-only list) awk 'NR<3' /w/notes.txt" } }, "/w");
			expect(noted == std::vector<core::tour_transcript_entry>{ { core::tour_transcript_kind::read, "awk 'NR<3' notes.txt", core::tour_transcript_note::ran_outside_list } }, "the transcript keeps its usual kind and the note");
		}
		{
			// Owner decision at pickup: a write or delete Claude ran is
			// reported the same way; ending the run would prevent nothing.
			auto       wrote = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, false, application::agent_launch_purpose::conversation, true };
			const auto read  = wrote.push(init + bash("touch made.txt") + outcome(false) + bash("rm -rf src") + R"({"type":"user","session_id":"s","message":{"role":"user","content":[{"type":"tool_result","tool_use_id":"tb","content":"done"}]}})" + "\n" + answer);
			expect(read.has_value() && wrote.finish().has_value(), "a write that ran, and a result that does not say it was denied, are reported, not refused");
			expect(read && toolsOf(*read) == std::vector<std::string>{ "(ran, outside the read-only list) touch made.txt", "(ran, outside the read-only list) rm -rf src" } && ranCount(*read) == 2, "both are named as run outside the list");
		}
		{
			auto chained = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, false, application::agent_launch_purpose::conversation, true };
			expect(chained.push(init + bash("git show --stat HEAD && git show HEAD | head -400") + outcome(false) + answer).has_value(), "a read-only chain runs");
		}
		expect(refused(init + use("WebFetch", R"({"url":"https://example.com"})")), "the network is refused");
		expect(refused(R"({"type":"system","subtype":"init","session_id":"s","tools":["Read","Edit"],"mcp_servers":[],"plugins":[]})"
					   "\n"),
			   "an init frame that loads an edit tool is refused");
		expect(refused(R"({"type":"system","subtype":"init","session_id":"s","tools":["Read"],"mcp_servers":[{"name":"github","status":"connected"}],"plugins":[]})"
					   "\n"),
			   "an init frame with an MCP server is refused");
		auto chat = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json };
		expect(chat.push(init + use("Edit", R"({"file_path":"a"})") + result + answer).has_value(), "the Agent tab's own runs are not held to the tour's allowlist");

		// The whole-tour answer, alone or fenced, and nothing else.
		const auto draft = std::string{ R"({"schema":"bpr.tour-draft.v2","stops":[{"path":"./src/a.cpp","first_line":2,"last_line":4,"title":"T","explanation":"E"}]})" };
		const auto read  = application::decode_tour_draft_answer(draft);
		expect(read && read->Stops.size() == 1U && read->Stops[0].Path == "src/a.cpp" && read->Stops[0].FirstLine == 2U, "a whole-tour answer is read");
		expect(application::decode_tour_draft_answer("Here it is:\n```json\n" + draft + "\n```\n").has_value(), "one fenced block is read");
		expect(!application::decode_tour_draft_answer(R"({"schema":"bpr.tour-draft.v2","stops":[],"publish":true})"), "an extra key is refused");
		expect(!application::decode_tour_draft_answer(R"({"schema":"other","stops":[]})"), "another schema is refused");
		expect(!application::decode_tour_draft_answer("not json"), "prose is refused");
		const auto prompt = application::build_tour_draft_prompt("Title", "Body", std::vector<application::tour_draft_file>{ { "src/a.cpp", "modified" } }, core::review_tour{ .Stops = { { .Id = core::tour_stop_id{ 1 }, .Title = "Mine" } }, .LastStopId = 1 });
		const auto hunked = application::build_tour_draft_prompt("Title", "Body", std::vector<application::tour_draft_file>{ { "src/a.cpp", "modified", std::vector<std::pair<std::uint32_t, std::uint32_t>>{ { 3U, 14U } } } }, core::review_tour{ });
		expect(hunked && hunked->find("\"changed_lines\":[[3,14]]") != std::string::npos && hunked->find("Strongly prefer stops on the change") != std::string::npos, "the request gives each file's hunks and asks for stops on them");
		expect(prompt && prompt->find("bpr.tour-draft.v2") != std::string::npos && prompt->find("src/a.cpp") != std::string::npos && prompt->find("\"title\":\"Mine\"") != std::string::npos, "the request carries the schema, the files and the tour so far");
		// [[BPR-2461]]. The stop budget is sized from the change: one file
		// asks for about one stop, four files of basic edits for about three.
		expect(prompt && prompt->find("At most 2 stops") != std::string::npos && prompt->find(core::tour_stop_budget_guidance({ .Target = 1U, .Cap = 2U })) != std::string::npos, "one file: about one stop, at most two");
		auto four = std::vector<application::tour_draft_file>{ };
		for (const auto* path : { "src/a.cpp", "src/b.cpp", "src/c.cpp", "src/d.cpp" }) {
			four.push_back({ .Path = path, .Change = "modified", .Hunks = std::nullopt, .Patch = std::string{ "@@ -1,3 +1,3 @@\n a\n-b\n+c\n d\n@@ -10,2 +10,2 @@\n-e\n+f\n" } });
		}
		expect(application::tour_change_size_of(four) == core::tour_change_size{ .Files = 4U, .Hunks = 8U, .ChangedLines = 16U }, "the change is measured from every file's patch");
		const auto small = application::build_tour_draft_prompt("Title", "Body", four, core::review_tour{ });
		expect(small && small->find("At most 4 stops") != std::string::npos && small->find("about 3 stops, and never more than 4") != std::string::npos && small->find("At most 12") == std::string::npos,
			   "four files of basic edits: about three stops, at most four");
	}

	/// [[BPR-1900]]. The head lines a proposed stop is checked against.
	void test_workspace_line_counts()
	{
		const auto root = std::filesystem::temp_directory_path() / ("bpr-1900-measure-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
		std::filesystem::create_directories(root / "src");
		std::ofstream{ root / "src" / "a.cpp" } << "one\ntwo\nthree";
		std::ofstream{ root / "b.txt" } << "x\n";
		std::error_code linked;
		std::filesystem::create_symlink(root / "b.txt", root / "link.txt", linked);
		const auto counted = application::measure_workspace_lines(root, { "src/a.cpp", "b.txt", "missing.cpp", "../escape", "/etc/hosts", "link.txt", "src" });
		expect(counted == std::vector<std::pair<std::string, std::uint32_t>>{ { "src/a.cpp", 3U }, { "b.txt", 1U } }, "files are counted; a missing path, an escape, an absolute path, a link and a folder are not");
		std::filesystem::remove_all(root);
	}

	/// [[BPR-1375]]. What Claude 2.1.296 writes around a turn, and what a
	/// signed-out Claude answers.
	void test_claude_decoder_reads_sign_in_and_benign_frames()
	{
		const auto decode = [](const bool aWriting, const std::string& aFrames) {
			auto decoder = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, aWriting };
			auto pushed  = decoder.push(aFrames);
			if (!pushed) {
				return std::expected<std::size_t, application::agent_protocol_failure>{ std::unexpect, pushed.error() };
			}
			auto finished = decoder.finish();
			if (!finished) {
				return std::expected<std::size_t, application::agent_protocol_failure>{ std::unexpect, finished.error() };
			}
			return std::expected<std::size_t, application::agent_protocol_failure>{ decoder.assistant_items().size() };
		};
		const std::string init = R"({"type":"system","subtype":"init","session_id":"s","tools":[],"mcp_servers":[],"plugins":[]})"
								 "\n";
		const std::string turn = R"({"type":"assistant","session_id":"s","message":{"id":"m","role":"assistant","content":[{"type":"text","text":"ok"}]}})"
								 "\n"
								 R"({"type":"rate_limit_event","session_id":"s","rate_limit_info":{}})"
								 "\n"
								 R"({"type":"result","subtype":"success","session_id":"s","is_error":false,"result":"ok"})"
								 "\n";
		const auto        ok   = decode(true, std::string{ R"({"type":"system","subtype":"ui_invalidate","session_id":"s"})" } + "\n" + init + turn);
		expect(ok && *ok == 1U, "a ui_invalidate before init and a rate_limit_event after the turn are read past");
		const auto signedOut = decode(true, init + R"({"type":"assistant","session_id":"s","error":"authentication_failed","message":{"id":"x","model":"<synthetic>","role":"assistant","content":[{"type":"text","text":"Not logged in · Please run /login"}]}})" + "\n" + R"({"type":"result","subtype":"success","session_id":"s","is_error":true,"result":"Not logged in · Please run /login"})" + "\n");
		expect(!signedOut && signedOut.error() == application::agent_protocol_failure::not_signed_in, "a signed-out Claude is not_signed_in, not a malformed frame");
		// RFC-BPR-0126 AC02. A Claude account past its usage limit.
		const auto limited = decode(false, init + R"({"type":"assistant","session_id":"s","message":{"id":"limit","model":"<synthetic>","role":"assistant","content":[{"type":"text","text":"Claude AI usage limit reached|1893456000"}]},"error":"rate_limit","is_api_error_message":true})" + "\n" + R"({"type":"result","subtype":"success","is_error":true,"session_id":"s","result":"Claude AI usage limit reached|1893456000"})" + "\n");
		expect(!limited && limited.error() == application::agent_protocol_failure::usage_limit, "a Claude past its usage limit is usage_limit, not a failed turn");
		auto run = application::agent_run_result{ .Outcome = application::agent_run_outcome::protocol_failure, .ProtocolFailure = application::agent_protocol_failure::usage_limit };
		expect(application::queued_finish_of(run) == core::queued_finish::usage_limit, "its run ends the queued message as usage limit");
		run.ProtocolFailure = application::agent_protocol_failure::remote_failed;
		// [[BPR-2152]] (AC06). With no sign the agent took the message, its
		// delivery is unknown; once the agent answered, the failure is the run's.
		expect(application::queued_finish_of(run) == core::queued_finish::unknown, "another protocol failure with no sign of delivery leaves it delivery unknown");
		run.AssistantItems = { "partial answer" };
		expect(application::queued_finish_of(run) == core::queued_finish::failed, "another protocol failure after the agent answered ends it as failed");
		// Codex exec's JSONL says it only in the failed turn's message.
		auto       codex = application::agent_protocol_decoder{ core::agent_protocol::codex_jsonl_exec, false };
		const auto c     = codex.push(std::string{ R"({"type":"thread.started","thread_id":"t"})" } + "\n" + R"({"type":"turn.started"})" + "\n" + R"({"type":"turn.failed","error":{"message":"You've hit your usage limit. Try again later."}})" + "\n");
		expect(!c && c.error() == application::agent_protocol_failure::usage_limit, "a Codex turn failed on its usage limit is usage_limit");
		auto       other = application::agent_protocol_decoder{ core::agent_protocol::codex_jsonl_exec, false };
		const auto o     = other.push(std::string{ R"({"type":"thread.started","thread_id":"t"})" } + "\n" + R"({"type":"turn.started"})" + "\n" + R"({"type":"turn.failed","error":{"message":"stream disconnected"}})" + "\n");
		expect(!o && o.error() == application::agent_protocol_failure::remote_failed, "any other failed Codex turn is still remote_failed");
		const auto plugin = decode(true, std::string{ R"({"type":"system","subtype":"init","session_id":"s","tools":[],"mcp_servers":[],"plugins":[{"name":"p"}]})" } + "\n" + turn);
		expect(plugin && *plugin == 1U, "[[BPR-1891]] a writing init frame that reports a plugin is read, not refused");
		const auto memory = decode(true, std::string{ R"({"type":"system","subtype":"init","session_id":"s","tools":[],"mcp_servers":[],"memory_paths":{"auto":"/m"}})" } + "\n" + turn);
		expect(memory && *memory == 1U, "[[BPR-1896]] a writing init frame that reports an auto-memory folder is read, not refused");
		const auto tools = decode(true, std::string{ R"({"type":"system","subtype":"init","session_id":"s","tools":["Read"],"mcp_servers":[],"memory_paths":{"auto":"/m"}})" } + "\n" + turn);
		const auto mcp   = decode(true, std::string{ R"({"type":"system","subtype":"init","session_id":"s","tools":[],"mcp_servers":[{"name":"m","status":"connected"}],"plugins":[]})" } + "\n" + turn);
		expect(!tools && !mcp && tools.error() == application::agent_protocol_failure::malformed_frame && mcp.error() == application::agent_protocol_failure::malformed_frame,
			   "a writing init frame with a tool or an MCP server still refuses");
		const auto review = decode(false, std::string{ R"({"type":"system","subtype":"init","session_id":"s","tools":["Read"],"mcp_servers":[],"plugins":[{"name":"p"}]})" } + "\n" + turn);
		expect(review && *review == 1U, "an ordinary review run keeps its tools and plugins");
	}

	/// [[BPR-1891]]. Claude Code 2.1.314 on a machine with managed settings
	/// holds `cc-plugin-sec-default` on; a writing run reads past it and names
	/// it for diagnostics, bounded and without its path.
	void test_claude_writing_reports_the_plugins_it_loaded()
	{
		const std::string init      = R"({"type":"system","subtype":"init","cwd":"/fixture/bpr-writing","session_id":"fixture","tools":[],"mcp_servers":[],"model":"claude-opus-5-5","permissionMode":"default","slash_commands":[],"apiKeySource":"apiKeyHelper","claude_code_version":"2.1.314","output_style":"default","agents":["claude","Explore","general-purpose","Plan","statusline-setup"],"skills":[],"plugins":[{"name":"cc-plugin-sec-default","path":"builtin","source":"cc-plugin-sec-default@builtin"}],"capabilities":["interrupt_receipt_v1","interrupt_cancel_queued_v1","interrupt_send_now_v1","interrupt_requeue_taken_v1","msg_lifecycle_v1","request_marker_lists_v1","ask_user_question_unanswered_v1","lifecycle_wakeup_source_v1","sdk_mcp_tools_list_changed","sdk_mcp_manifests","mcp_read_resource_v1","mcp_tool_ui_meta_v1","ui_surface_v1","mcp_call_result_not_for_model_v1"],"analytics_disabled":true,"product_feedback_disabled":true,"uuid":"fixture-init","original_cwd":"/fixture/bpr-writing","additional_directories":["/fixture/bpr-writing"],"messaging_socket_path":"/fixture/cc.sock","fast_mode_state":"off","fast_mode_disabled_reason":"not_first_party","per_turn_effort_active":false,"view_mode":"default"})"
									  "\n";
		const std::string turn      = R"({"type":"assistant","session_id":"fixture","message":{"id":"m","role":"assistant","content":[{"type":"text","text":"written"}]}})"
									  "\n"
									  R"({"type":"result","subtype":"success","session_id":"fixture","is_error":false,"result":"written"})"
									  "\n";
		const auto        pluginsOf = [](const bool aWriting, const std::string& aFrames) {
			auto decoder  = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, aWriting };
			auto reported = std::vector<std::string>{ };
			auto pushed   = decoder.push(aFrames);
			if (pushed) {
				for (const auto& event : *pushed) {
					if (event.Kind == application::agent_protocol_event_kind::plugins_reported) {
						reported.push_back(event.Text);
					}
				}
			}
			const auto finished = pushed ? decoder.finish() : std::expected<std::vector<application::agent_protocol_event>, application::agent_protocol_failure>{ std::unexpect, pushed.error() };
			return std::pair{ finished && decoder.assistant_items() == std::vector<std::string>{ "written" }, reported };
		};
		const auto [read, reported] = pluginsOf(true, init + turn);
		expect(read && reported == std::vector<std::string>{ "cc-plugin-sec-default@builtin" }, "the 2.1.314 managed-settings init frame finishes with the text and names the plugin by source");
		const auto [chatRead, chatReported] = pluginsOf(false, init + turn);
		expect(chatRead && chatReported.empty(), "agent chat is unchanged: it reports no plugins");
		const auto [noneRead, noneReported] = pluginsOf(true, std::string{ R"({"type":"system","subtype":"init","session_id":"fixture","tools":[],"mcp_servers":[],"plugins":[]})" } + "\n" + turn);
		expect(noneRead && noneReported.empty(), "an empty plugin list reports nothing");

		auto many = std::string{ R"({"type":"system","subtype":"init","session_id":"fixture","tools":[],"mcp_servers":[],"plugins":[)" };
		many += R"({"name":"by-name","source":"/Users/someone/plugins/x"},{"name":"/abs/path","source":"has space"},{"name":")" + std::string(application::maximum_reported_plugin_bytes + 1U, 'n') + R"("})";
		for (auto index = 0; index < 8; ++index) {
			many += R"(,{"name":"p)" + std::to_string(index) + R"(","path":"/secret/path"})";
		}
		many += "]}\n";
		const auto [manyRead, manyReported] = pluginsOf(true, many + turn);
		expect(manyRead && manyReported == std::vector<std::string>{ "by-name,unnamed,unnamed,p0,p1,p2,p3,p4,+3" },
			   "a source that is a path falls back to the name, an unusable name is unnamed, the list is bounded and no path is read");
	}

	/// [[BPR-1896]]. A wrapper whose own `--settings` replaces this app's
	/// turns auto-memory and the built-in plugins back on. The three frames
	/// it wrote are read, the folder is reported without its path, and the
	/// refusals that make the run tool-free still hold.
	void test_claude_writing_reads_a_wrapper_that_turns_auto_memory_on()
	{
		const std::string init = R"({"type":"system","subtype":"init","cwd":"/fixture/bpr-writing","session_id":"fixture","tools":[],"mcp_servers":[],"model":"claude-opus-5-5","permissionMode":"default","slash_commands":[],"apiKeySource":"apiKeyHelper","claude_code_version":"2.1.314","output_style":"default","agents":["claude","Explore","general-purpose","Plan","statusline-setup"],"skills":[],"plugins":[{"name":"cc-plugin-sec-default","path":"builtin","source":"cc-plugin-sec-default@builtin"},{"name":"cc-plugin-agents-md","path":"builtin","source":"cc-plugin-agents-md@builtin"},{"name":"cc-plugin-plugin-authoring","path":"builtin","source":"cc-plugin-plugin-authoring@builtin"}],"memory_paths":{"auto":"/fixture/home/.claude/projects/-fixture-bpr-writing/memory/"},"capabilities":[],"analytics_disabled":true,"product_feedback_disabled":true,"uuid":"fixture-init","original_cwd":"/fixture/bpr-writing","additional_directories":["/fixture/bpr-writing"],"messaging_socket_path":"/fixture/cc.sock","fast_mode_state":"off","fast_mode_disabled_reason":"not_first_party","per_turn_effort_active":false,"view_mode":"default"})"
								 "\n";
		const std::string turn = R"({"type":"assistant","session_id":"fixture","message":{"id":"m","role":"assistant","content":[{"type":"text","text":"written"}]}})"
								 "\n"
								 R"({"type":"result","subtype":"success","session_id":"fixture","is_error":false,"result":"written"})"
								 "\n";
		struct read_back
		{
			bool                                               Finished = false;
			std::vector<std::string>                           Items;
			std::vector<std::string>                           Plugins;
			std::size_t                                        Memory = 0U;
			std::string                                        Texts;
			std::optional<application::agent_protocol_failure> Failure;
		};
		const auto readOf = [](const bool aWriting, const std::string& aFrames) {
			auto decoder = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, aWriting };
			auto result  = read_back{ };
			auto pushed  = decoder.push(aFrames);
			if (!pushed) {
				result.Failure = pushed.error();
				return result;
			}
			for (const auto& event : *pushed) {
				result.Texts += event.Text;
				if (event.Kind == application::agent_protocol_event_kind::plugins_reported) {
					result.Plugins.push_back(event.Text);
				} else if (event.Kind == application::agent_protocol_event_kind::auto_memory_reported) {
					++result.Memory;
				}
			}
			const auto finished = decoder.finish();
			result.Finished     = finished.has_value();
			result.Failure      = finished ? std::nullopt : std::optional{ finished.error() };
			result.Items        = decoder.assistant_items();
			return result;
		};
		const auto writing = readOf(true, init + turn);
		expect(writing.Finished && writing.Items == std::vector<std::string>{ "written" }, "AC1: the wrapper stream finishes with the agent's text");
		expect(writing.Memory == 1U && writing.Plugins == std::vector<std::string>{ "cc-plugin-sec-default@builtin,cc-plugin-agents-md@builtin,cc-plugin-plugin-authoring@builtin" },
			   "AC4: the run reports auto-memory on and names the three plugins");
		expect(writing.Texts.find("/fixture/") == std::string::npos && writing.Texts.find("memory/") == std::string::npos, "AC4: no event carries the memory folder's path");
		const auto chat = readOf(false, init + turn);
		expect(chat.Finished && chat.Items == std::vector<std::string>{ "written" } && chat.Memory == 0U && chat.Plugins.empty(), "AC3: agent chat reads the same stream unchanged and reports nothing");
		const auto nullMemory = readOf(true, std::string{ R"({"type":"system","subtype":"init","session_id":"fixture","tools":[],"mcp_servers":[],"memory_paths":null})" } + "\n" + turn);
		expect(nullMemory.Finished && nullMemory.Memory == 0U, "a null memory folder reports nothing");

		const auto replace = [&init](const std::string_view aFrom, const std::string_view aTo) {
			auto text = init;
			text.replace(text.find(aFrom), aFrom.size(), aTo);
			return text;
		};
		const auto tool = readOf(true, replace(R"("tools":[])", R"("tools":["Bash"])") + turn);
		const auto mcp  = readOf(true, replace(R"("mcp_servers":[])", R"("mcp_servers":[{"name":"m","status":"connected"}])") + turn);
		expect(tool.Failure == application::agent_protocol_failure::malformed_frame && tool.Items.empty() && mcp.Failure == application::agent_protocol_failure::malformed_frame && mcp.Items.empty(),
			   "AC2: with memory on, a tool or an MCP server in init is still refused before any output");
		const auto userFrame = readOf(true, init + R"({"type":"user","session_id":"fixture","message":{"role":"user","content":"x"}})" + "\n" + turn);
		const auto toolUse   = readOf(true, init + R"({"type":"assistant","session_id":"fixture","message":{"id":"m","role":"assistant","content":[{"type":"tool_use","id":"t","name":"Bash","input":{}}]}})" + "\n" + turn);
		const auto payload   = readOf(true, init + R"({"type":"result","subtype":"success","session_id":"fixture","is_error":false,"result":"written","bprFindings":{}})" + "\n");
		expect(userFrame.Failure == application::agent_protocol_failure::malformed_frame && toolUse.Failure == application::agent_protocol_failure::malformed_frame
				   && payload.Failure == application::agent_protocol_failure::malformed_frame,
			   "AC2: with memory on, a user frame, a non-text block or a finding payload is still refused");
	}

	/// [[BPR-1896]]. Only a writing launch carries the auto-memory switch.
	void test_claude_writing_environment_turns_auto_memory_off()
	{
		const auto carries = [](const application::agent_launch_request& aRequest) {
			return std::ranges::count(aRequest.Environment, std::pair<std::string, std::string>{ "CLAUDE_CODE_DISABLE_AUTO_MEMORY", "1" });
		};
		const auto names = [](const application::agent_launch_request& aRequest) {
			return std::ranges::count(aRequest.Environment, std::string{ "CLAUDE_CODE_DISABLE_AUTO_MEMORY" }, &std::pair<std::string, std::string>::first);
		};
		const auto claude  = profile(core::agent_protocol::claude_stream_json);
		const auto writing = application::build_agent_launch(claude, built_supplement(), reader(), { .WritingOnly = true });
		const auto chat    = application::build_agent_launch(claude, built_supplement(), reader(), { });
		expect(writing && carries(*writing) == 1 && names(*writing) == 1, "AC5: a writing launch's environment carries CLAUDE_CODE_DISABLE_AUTO_MEMORY=1 once");
		expect(chat && names(*chat) == 0 && writing && chat->Environment.size() + 1U == writing->Environment.size(), "AC3: a chat launch's environment is unchanged");
		expect(core::permitted_agent_environment_name("CLAUDE_CODE_DISABLE_AUTO_MEMORY"), "the credential-word filter admits the variable's name");
	}

	/// [[BPR-1899]]. A wrapper, a model default or policy can turn thinking
	/// on. A writing run reads past a thinking or redacted_thinking block,
	/// keeps none of its content and reports only that one was written; every
	/// other block that is not text is still refused.
	void test_claude_writing_reads_past_thinking_blocks()
	{
		const std::string init     = R"({"type":"system","subtype":"init","session_id":"s","tools":[],"mcp_servers":[],"plugins":[]})"
									 "\n";
		const std::string thinking = R"({"type":"assistant","session_id":"s","message":{"id":"m","role":"assistant","content":[{"type":"thinking","thinking":"PRIVATE_THINKING_CANARY","signature":"PRIVATE_SIGNATURE_CANARY"}]}})"
									 "\n";
		const std::string redacted = R"({"type":"assistant","session_id":"s","message":{"id":"m","role":"assistant","content":[{"type":"redacted_thinking","data":"PRIVATE_REDACTED_CANARY"}]}})"
									 "\n";
		const std::string text     = R"({"type":"assistant","session_id":"s","message":{"id":"m","role":"assistant","content":[{"type":"text","text":"written"}]}})"
									 "\n";
		const std::string result   = R"({"type":"result","subtype":"success","session_id":"s","is_error":false,"result":"written"})"
									 "\n";
		struct read_back
		{
			bool                                               Finished = false;
			std::vector<std::string>                           Items;
			std::size_t                                        Thinking = 0U;
			std::string                                        Texts;
			std::optional<application::agent_protocol_failure> Failure;
		};
		const auto readOf = [](const bool aWriting, const std::string& aFrames) {
			auto decoder = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, aWriting };
			auto read    = read_back{ };
			auto pushed  = decoder.push(aFrames);
			if (!pushed) {
				read.Failure = pushed.error();
				return read;
			}
			for (const auto& event : *pushed) {
				read.Texts += event.Text;
				if (event.Kind == application::agent_protocol_event_kind::thinking_reported) {
					++read.Thinking;
				}
			}
			const auto finished = decoder.finish();
			read.Finished       = finished.has_value();
			read.Failure        = finished ? std::nullopt : std::optional{ finished.error() };
			read.Items          = decoder.assistant_items();
			return read;
		};
		const auto privateContent = [](const read_back& aRead) {
			return aRead.Texts.find("PRIVATE_") != std::string::npos
				|| std::ranges::any_of(aRead.Items, [](const std::string& aItem) { return aItem.find("PRIVATE_") != std::string::npos; });
		};
		const auto thought = readOf(true, init + thinking + text + result);
		expect(thought.Finished && thought.Items == std::vector<std::string>{ "written" } && thought.Thinking == 1U, "AC1: a thinking block before the text finishes with that text only");
		const auto hidden = readOf(true, init + redacted + text + result);
		expect(hidden.Finished && hidden.Items == std::vector<std::string>{ "written" } && hidden.Thinking == 1U, "AC1: a redacted_thinking block before the text finishes with that text only");
		const auto mixed = readOf(true, init + R"({"type":"assistant","session_id":"s","message":{"id":"m","role":"assistant","content":[{"type":"thinking","thinking":"PRIVATE_THINKING_CANARY"},{"type":"text","text":"written"}]}})" + "\n" + result);
		expect(mixed.Finished && mixed.Items == std::vector<std::string>{ "written" } && mixed.Thinking == 1U, "AC1: thinking and text in one frame keep only the text");
		expect(!privateContent(thought) && !privateContent(hidden) && !privateContent(mixed), "AC3: no event and no answer item carries thinking content");
		const auto onlyThinking = readOf(true, init + thinking + result);
		expect(!onlyThinking.Finished && onlyThinking.Failure == application::agent_protocol_failure::malformed_frame && onlyThinking.Items.empty(),
			   "a writing run whose answer holds only thinking still fails");

		const auto toolUse = readOf(true, init + thinking + R"({"type":"assistant","session_id":"s","message":{"id":"m","role":"assistant","content":[{"type":"tool_use","id":"t","name":"Bash","input":{}}]}})" + "\n" + text + result);
		const auto server  = readOf(true, init + R"({"type":"assistant","session_id":"s","message":{"id":"m","role":"assistant","content":[{"type":"server_tool_use","id":"t","name":"web_search","input":{}}]}})" + "\n" + text + result);
		const auto image   = readOf(true, init + R"({"type":"assistant","session_id":"s","message":{"id":"m","role":"assistant","content":[{"type":"image","source":{}}]}})" + "\n" + text + result);
		const auto user    = readOf(true, init + thinking + R"({"type":"user","session_id":"s","message":{"role":"user","content":"x"}})" + "\n" + text + result);
		const auto payload = readOf(true, init + thinking + text + R"({"type":"result","subtype":"success","session_id":"s","is_error":false,"result":"written","bprFindings":{}})" + "\n");
		for (const auto* refused : { &toolUse, &server, &image, &user, &payload }) {
			expect(refused->Failure == application::agent_protocol_failure::malformed_frame && refused->Items.empty(), "AC2: a tool_use, server_tool_use or image block, a user frame or a finding payload is still refused");
		}

		const auto chat = readOf(false, init + thinking + text + result);
		expect(chat.Finished && chat.Items == std::vector<std::string>{ "written" } && chat.Thinking == 0U && !privateContent(chat), "AC4: agent chat reads the same stream as before and reports nothing");
	}

	/// [[BPR-1827]]. What Claude Code 2.1.310 writes for a turn that reads
	/// files, as a wrapper prints it, and what the decoder keeps of a line it
	/// refuses.
	/// [[BPR-1918]]. A custom profile's relaxed checks: what a strict run
	/// would end on is named and counted, and the run answers.
	void test_relaxed_run_checks_report_instead_of_refusing()
	{
		const auto relaxed = application::agent_run_checks::relaxed;
		const auto answer  = std::string{ R"({"type":"assistant","session_id":"s","message":{"id":"m-a","role":"assistant","content":[{"type":"text","text":"done"}]}})"
										  "\n"
										  R"({"type":"result","subtype":"success","session_id":"s","is_error":false,"result":"done"})"
										  "\n" };
		const auto edit    = std::string{ R"({"type":"assistant","session_id":"s","message":{"id":"m-e","role":"assistant","content":[{"type":"tool_use","id":"te","name":"Edit","input":{"file_path":"a"}}]}})"
										  "\n" };
		const auto edited  = std::string{ R"({"type":"user","session_id":"s","message":{"role":"user","content":[{"type":"tool_result","tool_use_id":"te","content":"ok"}]}})"
										  "\n" };
		const auto counted = [](const std::vector<application::agent_protocol_event>& aEvents, const application::relaxed_check aCheck) {
			return std::ranges::count_if(aEvents, [aCheck](const application::agent_protocol_event& aEvent) { return aEvent.Kind == application::agent_protocol_event_kind::check_relaxed && aEvent.Text == application::relaxed_check_name(aCheck); });
		};
		const auto named = [](const std::vector<application::agent_protocol_event>& aEvents) {
			auto items = std::vector<std::pair<std::string, std::string>>{ };
			for (const auto& event : aEvents) {
				if (event.Kind == application::agent_protocol_event_kind::tool_activity) {
					items.emplace_back(event.Text, event.Item);
				}
			}
			return items;
		};
		const auto answered = [](const std::vector<application::agent_protocol_event>& aEvents) {
			auto text = std::string{ };
			for (const auto& event : aEvents) {
				if (event.Kind == application::agent_protocol_event_kind::output) {
					text += event.Text;
				}
			}
			return text;
		};
		{
			// AC1, read-only: init loads an edit tool and an MCP server, and
			// the run uses the edit tool.
			const auto init   = std::string{ R"({"type":"system","subtype":"init","session_id":"s","tools":["Read","Grep","Glob","Bash","Edit"],"mcp_servers":[{"name":"github"}],"plugins":[]})"
											 "\n" };
			auto       strict = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, false, application::agent_launch_purpose::conversation, true };
			const auto ended  = strict.push(init);
			expect(!ended && ended.error() == application::agent_protocol_failure::tool_refused, "AC2 strict, the extra tool in init still ends the run");
			auto       open = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, false, application::agent_launch_purpose::conversation, true, relaxed };
			const auto read = open.push(init + edit + edited + answer);
			expect(read.has_value() && open.finish().has_value(), "AC1 relaxed, a read-only run whose init loads more and that uses a tool outside the list finishes");
			expect(read && named(*read) == std::vector<std::pair<std::string, std::string>>{ { "Init", "(not stopped, strict run checks off) loaded tools Edit; 1 MCP server" }, { "Edit", "(not stopped, strict run checks off) " } },
				   "the transcript names what init loaded and the tool it used");
			expect(read && counted(*read, application::relaxed_check::init) == 1 && counted(*read, application::relaxed_check::tool) == 1 && answered(*read) == "done", "each is counted and the run answers");
			const auto transcript = application::tour_transcript_of(named(read.value_or(std::vector<application::agent_protocol_event>{ })), "/w");
			expect(transcript.size() == 2U && transcript[0].Note == core::tour_transcript_note::not_stopped && transcript[0].Text == "loaded tools Edit; 1 MCP server" && transcript[1].Note == core::tour_transcript_note::not_stopped,
				   "the transcript entries are noted as not stopped");
		}
		{
			// AC1, writing: init loads a tool, the answer holds a tool use
			// and its result, and only the text becomes the answer.
			const auto init   = std::string{ R"({"type":"system","subtype":"init","session_id":"s","tools":["Edit"],"mcp_servers":[],"plugins":[]})"
											 "\n" };
			auto       strict = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, true };
			expect(!strict.push(init), "AC2 strict, a writing init with a tool still ends the run");
			auto blockStrict = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, true };
			expect(!blockStrict.push(std::string{ R"({"type":"system","subtype":"init","session_id":"s","tools":[],"mcp_servers":[],"plugins":[]})" } + "\n" + edit), "AC2 strict, a tool use in a writing answer still ends the run");
			auto       open = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, true, application::agent_launch_purpose::conversation, false, relaxed };
			const auto read = open.push(init + edit + edited + answer);
			expect(read.has_value() && open.finish().has_value(), "AC1 relaxed, the writing run finishes");
			expect(read && counted(*read, application::relaxed_check::init) == 1 && counted(*read, application::relaxed_check::block) == 1 && answered(*read) == "done", "init and the block are counted, and only text is the answer");
			expect(read && named(*read).size() == 2U && named(*read)[1].first == "Edit", "the transcript names the tool it used");
			auto payload = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json, true, application::agent_launch_purpose::conversation, false, relaxed };
			expect(!payload.push(init + R"({"type":"user","session_id":"s","bprFindings":{},"message":{"role":"user","content":[]}})" + "\n"), "relaxed, a payload outside the result is still refused");
		}
		{
			auto diagnosis    = application::agent_run_diagnosis{ .Protocol = core::agent_protocol::claude_stream_json, .Outcome = application::agent_run_outcome::success, .ExitCode = 0, .StandardOutputBytes = 10U };
			diagnosis.Relaxed = std::array<std::uint64_t, application::relaxed_check_count>{ 1U, 2U, 0U, 0U };
			expect(application::describe(diagnosis) == "protocol=claude_stream_json outcome=success exit=0 stdout_bytes=10 stderr_bytes=0 relaxed=on relaxed_init=1 relaxed_tool=2 relaxed_block=0 relaxed_skill=0", "the diagnostic says relaxed=on with counts, never content");
			expect(application::parse_agent_run_diagnosis(application::describe(diagnosis)) == std::optional{ diagnosis }, "and reads back exactly");
			expect(!application::parse_agent_run_diagnosis("protocol=claude_stream_json stdout_bytes=1 stderr_bytes=0 relaxed_init=1"), "a count without relaxed=on is refused");
		}
	}

	void test_claude_decoder_reads_a_current_transcript()
	{
		const auto file     = std::string(90U * 1024U, 'x');
		const auto toolLine = R"({"type":"user","message":{"role":"user","content":[{"tool_use_id":"t1","type":"tool_result","content":")" + file + R"("}]},"session_id":"s","tool_use_result":{"file":{"content":")" + file + "\"}}}\n";
		const auto preamble = std::string{ "Wrapper banner: using the configured gateway\n\n" }
			+ R"({"type":"system","subtype":"hook_started","hook_id":"h","session_id":"s"})" + "\n"
			+ R"({"type":"system","subtype":"init","session_id":"s","model":"claude-sonnet-5-5","claude_code_version":"2.1.310","tools":["Read"],"skills":[],"startup_timing":{"total_ms":1}})" + "\n"
			+ R"({"type":"system","subtype":"init","session_id":"s","model":"claude-sonnet-5-5","claude_code_version":"2.1.310"})" + "\n"
			+ R"({"type":"user","message":{"role":"user","content":"<local-command-stdout>note</local-command-stdout>"},"session_id":"s"})" + "\n"
			+ R"({"type":"system","subtype":"thinking_tokens","tokens":3,"session_id":"s"})" + "\n"
			+ R"({"type":"stream_event","event":{"type":"message_delta"},"session_id":"s"})" + "\n"
			+ R"({"type":"tool_progress","tool_use_id":"t1"})" + "\n"
			+ R"({"type":"assistant","session_id":"s","message":{"id":"m0","role":"assistant","model":"claude-sonnet-5-5","content":[{"type":"thinking","thinking":"t","signature":"x"},{"type":"tool_use","id":"t1","name":"Read","input":{}}]}})" + "\n";
		const auto ending = std::string{ R"({"type":"assistant","session_id":"s","message":{"id":"m1","role":"assistant","model":"claude-sonnet-5-5","content":[{"type":"text","text":"answer"}]}})" } + "\n"
			+ R"({"type":"system","subtype":"post_turn_summary","session_id":"s"})" + "\n"
			+ R"({"type":"result","subtype":"success","is_error":false,"session_id":"s","result":"answer"})" + "\n"
			+ R"({"type":"system","subtype":"task_summary","session_id":"s"})" + "\n"
			+ R"({"type":"rate_limit_event","session_id":"s","rate_limit_info":{}})" + "\n";
		auto decoder = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json };
		auto pushed  = decoder.push(preamble);
		// A tool-result line arrives over many reads, as it does from a pipe.
		for (auto copy = 0; pushed && copy < 8; ++copy) {
			for (std::size_t offset = 0U; pushed && offset < toolLine.size(); offset += 16U * 1024U) {
				pushed = decoder.push(std::string_view{ toolLine }.substr(offset, 16U * 1024U));
			}
		}
		if (pushed) {
			pushed = decoder.push(ending);
		}
		const auto finished = pushed ? decoder.finish() : std::expected<std::vector<application::agent_protocol_event>, application::agent_protocol_failure>{ std::unexpect, pushed.error() };
		expect(pushed && finished && decoder.assistant_items() == std::vector<std::string>{ "answer" } && decoder.rejected_line().empty()
				   && decoder.pushed_bytes() > application::maximum_agent_stdout_bytes,
			   "banner and blank lines, unknown events, string user content and tool results past 64 KiB a line and 1 MiB in all are read past");
		expect(decoder.metadata().ProtocolReported.size() == 2U, "only init and assistant frames report runtime facts");

		const auto refused = [](const std::string& aFrames) {
			auto       refusing = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json };
			const auto result   = refusing.push(aFrames);
			return std::pair{ result ? std::optional<application::agent_protocol_failure>{ } : std::optional{ result.error() }, refusing.rejected_line() };
		};
		const auto init           = std::string{ R"({"type":"system","subtype":"init","session_id":"s"})" } + "\n";
		const auto [broken, line] = refused(init + R"({"type":"assistant","session_id":"s","message":)" + "\n");
		expect(broken == application::agent_protocol_failure::malformed_frame && line == R"({"type":"assistant","session_id":"s","message":)",
			   "a line that begins as JSON and does not parse is still refused, and kept for the log");
		const auto [otherSession, otherLine] = refused(init + R"({"type":"system","subtype":"task_summary","session_id":"other"})" + "\n");
		expect(otherSession == application::agent_protocol_failure::malformed_frame && !otherLine.empty(), "an event under another session is refused");
		const auto [payload, payloadLine] = refused(init + R"({"type":"tool_progress","session_id":"s","bprFindings":{}})" + "\n");
		expect(payload == application::agent_protocol_failure::malformed_frame, "a payload outside the result is refused whatever frame carries it");
		const auto [secondInit, secondLine] = refused(init + R"({"type":"system","subtype":"init","session_id":"other"})" + "\n");
		expect(secondInit == application::agent_protocol_failure::malformed_frame, "an init under another session is refused");

		auto huge     = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json };
		auto overflow = huge.push(init);
		for (std::size_t written = 0U; overflow && written <= application::maximum_claude_frame_bytes; written += 1024U * 1024U) {
			overflow = huge.push(std::string(1024U * 1024U, 'y'));
		}
		expect(!overflow && overflow.error() == application::agent_protocol_failure::frame_too_large && huge.rejected_line().size() == application::maximum_agent_rejected_line_bytes,
			   "Claude's own line bound still holds, and keeps only the line's bounded start");
	}

	/// [[BPR-1827]]. An agent run diagnostic line names enums and counts only,
	/// and the reader takes exactly what the writer writes.
	void test_agent_run_diagnosis_round_trips_exactly()
	{
		const auto ended = application::agent_run_diagnosis{ .Protocol = core::agent_protocol::claude_stream_json, .Outcome = application::agent_run_outcome::protocol_failure, .Failure = application::agent_protocol_failure::frame_too_large, .ExitCode = 0, .StandardOutputBytes = 223211U, .StandardErrorBytes = 0U };
		const auto text  = application::describe(ended);
		expect(text == "protocol=claude_stream_json outcome=protocol_failure failure=frame_too_large exit=0 stdout_bytes=223211 stderr_bytes=0", "an ended line names its cause and counts");
		expect(application::parse_agent_run_diagnosis(text) == std::optional{ ended }, "an ended line reads back exactly");
		const auto writing = application::agent_run_diagnosis{ .Protocol = core::agent_protocol::claude_stream_json, .Outcome = application::agent_run_outcome::success, .ExitCode = 0, .StandardOutputBytes = 1716U, .StandardErrorBytes = 0U, .Plugins = "cc-plugin-sec-default@builtin,+2" };
		expect(application::describe(writing) == "protocol=claude_stream_json outcome=success exit=0 stdout_bytes=1716 stderr_bytes=0 plugins=cc-plugin-sec-default@builtin,+2", "[[BPR-1891]] a writing run names the plugins its Claude loaded");
		expect(application::parse_agent_run_diagnosis(application::describe(writing)) == std::optional{ writing }, "a line naming plugins reads back exactly");
		auto remembering       = writing;
		remembering.AutoMemory = true;
		expect(application::describe(remembering) == "protocol=claude_stream_json outcome=success exit=0 stdout_bytes=1716 stderr_bytes=0 plugins=cc-plugin-sec-default@builtin,+2 memory=on",
			   "[[BPR-1896]] a writing run whose Claude reported an auto-memory folder reads memory=on");
		expect(application::parse_agent_run_diagnosis(application::describe(remembering)) == std::optional{ remembering }, "a line reading memory=on reads back exactly");
		auto thinking     = remembering;
		thinking.Thinking = true;
		expect(application::describe(thinking) == "protocol=claude_stream_json outcome=success exit=0 stdout_bytes=1716 stderr_bytes=0 plugins=cc-plugin-sec-default@builtin,+2 memory=on thinking=on",
			   "[[BPR-1899]] a writing run whose Claude wrote a thinking block reads thinking=on");
		expect(application::parse_agent_run_diagnosis(application::describe(thinking)) == std::optional{ thinking }, "a line reading thinking=on reads back exactly");
		// [[BPR-1912]] AC5. A read-only run counts the commands that ran
		// outside the list, zero included, and never names them.
		auto readOnly        = ended;
		readOnly.OutsideList = 2U;
		expect(application::describe(readOnly) == "protocol=claude_stream_json outcome=protocol_failure failure=frame_too_large exit=0 stdout_bytes=223211 stderr_bytes=0 outside_list=2", "a read-only run carries outside_list=N");
		expect(application::parse_agent_run_diagnosis(application::describe(readOnly)) == std::optional{ readOnly }, "a line reading outside_list reads back exactly");
		readOnly.OutsideList = 0U;
		expect(application::describe(readOnly).ends_with(" outside_list=0"), "and outside_list=0 when none ran");
		for (const auto* bad : { "protocol=claude_stream_json stdout_bytes=1 stderr_bytes=0 outside_list=awk", "protocol=claude_stream_json stdout_bytes=1 stderr_bytes=0 outside_list=" }) {
			expect(!application::parse_agent_run_diagnosis(bad), "an outside_list token that is not a count is refused");
		}
		for (const auto* bad : { "protocol=claude_stream_json stdout_bytes=1 stderr_bytes=0 thinking=off", "protocol=claude_stream_json stdout_bytes=1 stderr_bytes=0 thinking=x", "protocol=claude_stream_json stdout_bytes=1 stderr_bytes=0 thinking=on memory=on" }) {
			expect(!application::parse_agent_run_diagnosis(bad), "a thinking token describe would not write is refused");
		}
		for (const auto* bad : { "protocol=claude_stream_json stdout_bytes=1 stderr_bytes=0 memory=/Users/x", "protocol=claude_stream_json stdout_bytes=1 stderr_bytes=0 memory=off", "protocol=claude_stream_json stdout_bytes=1 stderr_bytes=0 memory=on plugins=a" }) {
			expect(!application::parse_agent_run_diagnosis(bad), "a memory token describe would not write is refused");
		}
		for (const auto* bad : { "protocol=claude_stream_json stdout_bytes=1 stderr_bytes=0 plugins=/Users/x", "protocol=claude_stream_json stdout_bytes=1 stderr_bytes=0 plugins=a,,b", "protocol=claude_stream_json stdout_bytes=1 stderr_bytes=0 plugins=" }) {
			expect(!application::parse_agent_run_diagnosis(bad), "a plugin list that is not plain tokens is refused");
		}
		const auto started = application::agent_run_diagnosis{ .Protocol = core::agent_protocol::codex_jsonl_exec };
		expect(application::parse_agent_run_diagnosis(application::describe(started)) == std::optional{ started }, "a started line reads back exactly");
		for (const auto* bad : { "protocol=claude_stream_json stdout_bytes=1 stderr_bytes=0 prompt=hello", "protocol=claude_stream_json outcome=protocol_failure failure=/Users/x stdout_bytes=1 stderr_bytes=0",
								 "protocol=unknown stdout_bytes=1 stderr_bytes=0", "stdout_bytes=1 stderr_bytes=0 protocol=claude_stream_json", "protocol=claude_stream_json stdout_bytes=01 stderr_bytes=0" }) {
			expect(!application::parse_agent_run_diagnosis(bad), "a line describe would not write is refused");
		}
		for (std::size_t index = 0U; index < application::agent_protocol_failure_count; ++index) {
			const auto named = application::name(static_cast<application::agent_protocol_failure>(index));
			expect(named != "unknown" && !named.empty(), "every protocol failure has a stable name");
		}
	}

	void test_run_correlation_keeps_stale_facts_without_misattribution()
	{
		const auto admittedSession = session();
		auto       result          = application::agent_run_result{ .Session = admittedSession.Id, .Outcome = application::agent_run_outcome::success, .Run = core::agent_run_id{ 71 }, .Metadata = { .Requested = { "requested", "high" }, .ProtocolReported = { { .Basis = "field", .Settings = { "reported", "low" } } } } };
		result.ProvenanceConflicts = *core::inspect_runtime_metadata(result.Metadata);
		auto changed               = admittedSession.Binding;
		changed.HeadOid            = commit(9);
		const auto stale           = application::finalize_agent_run(result, admittedSession, changed, result.Run);
		expect(stale.Outcome == application::agent_run_outcome::stale_result && stale.Metadata == result.Metadata
				   && stale.ProvenanceConflicts == result.ProvenanceConflicts,
			   "navigation staleness preserves exact original-run facts");
		const auto wrongRun = application::finalize_agent_run(result, admittedSession, admittedSession.Binding, core::agent_run_id{ 72 });
		expect(wrongRun.Outcome == application::agent_run_outcome::stale_result && wrongRun.Metadata == core::agent_runtime_metadata{ }
				   && wrongRun.ProvenanceConflicts.empty(),
			   "wrong run cannot attribute another invocation's facts");
		result.Outcome       = application::agent_run_outcome::cancelled;
		const auto cancelled = application::finalize_agent_run(result, admittedSession, changed, result.Run);
		expect(cancelled.Outcome == application::agent_run_outcome::cancelled && cancelled.Metadata == result.Metadata,
			   "cancel remains cancel even when head changed");
	}

	void test_full_encoded_input_budget_and_private_raw_budget()
	{
		for (const auto protocol : { core::agent_protocol::codex_app_server, core::agent_protocol::codex_jsonl_exec,
									 core::agent_protocol::claude_stream_json, core::agent_protocol::external_terminal }) {
			auto       supplement      = built_supplement();
			const auto selectedProfile = profile(protocol);
			auto       options         = admitted_options(selectedProfile, supplement, { std::string(1024 * 1024, 'x'), std::string(1024 * 1024, 'y') });
			const auto full            = application::build_agent_launch(selectedProfile, supplement, reader(), options);
			expect(full.has_value(), "exact 2 MiB selected raw body set admitted with complete identities");
			options = admitted_options(selectedProfile, supplement, { std::string(1024 * 1024, 'x'), std::string(1024 * 1024, 'y'), "z" });
			expect(!application::build_agent_launch(selectedProfile, supplement, reader(), options), "raw 2 MiB plus one refuses without truncation");
			options            = admitted_options(selectedProfile, supplement, { std::string(1024 * 1024, '\x01'), std::string(1024 * 1024, '\x01') });
			const auto escaped = application::build_agent_launch(selectedProfile, supplement, reader(), options);
			const bool json    = protocol == core::agent_protocol::codex_app_server || protocol == core::agent_protocol::claude_stream_json;
			expect(escaped.has_value() != json, "JSON expansion exceeds wire ceiling despite raw source eligibility");
			supplement.PullRequestUrl = std::string(application::maximum_agent_input_bytes, 'x');
			expect(!application::build_agent_launch(selectedProfile, supplement, reader()), "whole supplement and wrapper included in launch bound");
		}
		auto external = application::agent_launch_request{ .Protocol = core::agent_protocol::external_terminal, .Input = std::string(application::maximum_agent_input_bytes, 'x') };
		expect(application::admit_agent_input(external) == application::maximum_agent_input_bytes, "process boundary accepts exact 8 MiB wire");
		external.Input += 'x';
		expect(!application::admit_agent_input(external), "process boundary refuses one excess wire byte");
		auto       app     = application::agent_launch_request{ .Protocol = core::agent_protocol::codex_app_server, .Input = "init", .DeferredContext = "context" };
		const auto initial = *application::admit_agent_input(app);
		app.DeferredContext.append(application::maximum_agent_input_bytes - initial, 'x');
		expect(application::admit_agent_input(app) == application::maximum_agent_input_bytes, "App Server reserves bounded remote identity and every follow-up once");
		app.DeferredContext += 'x';
		expect(!application::admit_agent_input(app), "App Server combined handshake/context/follow-ups excess refuses");
		app.DeferredContext = "context";
		expect(!application::build_agent_protocol_followup(app, { .Kind = application::agent_protocol_event_kind::context_channel_ready, .Text = std::string(1025, 't') }), "oversized late thread identity refuses before context write");
	}

	/// [[BPR-2007]], [[BPR-2008]], RFC-BPR-0104 AC01, AC04, AC06. A granted
	/// Agent tab turn carries exactly the narrow allowance; with none it
	/// launches as before; tour and writing runs never take one.
	void test_the_grant_crosses_exactly()
	{
		const auto folder  = std::string{ "/data/bpr-agent-scratch-v1/0123abcd" };
		const auto ws      = std::string{ "/data/agent workspaces/w1" };
		auto       scratch = application::agent_launch_grant{ .ScratchFolder = folder };
		const auto none    = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { });
		const auto claude  = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .Grant = scratch });
		expect(none && claude, "both launch");
		const auto has = [](const auto& aLaunch, const std::string& aArgument) { return std::ranges::contains(aLaunch->Arguments, aArgument); };
		expect(!has(none, "--add-dir") && !has(none, "--allowedTools") && none->Arguments.size() + 0U < claude->Arguments.size(), "off: no allowance at all");
		// RFC-BPR-0104 AC11 (amended 2026-11-19). `-p`, then the grant's
		// options, which take several values, each closed by the next.
		// [[BPR-2467]]. The folder is one argument: a wrapper that starts
		// Claude in a separate `--add-dir PATH` leaves this one alone.
		auto expected = std::vector<std::string>{ "-p", "--add-dir=" + folder, "--allowedTools", "Write(/" + folder + "/**)", "Edit(/" + folder + "/**)" };
		for (const auto runner : application::claude_scratch_runners) {
			expected.push_back("Bash(" + std::string{ runner } + " " + folder + "/*)");
		}
		// Re-review N5: the parent-step denial names the runners only, so it
		// rides the scratch grant and never a build program's arguments.
		expected.emplace_back("--disallowedTools");
		for (const auto runner : application::claude_scratch_runners) {
			expected.push_back("Bash(" + std::string{ runner } + " */..*)");
		}
		expected.emplace_back("WebSearch,WebFetch");
		expect(none->Arguments.size() >= 3U && none->Arguments[0] == "-p" && none->Arguments[1] == "--disallowedTools" && none->Arguments[2] == "WebSearch,WebFetch", "off: -p and default web search denial come first");
		expected.insert(expected.end(), std::next(none->Arguments.begin(), 3), none->Arguments.end());
		expect(claude->Arguments == expected, "Claude: the folder, write and edit under it, running files in it with an interpreter, and no parent step; nothing else");
		// Review finding 2 (2026-11-11): no rule runs a file directly or
		// changes a mode; both matched commands that wrote the workspace.
		expect(!has(claude, "Bash(" + folder + "/*)") && !has(claude, "Bash(chmod +x " + folder + "/*)"), "no direct run and no chmod rule");
		const auto told = std::string{ claude->Input.begin(), claude->Input.end() };
		expect(told.find("scratch_folder") != std::string::npos && told.find(folder) != std::string::npos, "Claude is told its folder");
		expect(claude->Grant == std::optional{ scratch }, "the launch records its grant");

		scratch.ScratchFull = true;
		const auto full     = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .Grant = scratch });
		expect(full && !has(full, "Write(/" + folder + "/**)") && std::string{ full->Input.begin(), full->Input.end() }.find("may not write") != std::string::npos,
			   "AC03: a full folder gives no write allowance, and the agent is told why");
		// Re-review N6: a turn starting full is not watched, so Claude (whose
		// scripts are not confined) gets no run rule there: only reading.
		expect(has(full, "--add-dir=" + folder) && !has(full, "--add-dir") && !has(full, "Bash(python3 " + folder + "/*)") && !has(full, "--allowedTools") && !has(full, "Bash(python3 */..*)"), "full: Claude reads the folder only");

		const auto codexNone = application::build_agent_launch(profile(core::agent_protocol::codex_app_server), built_supplement(), reader(), { });
		const auto codex     = application::build_agent_launch(profile(core::agent_protocol::codex_app_server), built_supplement(), reader(), { .Grant = application::agent_launch_grant{ .ScratchFolder = folder }, .PullRequestCheckout = { ws } });
		expect(codexNone && codex && codexNone->Arguments == std::vector<std::string>{ "app-server", "-c", "mcp_servers={}", "-c", "tools.web_search=false", "-c", "web_search=\"disabled\"", "-c", "features.apps=false" }, "Codex off: MCP and web search off");
		expect(codex->Arguments
				   == std::vector<std::string>{ "app-server", "-c", "projects={\"" + ws + "\"={trust_level=\"untrusted\"}}", "-c", "mcp_servers={}", "-c", "tools.web_search=false", "-c", "web_search=\"disabled\"", "-c", "features.apps=false", "-c",
												"permissions.betterpullreview_grant.filesystem={\":root\"=\"read\",\"" + folder + "\"=\"write\"}", "-c",
												"default_permissions=\"betterpullreview_grant\"", "-c", "approval_policy=\"never\"" },
			   "Codex: a profile that reads everything and writes only the folder, network unset (off)");
		const auto builds = application::build_agent_launch(profile(core::agent_protocol::codex_jsonl_exec), built_supplement(), reader(), { .Grant = application::agent_launch_grant{ .ScratchFolder = folder, .BuildWorkspace = ws }, .PullRequestCheckout = { ws } });
		expect(builds && builds->Arguments.back() == "-" && has(builds, "permissions.betterpullreview_grant.filesystem={\":root\"=\"read\",\"" + folder + "\"=\"write\",\"" + ws + "\"=\"write\",\":tmpdir\"=\"write\"}"),
			   "AC04: builds add the disposable checkout and the temporary folder, before exec's stdin marker");
		const auto claudeBuilds = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .Grant = application::agent_launch_grant{ .BuildWorkspace = ws }, .PullRequestCheckout = { ws } });
		expect(claudeBuilds && has(claudeBuilds, "Bash(cmake:*)") && has(claudeBuilds, "Bash(ctest:*)") && std::ranges::none_of(claudeBuilds->Arguments, [](const std::string& aArgument) { return aArgument.starts_with("--add-dir"); }) && !has(claudeBuilds, "Bash(python3 */..*)"), "Claude builds: the build programs only, and `cmake ../..` is not denied (re-review N5)");
		const auto both = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .Grant = application::agent_launch_grant{ .ScratchFolder = folder, .BuildWorkspace = ws }, .PullRequestCheckout = { ws } });
		expect(both && has(both, "Bash(cmake:*)") && has(both, "Bash(python3 */..*)") && !has(both, "Bash(*/..*)"), "both: the denial still names only the runners");
		scratch.ScratchFull     = false;
		scratch.ScratchLimitMiB = 64U;
		const auto limited      = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .Grant = scratch });
		expect(limited && std::string{ limited->Input.begin(), limited->Input.end() }.find("64 MiB") != std::string::npos, "the agent is told the limit as set");

		// AC06: tour and writing runs never take a grant; a plain-text harness neither.
		const auto grant = application::agent_launch_grant{ .ScratchFolder = folder };
		expect(!application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .ReadOnlyTools = true, .Grant = grant }), "a read-only tour run refuses a grant");
		expect(!application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .WritingOnly = true, .Grant = grant }), "a tool-free run refuses a grant");
		expect(!application::build_agent_launch(profile(core::agent_protocol::external_terminal), built_supplement(), reader(), { .Grant = grant }), "the plain-text harness refuses a grant");
		expect(!application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .Grant = application::agent_launch_grant{ .ScratchFolder = "/Library/Application Support/x" } }),
			   "a folder a rule cannot name is refused");
		expect(!application::valid_agent_grant_path("relative/x") && application::valid_agent_build_path("/a b/c"), "path rules");
		// Review finding 8: a glob character would widen the rule it is named in.
		for (const auto* const path : { "/d/*", "/d/a?", "/d/[a]", "/d/{a,b}", "/d/x]" }) {
			expect(!application::valid_agent_grant_path(path), "a glob character is refused");
		}
	}

	// [[BPR-2307]] (owner, 2026-11-19: "Sure"). A custom Codex agent that
	// relies on its launcher's sandbox: a granted run turns Codex's own
	// sandbox off instead of passing the grant profile, and keeps no
	// approvals, MCP off and the checkout untrusted; a read-only run stays
	// read-only.
	void test_codex_relies_on_the_launchers_sandbox()
	{
		const auto folder    = std::string{ "/data/bpr-agent-scratch-v1/0123abcd" };
		const auto ws        = std::string{ "/data/agent workspaces/w1" };
		const auto untrusted = "projects={\"" + ws + "\"={trust_level=\"untrusted\"}}";
		const auto grant     = application::agent_launch_grant{ .ScratchFolder = folder, .BuildWorkspace = ws };
		const auto off       = [](const std::string& aArgument) { return aArgument.find("danger-full-access") != std::string::npos; };
		const auto profiled  = [](const std::string& aArgument) { return aArgument.starts_with("default_permissions=") || aArgument.starts_with("permissions."); };

		const auto exec = application::build_agent_launch(profile(core::agent_protocol::codex_jsonl_exec), built_supplement(), reader(),
														  { .Grant = grant, .RelyOnLauncherSandbox = true, .PullRequestCheckout = { ws } });
		expect(exec.has_value(), "exec launches");
		expect(!std::ranges::search(exec->Arguments, std::vector<std::string>{ "--sandbox", "danger-full-access", "-c", "approval_policy=\"never\"" }).empty(), "exec: Codex's own sandbox off, approvals never");
		expect(std::ranges::none_of(exec->Arguments, profiled), "exec: no grant profile");
		expect(std::ranges::contains(exec->Arguments, untrusted) && std::ranges::contains(exec->Arguments, std::string{ "mcp_servers={}" }) && exec->Arguments.back() == "-", "exec: untrusted checkout, MCP off, stdin");
		expect(exec->Grant == std::optional{ grant } && std::string{ exec->Input.begin(), exec->Input.end() }.find(folder) != std::string::npos, "the agent is still told its folder");

		const auto app = application::build_agent_launch(profile(core::agent_protocol::codex_app_server), built_supplement(), reader(),
														 { .Grant = grant, .RelyOnLauncherSandbox = true, .PullRequestCheckout = { ws } });
		expect(app && app->Arguments == std::vector<std::string>{ "app-server", "-c", untrusted, "-c", "mcp_servers={}", "-c", "tools.web_search=false", "-c", "web_search=\"disabled\"", "-c", "features.apps=false", "-c", "sandbox_mode=\"danger-full-access\"", "-c", "approval_policy=\"never\"" },
			   "App Server: the same as configuration, nothing else changed");

		// Off (the default), the grant profile as before.
		const auto kept = application::build_agent_launch(profile(core::agent_protocol::codex_jsonl_exec), built_supplement(), reader(), { .Grant = grant, .PullRequestCheckout = { ws } });
		expect(kept && std::ranges::none_of(kept->Arguments, off) && std::ranges::any_of(kept->Arguments, profiled), "off: the grant profile, Codex's sandbox on");

		// Read-only runs keep `--sandbox read-only`: the audit saw it hold
		// inside the launcher's.
		const auto tour = application::build_agent_launch(profile(core::agent_protocol::codex_jsonl_exec), built_supplement(), reader(), { .ReadOnlyTools = true, .RelyOnLauncherSandbox = true, .PullRequestCheckout = { ws } });
		expect(tour && !std::ranges::search(tour->Arguments, std::vector<std::string>{ "--sandbox", "read-only" }).empty() && std::ranges::none_of(tour->Arguments, off), "read-only stays read-only");
		const auto appTour = application::build_agent_launch(profile(core::agent_protocol::codex_app_server), built_supplement(), reader(), { .ReadOnlyTools = true, .RelyOnLauncherSandbox = true, .PullRequestCheckout = { ws } });
		expect(appTour && std::ranges::none_of(appTour->Arguments, off), "and on the App Server");

		// Nothing granted: nothing turned off.
		const auto plain = application::build_agent_launch(profile(core::agent_protocol::codex_jsonl_exec), built_supplement(), reader(), { .RelyOnLauncherSandbox = true });
		expect(plain && std::ranges::none_of(plain->Arguments, off), "no grant: Codex keeps its own configuration");

		// Only Codex.
		expect(application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .Grant = application::agent_launch_grant{ .ScratchFolder = folder }, .RelyOnLauncherSandbox = true }).error()
				   == application::agent_launch_failure::invalid_profile,
			   "Claude refuses it");
	}

	// RFC-BPR-0104, third review round F1 (2026-11-11, Codex 0.167.0 and
	// Claude Code 2.1.319, live): in a checkout made from the pull request,
	// Codex wrote `trust_level = "trusted"` for it into the reviewer's
	// configuration and ran the checkout's `mcp_servers` outside its
	// sandbox, and Claude ran the checkout's hooks and MCP servers. The
	// pull request's own agent settings are never loaded there.
	void test_the_pull_requests_own_settings_never_load()
	{
		const auto ws        = std::string{ "/data/agent workspaces/w1" };
		const auto canonical = std::string{ "/private/data/agent workspaces/w1" };
		const auto folder    = std::string{ "/data/bpr-agent-scratch-v1/0123abcd" };
		const auto has       = [](const auto& aLaunch, const std::string& aArgument) { return std::ranges::contains(aLaunch->Arguments, aArgument); };
		const auto untrusted = "projects={\"" + ws + "\"={trust_level=\"untrusted\"},\"" + canonical + "\"={trust_level=\"untrusted\"}}";
		for (const auto protocol : { core::agent_protocol::codex_app_server, core::agent_protocol::codex_jsonl_exec }) {
			const auto plain = application::build_agent_launch(profile(protocol), built_supplement(), reader(), { .PullRequestCheckout = { ws, canonical } });
			expect(plain && has(plain, untrusted), "Codex in a pull request's checkout: both paths untrusted, with no grant too");
			const auto tour = application::build_agent_launch(profile(protocol), built_supplement(), reader(), { .ReadOnlyTools = true, .PullRequestCheckout = { ws } });
			expect(tour && has(tour, "projects={\"" + ws + "\"={trust_level=\"untrusted\"}}"), "and on a read-only tour run");
			const auto own = application::build_agent_launch(profile(protocol), built_supplement(), reader(), { });
			expect(own && std::ranges::none_of(own->Arguments, [](const std::string& aArgument) { return aArgument.starts_with("projects="); }), "the reviewer's own checkout keeps their settings");
			// A Codex grant without the checkout named untrusted never launches.
			expect(!application::build_agent_launch(profile(protocol), built_supplement(), reader(), { .Grant = application::agent_launch_grant{ .ScratchFolder = folder } }), "a Codex scratch grant needs it");
			expect(!application::build_agent_launch(profile(protocol), built_supplement(), reader(), { .Grant = application::agent_launch_grant{ .BuildWorkspace = ws } }), "a Codex build grant needs it");
			const auto granted = application::build_agent_launch(profile(protocol), built_supplement(), reader(), { .Grant = application::agent_launch_grant{ .BuildWorkspace = ws }, .PullRequestCheckout = { ws, canonical } });
			expect(granted && has(granted, untrusted) && has(granted, "default_permissions=\"betterpullreview_grant\""), "a Codex build grant with it launches, the checkout untrusted");
		}
		const auto claude = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .PullRequestCheckout = { ws } });
		expect(claude && !std::ranges::search(claude->Arguments, std::vector<std::string>{ "--setting-sources", "user" }).empty(), "Claude in a pull request's checkout reads only the user's settings");
		const auto claudeOwn = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { });
		expect(claudeOwn && !has(claudeOwn, "--setting-sources"), "and in the reviewer's own checkout, all of theirs");
		const auto claudeTour = application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .ReadOnlyTools = true, .PullRequestCheckout = { ws } });
		expect(claudeTour && has(claudeTour, "--setting-sources"), "a Claude tour run in it too");
		// A build grant names only that checkout.
		expect(!application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .Grant = application::agent_launch_grant{ .BuildWorkspace = ws } }), "a Claude build grant needs it");
		expect(!application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .Grant = application::agent_launch_grant{ .BuildWorkspace = ws }, .PullRequestCheckout = { "/elsewhere" } }), "and builds only in it");
		expect(application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .Grant = application::agent_launch_grant{ .ScratchFolder = folder } }).has_value(), "a Claude scratch grant in the reviewer's own checkout is unchanged");
		expect(!application::build_agent_launch(profile(core::agent_protocol::claude_stream_json), built_supplement(), reader(), { .PullRequestCheckout = { "" } }), "an empty checkout path is refused");
		// The value is TOML: quotes, backslashes and control characters escaped; one entry per path.
		expect(application::codex_untrusted_project_argument(std::vector<std::string>{ "/a\"b\\c\nd", "/a\"b\\c\nd" }) == "projects={\"/a\\\"b\\\\c\\u000Ad\"={trust_level=\"untrusted\"}}", "escaped, and a repeated path named once");
	}
} // namespace

namespace {
	/// [[BPR-2305]]. Every event of `aKind` the decoder gives for a whole
	/// stream, or its failure.
	[[nodiscard]] auto decode_codex_stream(const std::string_view aStream) -> std::expected<std::vector<application::agent_protocol_event>, application::agent_protocol_failure>
	{
		auto decoder = application::agent_protocol_decoder{ core::agent_protocol::codex_jsonl_exec };
		auto events  = decoder.push(aStream);
		if (!events) {
			return std::unexpected(events.error());
		}
		const auto trailing = decoder.finish();
		if (!trailing) {
			return std::unexpected(trailing.error());
		}
		events->insert(events->end(), trailing->begin(), trailing->end());
		return events;
	}

	[[nodiscard]] auto events_of(const std::vector<application::agent_protocol_event>& aEvents, const application::agent_protocol_event_kind aKind) -> std::vector<application::agent_protocol_event>
	{
		auto kept = std::vector<application::agent_protocol_event>{ };
		std::ranges::copy_if(aEvents, std::back_inserter(kept), [aKind](const application::agent_protocol_event& aEvent) { return aEvent.Kind == aKind; });
		return kept;
	}

	/// [[BPR-2305]]. A stream shaped like Codex 0.167.2's through a sandbox
	/// launcher (its content invented): two configuration warnings as
	/// `error` items between `thread.started` and `turn.started`. It decodes
	/// to the answer, with the two warnings beside it; a warning in the turn
	/// is read the same way. A turn that fails still fails, warnings or not.
	void test_codex_jsonl_reads_warnings_before_the_turn()
	{
		const auto warned = std::string{
			"{\"type\":\"thread.started\",\"thread_id\":\"thread-41\"}\n"
			"{\"type\":\"item.completed\",\"item\":{\"id\":\"item_0\",\"type\":\"error\",\"message\":\"Codex is ignoring 1 unrecognized configuration setting: `retired_option` in the managed config.\"}}\n"
			"{\"type\":\"item.completed\",\"item\":{\"id\":\"item_1\",\"type\":\"error\",\"message\":\"Codex is ignoring 1 unrecognized configuration setting: `retired_option` in the user config.\"}}\n"
			"{\"type\":\"turn.started\"}\n"
			"{\"type\":\"item.completed\",\"item\":{\"id\":\"item_2\",\"type\":\"agent_message\",\"text\":\"The change renames the cache key.\"}}\n"
			"{\"type\":\"turn.completed\",\"usage\":{\"input_tokens\":10,\"output_tokens\":5}}\n"
		};
		const auto decoded = decode_codex_stream(warned);
		expect(decoded.has_value(), "a stream that starts with warning items decodes");
		const auto outputs  = events_of(*decoded, application::agent_protocol_event_kind::output);
		const auto warnings = events_of(*decoded, application::agent_protocol_event_kind::harness_warning);
		expect(outputs.size() == 1U && outputs.front().Text == "The change renames the cache key.", "to the answer");
		expect(warnings.size() == 2U && warnings[0].Text.find("managed config") != std::string::npos && warnings[1].Text.find("user config") != std::string::npos && warnings[0].Item == "item_0",
			   "with the two warnings, in order");

		const auto inTurn = decode_codex_stream("{\"type\":\"thread.started\",\"thread_id\":\"t\"}\n{\"type\":\"turn.started\"}\n"
												"{\"type\":\"item.completed\",\"item\":{\"id\":\"item_0\",\"type\":\"error\",\"message\":\""
												+ std::string(2000U, 'w') + "\"}}\n"
																			"{\"type\":\"item.completed\",\"item\":{\"id\":\"item_1\",\"type\":\"agent_message\",\"text\":\"done\"}}\n"
																			"{\"type\":\"turn.completed\",\"usage\":{}}\n");
		expect(inTurn && events_of(*inTurn, application::agent_protocol_event_kind::harness_warning).size() == 1U
				   && events_of(*inTurn, application::agent_protocol_event_kind::harness_warning).front().Text.size() == application::maximum_agent_harness_warning_bytes,
			   "a warning in the turn is one too, cut to its bound");

		const auto failed = decode_codex_stream(warned.substr(0U, warned.find("{\"type\":\"item.completed\",\"item\":{\"id\":\"item_2\"")) + "{\"type\":\"turn.failed\",\"error\":{\"message\":\"stream disconnected\"}}\n");
		expect(!failed && failed.error() == application::agent_protocol_failure::remote_failed, "a turn that fails after warnings still fails");
		const auto errored = decode_codex_stream(warned.substr(0U, warned.find("{\"type\":\"item.completed\",\"item\":{\"id\":\"item_2\"")) + "{\"type\":\"error\",\"message\":\"stream error\"}\n");
		expect(!errored && errored.error() == application::agent_protocol_failure::remote_failed, "and a top-level error in the turn still ends it (kept: no recovered stream was captured)");
		const auto other = decode_codex_stream("{\"type\":\"thread.started\",\"thread_id\":\"t\"}\n{\"type\":\"item.completed\",\"item\":{\"id\":\"item_0\",\"type\":\"agent_message\",\"text\":\"early\"}}\n");
		expect(!other && other.error() == application::agent_protocol_failure::malformed_frame, "before the turn only a warning item is read");
		const auto ended = decode_codex_stream("{\"type\":\"thread.started\",\"thread_id\":\"t\"}\n{\"type\":\"item.completed\",\"item\":{\"id\":\"item_0\",\"type\":\"error\",\"message\":\"w\"}}\n");
		expect(!ended, "a stream that ends after its warnings, with no turn, is not an answer");
	}

	/// [[BPR-2305]]. A file change names each path and how it ended; a turn
	/// whose changes all failed is told apart from one that wrote.
	void test_codex_jsonl_names_failed_file_changes()
	{
		const auto stream = std::string{
			"{\"type\":\"thread.started\",\"thread_id\":\"t\"}\n{\"type\":\"turn.started\"}\n"
			"{\"type\":\"item.started\",\"item\":{\"id\":\"item_1\",\"type\":\"file_change\",\"changes\":[{\"path\":\"/work/scratch/notes.txt\",\"kind\":\"add\"}],\"status\":\"in_progress\"}}\n"
			"{\"type\":\"item.completed\",\"item\":{\"id\":\"item_1\",\"type\":\"file_change\",\"changes\":[{\"path\":\"/work/scratch/notes.txt\",\"kind\":\"add\"},{\"path\":\"/work/scratch/plan.md\",\"kind\":\"update\"}],\"status\":\"failed\"}}\n"
			"{\"type\":\"item.completed\",\"item\":{\"id\":\"item_2\",\"type\":\"agent_message\",\"text\":\"I wrote the notes.\"}}\n"
			"{\"type\":\"turn.completed\",\"usage\":{}}\n"
		};
		const auto decoded = decode_codex_stream(stream);
		expect(decoded.has_value(), "a turn with failed file changes still decodes");
		const auto changes = events_of(*decoded, application::agent_protocol_event_kind::file_change_result);
		expect(changes.size() == 2U && changes[0].Text == "/work/scratch/notes.txt" && changes[1].Text == "/work/scratch/plan.md" && changes[0].Item == "failed" && changes[1].Item == "failed",
			   "each path of a failed change, once it ended");

		auto result             = application::agent_run_result{ };
		result.FailedWriteCount = 2U;
		result.FailedWrites     = { "/work/scratch/notes.txt", "/work/scratch/plan.md" };
		expect(application::writes_all_failed(result), "every change failed");
		result.CompletedWriteCount = 1U;
		expect(!application::writes_all_failed(result), "one written path is not that");
		expect(!application::writes_all_failed(application::agent_run_result{ }), "nor is a turn that changed nothing");

		auto diagnosis         = application::agent_run_diagnosis{ .Protocol = core::agent_protocol::codex_jsonl_exec, .Outcome = application::agent_run_outcome::success, .StandardOutputBytes = 10U };
		diagnosis.Warnings     = 2U;
		diagnosis.WritesFailed = 2U;
		const auto line        = application::describe(diagnosis);
		expect(line.ends_with(" warnings=2 writes_failed=2 writes_written=0") && line.find("scratch") == std::string::npos, "the diagnostic counts warnings and failed writes, never their text");
		expect(application::parse_agent_run_diagnosis(line) == std::optional{ diagnosis }, "and reads back exactly");
	}

	/// [[BPR-2440]]. Claude init and Codex App Server thread start/resume
	/// check the agent's reported `cwd` against the workspace BetterPullReview
	/// launched it in, failing fast on mismatch without recording a native
	/// session handle; Codex App Server also carries explicit `"cwd"` in
	/// `thread/start` and `thread/resume` when `WorkingDirectory` is set.
	void test_working_directory_is_verified_and_passed()
	{
		// Claude: matching cwd (including trailing slash / alternate spelling) passes.
		{
			auto decoder = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json };
			decoder.expect_working_directories({ "/private/var/folders/bpr-agent-1", "/var/folders/bpr-agent-1" });
			const auto init = std::string{ R"({"type":"system","subtype":"init","cwd":"/var/folders/bpr-agent-1/","session_id":"s-ok","model":"claude","claude_code_version":"2.1.320"})" } + "\n";
			expect(decoder.push(init).has_value() && decoder.reported_working_directory() == "/var/folders/bpr-agent-1/" && decoder.native_handle() == "s-ok",
				   "matching cwd (normalized) succeeds and records the session");
		}
		// Claude: mismatched cwd fails at system/init before native handle is saved.
		{
			auto decoder = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json };
			decoder.expect_working_directories({ "/private/var/folders/bpr-agent-1" });
			const auto init   = std::string{ R"({"type":"system","subtype":"init","cwd":"/Users/dev/other-repo","session_id":"s-bad","model":"claude","claude_code_version":"2.1.320"})" } + "\n";
			const auto pushed = decoder.push(init);
			expect(!pushed && pushed.error() == application::agent_protocol_failure::working_directory_mismatch,
				   "mismatched Claude init cwd fails with working_directory_mismatch");
			expect(decoder.reported_working_directory() == "/Users/dev/other-repo", "the mismatched path is kept for diagnosis");
			expect(decoder.native_handle().empty(), "no native session handle is recorded on mismatch");
			const auto words = application::agent_working_directory_mismatch_reason(decoder.reported_working_directory());
			expect(words.find("/Users/dev/other-repo") != std::string::npos, "the refusal reason names the folder the agent started in");
			// [[BPR-2467]]. A folder the launch made is named as that, with
			// what moved the agent there; any other keeps today's words.
			const auto scratch = std::string{ "/Users/dev/Library/Caches/betterpullreview-agent-scratch-v1/p/s" };
			const auto staged  = std::string{ "/private/var/folders/xy/T/bpr-skills-a1b2c3" };
			expect(application::agent_working_directory_mismatch_reason(scratch + "/", scratch, staged)
					   == "The agent started in the folder BetterPullReview gave it for scratch files, not in this pull request's workspace. Its launcher treats that folder as where to start.",
				   "a reported folder equal to the scratch folder gets the scratch wording");
			expect(application::agent_working_directory_mismatch_reason(staged, scratch, staged).starts_with("The agent started in the folder BetterPullReview gave it for this request's skills,"),
				   "the staged skills folder is named as that");
			expect(application::agent_working_directory_mismatch_reason("/Users/dev/other-repo", scratch, staged) == words, "any other folder keeps today's wording");
		}
		// Claude: Windows-style separator and drive-letter case normalize.
		{
			auto decoder = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json };
			decoder.expect_working_directories({ R"(C:\Work\bpr-agent-1)" });
			const auto init = std::string{ R"({"type":"system","subtype":"init","cwd":"c:/Work/bpr-agent-1/","session_id":"s-win"})" } + "\n";
			expect(decoder.push(init).has_value(), "Windows drive-letter case and slash direction normalize");
		}
		for (const auto cwd : { std::string_view{ }, std::string_view{ R"(,"cwd":"")" }, std::string_view{ R"(,"cwd":{"path":"/tmp/workspace"})" } }) {
			auto decoder = application::agent_protocol_decoder{ core::agent_protocol::claude_stream_json };
			decoder.expect_working_directories({ "/tmp/workspace" });
			const auto frame  = std::string{ R"({"type":"system","subtype":"init","session_id":"s-invalid")" } + std::string{ cwd } + "}\n";
			const auto pushed = decoder.push(frame);
			expect(!pushed && pushed.error() == application::agent_protocol_failure::working_directory_unreported
					   && decoder.native_handle().empty(),
				   "Claude needs a nonempty string cwd before accepting the native handle");
		}
		// Codex App Server: thread/start and thread/resume pass explicit cwd when WorkingDirectory is set.
		{
			auto request = application::agent_launch_request{
				.Protocol         = core::agent_protocol::codex_app_server,
				.WorkingDirectory = "/tmp/bpr-agent-codex",
			};
			const auto initialized = application::agent_protocol_event{
				.Kind = application::agent_protocol_event_kind::initialization_complete,
			};
			const auto startFrame = application::build_agent_protocol_followup(request, initialized);
			expect(startFrame && startFrame->find(R"("cwd":"/tmp/bpr-agent-codex")") != std::string::npos,
				   "Codex App Server thread/start passes explicit cwd");
			request.NativeHandle   = "thread-42";
			const auto resumeFrame = application::build_agent_protocol_followup(request, initialized);
			expect(resumeFrame && resumeFrame->find(R"("method":"thread/resume")") != std::string::npos
					   && resumeFrame->find(R"("cwd":"/tmp/bpr-agent-codex")") != std::string::npos,
				   "Codex App Server thread/resume passes explicit cwd");
		}
		// Codex App Server: the startup response must confirm the folder.
		{
			auto decoder = application::agent_protocol_decoder{ core::agent_protocol::codex_app_server };
			decoder.expect_working_directories({ "/tmp/bpr-agent-codex" });
			expect(decoder.push("{\"id\":0,\"result\":{\"userAgent\":\"codex\"}}\n").has_value(), "initialize succeeds");
			expect(decoder.acknowledge_followup(application::agent_protocol_event_kind::initialization_complete).has_value(), "thread/start sent");
			const auto badResult = decoder.push("{\"id\":1,\"result\":{\"thread\":{\"id\":\"t-bad\",\"cwd\":\"/Users/dev/wrong-repo\"}}}\n");
			expect(!badResult && badResult.error() == application::agent_protocol_failure::working_directory_mismatch
					   && decoder.reported_working_directory() == "/Users/dev/wrong-repo" && decoder.native_handle().empty(),
				   "mismatched Codex thread/start result cwd fails fast without saving a thread handle");
		}
		for (const auto cwd : { std::string_view{ }, std::string_view{ R"(,"cwd":"")" }, std::string_view{ R"(,"cwd":99)" } }) {
			auto decoder = application::agent_protocol_decoder{ core::agent_protocol::codex_app_server };
			decoder.expect_working_directories({ "/tmp/bpr-agent-codex" });
			expect(decoder.push("{\"id\":0,\"result\":{}}\n").has_value(), "server initialized");
			expect(decoder.acknowledge_followup(application::agent_protocol_event_kind::initialization_complete).has_value(), "thread startup request delivered");
			const auto early = decoder.push("{\"method\":\"thread/started\",\"params\":{\"thread\":{\"id\":\"t\",\"cwd\":\"/tmp/bpr-agent-codex\"}}}\n");
			expect(early && early->empty() && decoder.native_handle().empty(), "early notification alone cannot authorize sending turn context");
			const auto pushed = decoder.push(std::string{ R"({"id":1,"result":{"thread":{"id":"t")" } + std::string{ cwd } + "}}}\n");
			expect(!pushed && pushed.error() == application::agent_protocol_failure::working_directory_unreported && decoder.native_handle().empty(),
				   "an invalid App Server startup response cannot verify cwd or record a native thread");
		}
		{
			auto decoder = application::agent_protocol_decoder{ core::agent_protocol::codex_app_server };
			decoder.expect_working_directories({ "/tmp/bpr-agent-codex" });
			expect(decoder.push("{\"id\":0,\"result\":{\"userAgent\":\"codex\"}}\n").has_value(), "initialize succeeds");
			expect(decoder.acknowledge_followup(application::agent_protocol_event_kind::initialization_complete).has_value(), "thread/start sent");
			const auto early = decoder.push("{\"method\":\"thread/started\",\"params\":{\"thread\":{\"id\":\"unrelated\",\"cwd\":\"/Users/dev/wrong-repo\"}}}\n");
			expect(early && early->empty(), "an early unrelated notification does not affect startup");
			const auto matching = decoder.push("{\"id\":1,\"result\":{\"cwd\":\"/tmp/bpr-agent-codex\",\"thread\":{\"id\":\"t-current\"}}}\n");
			expect(matching && matching->size() == 1U && matching->front().Kind == application::agent_protocol_event_kind::context_channel_ready,
				   "authoritative matching response admits turn context");
			expect(decoder.push("{\"method\":\"thread/started\",\"params\":{\"thread\":{\"id\":\"unrelated\",\"cwd\":\"/Users/dev/wrong-repo\"}}}\n").has_value(),
				   "a late notification for another thread does not affect this turn");
			const auto badNotification = decoder.push("{\"method\":\"thread/started\",\"params\":{\"thread\":{\"id\":\"t-current\",\"cwd\":\"/Users/dev/wrong-repo\"}}}\n");
			expect(!badNotification && badNotification.error() == application::agent_protocol_failure::working_directory_mismatch
					   && decoder.reported_working_directory() == "/Users/dev/wrong-repo",
				   "mismatched Codex thread/started cwd fails fast");
		}
		// Sanitized diagnostic line names only the enum, never a filesystem path.
		{
			const auto diagnosis = application::agent_run_diagnosis{
				.Protocol            = core::agent_protocol::claude_stream_json,
				.Outcome             = application::agent_run_outcome::protocol_failure,
				.Failure             = application::agent_protocol_failure::working_directory_mismatch,
				.StandardOutputBytes = 42U,
			};
			const auto line = application::describe(diagnosis);
			expect(line.find("failure=working_directory_mismatch") != std::string::npos
					   && application::parse_agent_run_diagnosis(line) == std::optional{ diagnosis },
				   "working_directory_mismatch round-trips in sanitized agent run diagnosis");
		}
	}
} // namespace

auto main() -> int
{
	test_working_directory_is_verified_and_passed();
	test_codex_jsonl_reads_warnings_before_the_turn();
	test_codex_jsonl_names_failed_file_changes();
	test_run_correlation_keeps_stale_facts_without_misattribution();
	test_runtime_metadata_is_field_bound_and_never_inferred();
	test_metadata_refuses_malformed_and_excess_facts();
	test_requested_configured_and_admitted_run_snapshot();
	test_claude_takes_only_a_model_as_one_argument();
	test_claude_writing_argv_reads_the_account_sign_in();
	test_read_only_tour_drafting();
	test_replay_keeps_permissions_and_whole_tour_bound();
	test_a_tour_prompt_crosses_only_on_a_read_only_tour_run();
	test_skill_references_reach_the_run();
	test_workspace_line_counts();
	test_claude_decoder_reads_sign_in_and_benign_frames();
	test_claude_writing_reports_the_plugins_it_loaded();
	test_claude_writing_reads_a_wrapper_that_turns_auto_memory_on();
	test_claude_writing_environment_turns_auto_memory_off();
	test_claude_writing_reads_past_thinking_blocks();
	test_claude_decoder_reads_a_current_transcript();
	test_relaxed_run_checks_report_instead_of_refusing();
	test_agent_run_diagnosis_round_trips_exactly();
	test_full_encoded_input_budget_and_private_raw_budget();
	test_private_ledger_observation_is_an_input_not_an_implicit_store();
	test_the_workshop_operation_crosses_only_under_its_entry_point();
	test_a_press_without_guidance_keeps_its_wire_bytes();
	test_a_press_carries_the_effective_feedback_guidance_and_nothing_more();
	test_the_complete_encoding_preserves_presence_and_exact_identity();
	test_the_brief_crosses_after_the_version_two_fields();
	test_a_conversation_is_read_and_crosses();
	test_review_findings_are_read_from_the_answer();
	test_each_protocol_has_exact_argv_and_distinct_input_framing();
	test_no_credential_crosses_the_environment_boundary();
	test_launch_refuses_inexact_profile_session_and_schema();
	test_every_protocol_decoder_handles_partial_frames();
	test_process_and_staleness_outcomes_remain_distinct();
	test_private_prose_crosses_only_through_the_session_keyed_optin();
	test_the_grant_crosses_exactly();
	test_codex_relies_on_the_launchers_sandbox();
	test_the_pull_requests_own_settings_never_load();
	std::cout << "agent-launch-tests:pass\n";
	return EXIT_SUCCESS;
}
