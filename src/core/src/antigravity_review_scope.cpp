#include "bpr/core/antigravity_review_scope.hpp"

#include <algorithm>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto printable(const std::string_view aText, const std::size_t aBound) noexcept -> bool
		{
			return !aText.empty() && aText.size() <= aBound
				&& std::ranges::all_of(aText, [](const char aCharacter) { return static_cast<unsigned char>(aCharacter) > 0x20U && static_cast<unsigned char>(aCharacter) < 0x7FU; });
		}

		/// An option token, never a path: `--name` or `--name=value`, with no
		/// separator a path would need.
		[[nodiscard]] auto option_token(const std::string_view aArgument) noexcept -> bool
		{
			return printable(aArgument, maximum_qualified_launch_argument_bytes) && aArgument.starts_with("--") && aArgument.size() > 2U
				&& aArgument.find_first_of("/\\") == std::string_view::npos;
		}

		[[nodiscard]] auto record_for(const std::span<const antigravity_qualification> aQualified, const agent_host_platform aPlatform, const agent_review_scope aScope)
			-> std::optional<antigravity_qualification>
		{
			const auto found = std::ranges::find_if(aQualified, [&](const antigravity_qualification& aRecord) {
				return aRecord.Platform == aPlatform && aRecord.Scope == aScope && valid_antigravity_qualification(aRecord);
			});
			return found == aQualified.end() ? std::nullopt : std::optional{ *found };
		}
	} // namespace

	auto stable_name(const agent_review_scope aScope) noexcept -> std::string_view
	{
		switch (aScope) {
		case agent_review_scope::checkout:       return "checkout";
		case agent_review_scope::review_context: return "review_context";
		}
		return "review_context";
	}

	auto agent_review_scope_of(const std::uint8_t aOrdinal) noexcept -> std::optional<agent_review_scope>
	{
		if (aOrdinal > static_cast<std::uint8_t>(agent_review_scope::review_context)) {
			return std::nullopt;
		}
		return static_cast<agent_review_scope>(aOrdinal);
	}

	auto stable_name(const agent_host_platform aPlatform) noexcept -> std::string_view
	{
		switch (aPlatform) {
		case agent_host_platform::macos_arm64:    return "macos_arm64";
		case agent_host_platform::macos_x86_64:   return "macos_x86_64";
		case agent_host_platform::linux_x86_64:   return "linux_x86_64";
		case agent_host_platform::linux_arm64:    return "linux_arm64";
		case agent_host_platform::windows_x86_64: return "windows_x86_64";
		case agent_host_platform::windows_arm64:  return "windows_arm64";
		case agent_host_platform::other:          return "other";
		}
		return "other";
	}

	auto valid_antigravity_qualification(const antigravity_qualification& aRecord) -> bool
	{
		return aRecord.Platform != agent_host_platform::other && !aRecord.Versions.empty() && aRecord.Versions.size() <= maximum_qualified_versions
			&& aRecord.LaunchArguments.size() <= maximum_qualified_launch_arguments
			&& std::ranges::all_of(aRecord.Versions, [](const std::string& aVersion) { return printable(aVersion, maximum_qualified_version_bytes); })
			&& std::ranges::all_of(aRecord.LaunchArguments, [](const std::string& aArgument) { return option_token(aArgument); });
	}

	auto shipped_antigravity_qualifications() -> std::span<const antigravity_qualification>
	{
		// BPR-2429. Each platform, scope and exact version a qualification
		// course passed, as `scripts/antigravity_qualification.py record`
		// writes it from the kept results in
		// `docs/verification/antigravity-qualifications/`. None has yet.
		// clang-format off
		// BEGIN RECORDED QUALIFICATIONS (scripts/antigravity_qualification.py record; do not edit by hand)
		static const auto recorded = std::vector<antigravity_qualification>{
		};
		// END RECORDED QUALIFICATIONS
		// clang-format on
		return recorded;
	}

	auto stable_name(const antigravity_scope_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case antigravity_scope_refusal::none:                  return "none";
		case antigravity_scope_refusal::not_qualified:         return "not_qualified";
		case antigravity_scope_refusal::bound_unavailable:     return "bound_unavailable";
		case antigravity_scope_refusal::own_mcp_configuration: return "own_mcp_configuration";
		case antigravity_scope_refusal::deferred_capability:   return "deferred_capability";
		}
		return "not_qualified";
	}

	auto decide_antigravity_scope(const antigravity_scope_facts& aFacts) -> antigravity_scope_decision
	{
		auto decision = antigravity_scope_decision{ };
		if (aFacts.DeferredCapability) {
			decision.Refusal = antigravity_scope_refusal::deferred_capability;
			return decision;
		}
		if (aFacts.OwnMcpConfiguration) {
			decision.Refusal = antigravity_scope_refusal::own_mcp_configuration;
			return decision;
		}
		auto checkout = record_for(aFacts.Qualified, aFacts.Platform, agent_review_scope::checkout);
		auto context  = record_for(aFacts.Qualified, aFacts.Platform, agent_review_scope::review_context);
		if (aFacts.Bound) {
			auto& bound = *aFacts.Bound == agent_review_scope::checkout ? checkout : context;
			if (bound) {
				decision.Record = std::move(bound);
				return decision;
			}
			decision.Refusal = antigravity_scope_refusal::bound_unavailable;
			if (checkout || context) {
				decision.Available = checkout ? agent_review_scope::checkout : agent_review_scope::review_context;
			}
			return decision;
		}
		if (checkout) {
			decision.Record = std::move(checkout);
		} else if (context) {
			decision.Record = std::move(context);
		} else {
			decision.Refusal = antigravity_scope_refusal::not_qualified;
		}
		return decision;
	}

	auto admit_antigravity_runtime(const antigravity_qualification& aRecord, const std::string_view aReportedVersion) -> bool
	{
		return valid_antigravity_qualification(aRecord) && std::ranges::contains(aRecord.Versions, aReportedVersion);
	}

	auto antigravity_check_qualification(const std::span<const antigravity_qualification> aQualified, const agent_host_platform aPlatform)
		-> std::optional<antigravity_qualification>
	{
		auto context = record_for(aQualified, aPlatform, agent_review_scope::review_context);
		return context ? std::move(context) : record_for(aQualified, aPlatform, agent_review_scope::checkout);
	}

	auto stable_name(const acp_request_verdict aVerdict) noexcept -> std::string_view
	{
		switch (aVerdict) {
		case acp_request_verdict::reject_once:       return "reject_once";
		case acp_request_verdict::cancelled:         return "cancelled";
		case acp_request_verdict::cancel_and_retire: return "cancel_and_retire";
		}
		return "cancel_and_retire";
	}

	auto stable_name(const acp_request_reason aReason) noexcept -> std::string_view
	{
		switch (aReason) {
		case acp_request_reason::malformed:    return "malformed";
		case acp_request_reason::stale:        return "stale";
		case acp_request_reason::out_of_scope: return "out_of_scope";
		case acp_request_reason::stopping:     return "stopping";
		}
		return "malformed";
	}

	auto decide_acp_request(const acp_request_facts& aFacts) noexcept -> acp_request_decision
	{
		const auto reason = !aFacts.WellFormed           ? acp_request_reason::malformed
			: !aFacts.SessionMatches || !aFacts.TurnOpen ? acp_request_reason::stale
			: aFacts.Cancelling                          ? acp_request_reason::stopping
														 : acp_request_reason::out_of_scope;
		if (reason == acp_request_reason::stopping) {
			return { .Verdict = acp_request_verdict::cancelled, .Reason = reason };
		}
		return { .Verdict = aFacts.RejectOffered ? acp_request_verdict::reject_once : acp_request_verdict::cancel_and_retire, .Reason = reason };
	}

	auto stable_name(const acp_turn_ending aEnding) noexcept -> std::string_view
	{
		switch (aEnding) {
		case acp_turn_ending::answered:                return "answered";
		case acp_turn_ending::stopped_after_refusal:   return "stopped_after_refusal";
		case acp_turn_ending::cut_short_after_refusal: return "cut_short_after_refusal";
		}
		return "answered";
	}

	auto decide_acp_turn_end(const acp_turn_end_facts& aFacts) noexcept -> acp_turn_ending
	{
		if (!aFacts.Refused) {
			return acp_turn_ending::answered;
		}
		return aFacts.Answered ? acp_turn_ending::cut_short_after_refusal : acp_turn_ending::stopped_after_refusal;
	}

	auto acp_turn_ending_words(const acp_turn_ending aEnding) noexcept -> std::string_view
	{
		switch (aEnding) {
		case acp_turn_ending::answered: return { };
		case acp_turn_ending::stopped_after_refusal:
			return "Stopped: Antigravity tried an action this review doesn't allow, and ended its turn without answering. Nothing it asked for ran. "
				   "Send your question again; it can answer from the review without changing files, running commands or fetching anything.";
		case acp_turn_ending::cut_short_after_refusal:
			return "Antigravity tried an action this review doesn't allow and ended its turn there, so this answer may be incomplete. Nothing it asked for ran.";
		}
		return { };
	}
} // namespace bpr::core
