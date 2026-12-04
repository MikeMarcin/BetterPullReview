#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_LAUNCH_OPTIONS_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_LAUNCH_OPTIONS_HPP

#include "bpr/application/agent_launch.hpp"
#include "bpr/core/agent_entry.hpp"
#include "bpr/core/antigravity_review_scope.hpp"
#include "bpr/core/launch_profile.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief RFC-BPR-0134 ([[BPR-2483]], [[BPR-2484]]). What Edit agent's
/// Launch Options tab shows and what it may keep: an entry's command line
/// for each kind of run, rendered by the path its runs take
/// (`build_agent_launch`, then the entry's profile and own arguments as
/// `agent_entry_process` renders them), the argument checks run on each,
/// and the one launch Test this agent makes.
///
/// \details Built in every graph; one without agent integrations renders
/// nothing and refuses nothing, having no launch to render. Pure apart from
/// the test's run, which the caller performs:
/// nothing here starts a process, reads a file or the environment. The
/// folders the host makes at launch are named placeholders
/// (`launch_preview_folder`), so no path, prompt or instruction text is
/// shown or stored by the preview.
namespace bpr::application {
	/// \brief The kinds of run whose arguments differ: the Launch Options
	/// tab's Shown for.
	enum class launch_run_kind : std::uint8_t {
		/// An Agent tab question in the pull request's checkout.
		question,
		/// A review with a scratch folder and a skill: the run Test this
		/// agent makes.
		review,
		/// A tool-free writing run (Enhance). Claude only.
		writing,
		/// A read-only drafting run (a tour's draft).
		drafting,
	};
	[[nodiscard]] auto stable_name(launch_run_kind aKind) noexcept -> std::string_view;
	/// \brief The kinds of run \p aProtocol makes, in the tab's order; none
	/// for the plain-text harness.
	[[nodiscard]] auto launch_run_kinds(core::agent_protocol aProtocol) -> std::vector<launch_run_kind>;

	/// \brief A host-made value the preview names instead of writing it.
	enum class launch_preview_value : std::uint8_t {
		workspace,
		scratch_folder,
		skills_folder,
		instructions,
		settings_folder,
		checkout,
	};

	/// \brief One rule a rendering breaks, named beside the argument it is
	/// about.
	struct launch_check_refusal
	{
		launch_run_kind Kind = launch_run_kind::question;
		/// The Web search value it was rendered under.
		core::agent_web_search WebSearch = core::agent_web_search::off;
		/// The rule's stable name (`core::stable_name` of the problem).
		std::string Rule;
		/// What the rule says, in the reviewer's words.
		std::string Words;
		/// The argument's index in the rendered list (the entry's own
		/// first); none when the list as a whole breaks it.
		std::optional<std::size_t> Argument;

		auto operator<=>(const launch_check_refusal&) const = default;
	};

	/// \brief One kind of run's command line as the tab shows it.
	struct entry_launch_preview
	{
		/// Every argument after the program, the entry's own first, with
		/// each host-made value written as `‹name›`.
		std::vector<std::string>         Arguments;
		std::vector<core::launch_origin> Origins;
		/// The first rule the list breaks; none: it passes.
		std::optional<launch_check_refusal> Refusal;
		/// Antigravity: whether the launch is the one a course qualified,
		/// and for which version. None for another protocol, or where no
		/// record admits this platform.
		std::optional<core::antigravity_launch_standing> Standing;
		std::string                                      QualifiedVersion;
		/// False when the kind is not one this protocol makes.
		bool Available = false;
	};

	/// \brief The words of \p aKind's placeholder value, `‹scratch folder›`.
	[[nodiscard]] auto launch_preview_words(launch_preview_value aValue) -> std::string;

	/// \brief RFC-BPR-0134 AC03. \p aEntry's command line for \p aKind under
	/// its own Web search setting, as a run of that kind starts it,
	/// placeholders aside. \p aRecords are the Antigravity qualifications
	/// the build carries for \p aPlatform.
	[[nodiscard]] auto preview_entry_launch(const core::agent_entry& aEntry, launch_run_kind aKind, std::span<const core::antigravity_qualification> aRecords = { },
											core::agent_host_platform aPlatform = core::agent_host_platform::other) -> entry_launch_preview;
	/// \brief The same under \p aWebSearch.
	[[nodiscard]] auto preview_entry_launch(const core::agent_entry& aEntry, launch_run_kind aKind, core::agent_web_search aWebSearch,
											std::span<const core::antigravity_qualification> aRecords, core::agent_host_platform aPlatform) -> entry_launch_preview;

