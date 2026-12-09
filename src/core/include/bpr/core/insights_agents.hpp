#ifndef BPR_CORE_INSIGHTS_AGENTS_HPP
#define BPR_CORE_INSIGHTS_AGENTS_HPP

#include "bpr/core/agent_chat_scope.hpp"
#include "bpr/core/agent_cost.hpp"
#include "bpr/core/agent_finding_card_memory.hpp"
#include "bpr/core/agent_run_policy.hpp"
#include "bpr/core/tour_agent_session.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// RFC-BPR-0121 ([[BPR-2084]]). What the agents did and which of their
/// suggestions were kept, counted at the event, for Insights' Agents section.
/// A record of what was kept, not of what was right: nothing here ranks or
/// recommends.
namespace bpr::core {
	/// \brief The closed list of agent features Insights has a row for.
	///
	/// \details The order is the section's row order. A feature added here
	/// fails the build until `insights_agent_feature_name` and
	/// `insights_agent_feature_label` name it (their switches omit a
	/// `default`), and the constant below until it is counted; a test fails
	/// until the Agents section shows its row. A launch path or entry point
	/// added to `agent_run_path` or `agent_entry_point` fails the build in
	/// `insights_agent_feature_of` until it says which row it counts in.
	enum class insights_agent_feature : std::uint8_t {
		/// The Agent tab's conversation: a question about lines, a
		/// conversation or the pull request.
		agent_tab,
		/// Run AI review: its finding cards.
		ai_review,
		/// RFC-BPR-0117. Explain this file.
		explain_file,
		/// RFC-BPR-0116. What changed since my review and Was this addressed?
		returning,
		/// Enhance on a comment, a reply, a local comment or a tour field.
		enhance,
		/// RFC-BPR-0118. Suggest the change on a draft comment's lines.
		suggested_change,
		/// Draft Tour, a tour's fields and its chats: tour proposals.
		tour,
		/// A local draft's description, commit message and discussion.
		local_draft,
		/// RFC-BPR-0120. A planned check on a local draft.
		local_check,
		/// A follow-up chat about a finding, a draft or a thread.
		follow_up,
	};
	inline constexpr std::size_t insights_agent_feature_count = 10U;
	static_assert(static_cast<std::size_t>(insights_agent_feature::follow_up) + 1U == insights_agent_feature_count,
				  "insights_agent_feature_count must cover every feature");

	/// \brief The feature's name in the anonymized export; stable.
	[[nodiscard]] auto insights_agent_feature_name(insights_agent_feature aFeature) noexcept -> std::string_view;
	/// \brief The feature's row label in the Agents section.
	[[nodiscard]] auto insights_agent_feature_label(insights_agent_feature aFeature) noexcept -> std::string_view;
	/// \brief Whether the feature offers something the reviewer may keep, so
	/// its row shows Suggestions.
	[[nodiscard]] auto insights_agent_feature_suggests(insights_agent_feature aFeature) noexcept -> bool;

	/// \brief The row a run counts in: by its launch path, and for a path
	/// that several actions share, by the action that asked.
	///
	/// \details Total over `agent_run_path` and `agent_entry_point`: no
	/// `default`. None only for an agent check (setup's and Settings'
	/// probes), which asks the agent nothing for the reviewer. A first
	/// answer with no entry point is a local draft's check (RFC-BPR-0120).
	[[nodiscard]] auto insights_agent_feature_of(agent_run_path aPath, std::optional<agent_entry_point> aEntryPoint, std::optional<workshop_operation> aOperation) noexcept
		-> std::optional<insights_agent_feature>;

	/// \brief How a run ended, as the section counts it.
	enum class insights_agent_ending : std::uint8_t {
		answered,
		failed,
		stopped,
	};

	enum class insights_agent_event_kind : std::uint8_t {
		/// A run started.
		started,
		/// A run ended, `Ending`, with the cost its agent reported if any.
		ended,
		/// One suggestion was offered (`Identity`).
		offered,
		/// The reviewer took an offered suggestion into their own work.
		kept,
		/// The reviewer dismissed an offered suggestion.
		dismissed,
	};

	/// \brief One counted event. `Identity` names a suggestion in the private
	/// store only; it is never exported.
	struct insights_agent_event
	{
		insights_agent_event_kind Kind    = insights_agent_event_kind::started;
		insights_agent_feature    Feature = insights_agent_feature::agent_tab;
		insights_agent_ending     Ending  = insights_agent_ending::answered;
		/// The cost the agent reported for the run; none when it reported none.
		std::optional<agent_cost> Cost;
		std::string               Identity;
		std::int64_t              UnixSeconds = 0;
		std::int64_t              LocalDay    = 0;
		/// RFC-BPR-0141 ([[BPR-2561]]). Started by babysitting, not by a press:
		/// a preparation run never holds up, or waits for, itself.
		bool Prepared = false;