	/// \brief The platform whose Antigravity qualifications the preview
	/// reads: this computer's, or none in a graph without agent integrations.
	[[nodiscard]] auto launch_preview_platform() noexcept -> core::agent_host_platform;

	/// \brief RFC-BPR-0134 AC04. Renders \p aEntry for every kind of run it
	/// makes under every Web search value its protocol offers and answers
	/// the first rule a rendering breaks; none: it may be saved.
	[[nodiscard]] auto inspect_entry_launches(const core::agent_entry& aEntry) -> std::optional<launch_check_refusal>;

	/// \brief The folders the host made for one test launch: an empty
	/// workspace and a scratch folder, both absolute.
	struct launch_test_folders
	{
		std::string Workspace;
		std::string Scratch;
		/// [[BPR-2495]]. Antigravity: BetterPullReview's own settings
		/// folder, absolute, as a review starts it. The caller writes it
		/// (`prepare_antigravity_settings_folder`) before the launch.
		std::string AntigravitySettings;
	};

	/// \brief RFC-BPR-0134 ([[BPR-2484]]). Test this agent's one launch.
	struct launch_test_launch
	{
		agent_launch_request Request;
		/// The word the instructions ask to end the answer with.
		std::string Marker;
		/// The word the question carries.
		std::string Nonce;
		/// Whether the launch staged a skill for the agent to load.
		bool SkillsAsked = false;
		/// [[BPR-2495]]. Whether the launch is checked at start: an
		/// Antigravity launch under its record.
		bool RestrictionsAsked = false;
		/// [[BPR-2495]]. Whether its protocol reports the folder it started
		/// in; Antigravity's ACP is told the folder and reports none.
		bool FolderAsked = true;
	};
	/// \brief The name of the staged marker skill.
	inline constexpr std::string_view launch_test_skill_name = "bpr-launch-test";
	/// \brief What a test question and its instructions begin with; the
	/// fixture agent answers a request that holds it.
	inline constexpr std::string_view launch_test_question_lead = "This is a test from BetterPullReview.";

	/// \brief RFC-BPR-0134 AC07. One launch of a review's real shape for
	/// \p aEntry, started as \p aProgram: \p aFolders, the grant's rules,
	/// a staged marker skill, instructions carrying \p aMarker and a
	/// one-line question carrying \p aNonce, on the entry's own model. No
	/// pull request content. Rendered as `agent_entry_process` renders a
	/// run, so the checks read what is started; refused when they refuse.
	/// [[BPR-2495]]: an Antigravity entry is tested as an Agent tab question
	/// under the record of \p aRecords for \p aPlatform and its Web search
	/// setting, in `aFolders.AntigravitySettings`, so its check at start is
	/// made; refused when no record admits it.
	[[nodiscard]] auto build_launch_test(const core::agent_entry& aEntry, std::string aProgram, const launch_test_folders& aFolders, std::string aMarker, std::string aNonce,
										 const environment_reader& aParent, std::span<const core::antigravity_qualification> aRecords = { },
										 core::agent_host_platform aPlatform = core::agent_host_platform::other) -> std::expected<launch_test_launch, agent_launch_failure>;

	/// \brief What \p aResult showed of \p aLaunch, as typed facts for
	/// `core::decide_launch_test`. Reads only the run's outcome and whether
	/// its answer holds the two words.
	[[nodiscard]] auto observe_launch_test(const agent_run_result& aResult, const launch_test_launch& aLaunch) -> core::launch_test_observation;

	/// \brief What Test this agent shows: the row, the agent's reported
	/// version, and the program's refusal or failure words when it did not
	/// start.
	struct launch_test_outcome
	{
		core::launch_test_row    Row;
		core::launch_test_record Record;
		/// Why nothing could start (the program, the folders, a check); empty
		/// when it started.
		std::string Refusal;
		/// The requests it spent: 0 when nothing started, else 1.
		std::uint32_t Requests = 0U;
		/// [[BPR-2485]]. What the launch showed, for Find a command line
		/// that works.
		core::launch_test_observation Observation;
	};

	/// \brief RFC-BPR-0134 ([[BPR-2485]]). One row Find a command line that
	/// works tried: the remedy it adds, the agent as it would be with it
	/// (what Use this saves) and the row its launch made.
	struct launch_find_row
	{
		core::launch_remedy   Remedy = core::launch_remedy::none;
		core::agent_entry     Entry;
		core::launch_test_row Row;
	};
	/// \brief Runs one test launch of an agent; none when nothing started
	/// (or it was stopped), which ends the search.
	using launch_test_runner = std::function<std::optional<core::launch_test_observation>(const core::agent_entry&)>;
	/// \brief RFC-BPR-0134 ([[BPR-2485]], decision 5). Find a command line
	/// that works: after a failed test of \p aEntry that showed \p aFirst,
	/// tries the offered edits for its first failure in order, one launch
	/// each, and stops at the first row that passes. A row that gets past
	/// the failure and stops at a later one queues that one's edits on top
	/// of its own. At most `core::launch_find_most_requests` launches in
	/// all, the failed test among them. Nothing is saved.
	[[nodiscard]] auto find_working_launch(const core::agent_entry& aEntry, const core::launch_test_observation& aFirst, const launch_test_runner& aRun) -> std::vector<launch_find_row>;

	/// \brief RFC-BPR-0134 ([[BPR-2485]]). The fact the remedies table
	/// reads from how a run ended, or none for a run that answered or ended
	/// for a reason a command line's shape does not cause. Reads only the
	/// outcome, the decoder's refusal, the folder kind it started in and
	/// whether its errors name a known launcher message.
	[[nodiscard]] auto launch_failure_of(const agent_run_result& aResult) -> std::optional<core::launch_failure>;
	/// \brief RFC-BPR-0134 ([[BPR-2485]], AC10). What \p aEntry's failure
	/// card offers for \p aFailure, in the table's order: each edit only
	/// when the entry it makes (`core::entry_with_launch_remedy`) may be
	/// saved and renders, for every kind of run and Web search value, a
	/// list the argument checks take (`inspect_entry_launches`); then the
	/// pointers. Empty: no Fix.
	[[nodiscard]] auto offered_launch_remedies(const core::agent_entry& aEntry, core::launch_failure aFailure) -> std::vector<core::launch_remedy>;

	/// \brief RFC-BPR-0134 ([[BPR-2485]], AC10). What a launch report says
	/// of a run beside its command line: never a path, a prompt, an answer
	/// or the agent's error text.
	struct launch_report_facts
	{
		launch_run_kind Kind = launch_run_kind::question;
		/// `name(agent_run_outcome)`.
		std::string Outcome;
		/// The decoder's refusal (`name(agent_protocol_failure)`), or empty.
		std::string                         Failure;
		std::optional<core::launch_failure> Launch;
		std::optional<int>                  ExitCode;
		/// The version the agent reported, bounded; empty: none.
		std::string        Version;
		agent_start_folder StartedIn = agent_start_folder::unknown;
		/// RFC-BPR-0134 AC18 ([[BPR-2488]]). The fact Antigravity's check at
		/// start refused, if it did.
		std::optional<core::antigravity_start_refusal> StartRefusal;

		auto operator<=>(const launch_report_facts&) const = default;
	};
	[[nodiscard]] auto launch_report_facts_of(const agent_run_result& aResult, launch_run_kind aKind) -> launch_report_facts;
	/// \brief RFC-BPR-0134 ([[BPR-2485]], AC10). The text Copy launch
	/// report puts on the clipboard: the protocol and Standard, the
	/// profile's changes, the argument list for the run's kind with every
	/// host-made value a placeholder, the failure, the exit code, the
	/// reported version and which folder it started in; for Antigravity,
	/// whether the launch is the qualified one or not qualified as written
	/// (AC16), and the fact its check at start refused (AC18). The entry's own
	/// arguments and the reviewer's are `‹your fixed argument N›` and
	/// `‹your argument N›` unless \p aIncludeOwn. Holds no path, prompt or
	/// instruction text.
	[[nodiscard]] auto launch_report(const core::agent_entry& aEntry, const launch_report_facts& aFacts, bool aIncludeOwn) -> std::string;
} // namespace bpr::application

#endif