		auto operator<=>(const insights_agent_event&) const = default;
	};

	enum class insights_agent_metric : std::uint8_t {
		started,
		answered,
		failed,
		stopped,
		/// Billionths of a dollar the agent reported, summed.
		spend,
		/// Ended runs whose agent reported a cost.
		reported,
		/// Ended runs whose agent reported none: Not reported, never zero.
		unreported,
		offered,
		kept,
		dismissed,
		count,
	};
	using insights_agent_counts = std::array<std::uint64_t, static_cast<std::size_t>(insights_agent_metric::count)>;

	/// \brief What one event adds. Counts only ever grow.
	[[nodiscard]] auto insights_agent_delta(const insights_agent_event& aEvent) noexcept -> insights_agent_counts;

	/// \brief What the store already holds of a suggestion's identity.
	struct insights_agent_suggestion_seen
	{
		bool Offered = false;
		bool Decided = false;
	};

	/// \brief Whether an event is counted, given what the store holds.
	///
	/// \details Each suggestion is offered once and decided once: a second
	/// offer, a second decision (keeping then removing, or keeping then
	/// dismissing) and a decision on a suggestion whose offer was never
	/// counted (offered before counting started) are not counted. Runs are
	/// always counted. A suggestion event with no identity is not.
	[[nodiscard]] auto insights_agent_admitted(const insights_agent_event& aEvent, insights_agent_suggestion_seen aSeen) noexcept -> bool;

	/// \brief Neither kept nor dismissed: offered less those decided.
	[[nodiscard]] auto insights_agent_neither(const insights_agent_counts& aCounts) noexcept -> std::uint64_t;

	/// \brief One day's counts for one feature, as storage keeps them.
	struct insights_agent_bucket
	{
		std::int64_t           Day     = 0;
		insights_agent_feature Feature = insights_agent_feature::agent_tab;
		insights_agent_counts  Counts{ };
	};

	/// \brief This week, 30 days and All time, per feature.
	struct insights_agents_snapshot
	{
		bool                                                                           Available  = false;
		std::int64_t                                                                   StartedDay = 0;
		std::int64_t                                                                   Today      = 0;
		std::array<std::array<insights_agent_counts, insights_agent_feature_count>, 3> Ranges{ };

		auto operator==(const insights_agents_snapshot&) const -> bool = default;
	};

	/// \brief The ranges Reviews has, over the stored buckets. Days are
	/// Gregorian days since the Unix epoch; the week starts on Monday.
	[[nodiscard]] auto build_insights_agents(const std::vector<insights_agent_bucket>& aBuckets, std::int64_t aStartedDay, std::int64_t aToday) -> insights_agents_snapshot;

	/// \brief The anonymized export's Agents section: all-time counts and sums
	/// per feature, by stable name, as one JSON object. No identity, path,
	/// prompt or output.
	[[nodiscard]] auto insights_agents_export(const std::array<insights_agent_counts, insights_agent_feature_count>& aAllTime) -> std::string;

	/// \brief A finding card's kept disposition as a suggestion event: kept
	/// for one drafted or kept as a local comment, dismissed for one
	/// dismissed; none for open or refused.
	[[nodiscard]] auto insights_finding_card_event(const agent_finding_card_record& aRecord, std::string_view aScope) -> std::optional<insights_agent_event>;
	/// \brief Every card of one findings block, offered.
	[[nodiscard]] auto insights_finding_cards_offered(const agent_findings_digest& aFindings, std::size_t aCards, std::string_view aScope) -> std::vector<insights_agent_event>;

	/// \brief The suggestion events between two states of a tour's pending
	/// proposal: items new in `aAfter` offered, items decided since
	/// `aBefore` kept or dismissed. An item superseded while pending is
	/// neither. Items an Enhance run proposed count in Enhance, the others
	/// in Tours. `aScope` prefixes each identity (the pull request and
	/// launch).
	[[nodiscard]] auto insights_tour_proposal_events(const tour_agent_session& aSession, const std::optional<tour_proposal>& aBefore, const std::optional<tour_proposal>& aAfter, std::string_view aScope)
		-> std::vector<insights_agent_event>;
}

#endif
