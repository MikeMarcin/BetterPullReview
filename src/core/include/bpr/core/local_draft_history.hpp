#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_LOCAL_DRAFT_HISTORY_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_LOCAL_DRAFT_HISTORY_HPP

#include "bpr/core/local_draft.hpp"
#include "bpr/core/local_draft_change_run.hpp"

namespace bpr::core {
	/// RFC-BPR-0115 ([[BPR-2070]]). The candidate and the two branches
	/// selected before asking the agent to run the author's Git.
	struct history_target
	{
		git_commit_oid Head;
		git_commit_oid Base;
		std::string    Remote;
		std::string    Target;
		std::string    HostedBranch;
		bool           HostedCommits                            = false;
		auto           operator<=>(const history_target&) const = default;
	};

	/// Bind the rewrite warning to the source branch, which the author
	/// may have checked out under a different name.
	[[nodiscard]] auto plan_history(const local_draft& aDraft, const local_hosted_branch& aHosted) -> std::optional<history_target>;
	[[nodiscard]] auto history_question_summary(std::string_view aQuestion) -> std::optional<std::string>;

	[[nodiscard]] constexpr auto rewrites_commits(const change_run_kind aKind) noexcept -> bool
	{
		return aKind == change_run_kind::squash || aKind == change_run_kind::rebase;
	}

	/// The stop is per operation, never remembered as a worktree grant.
	[[nodiscard]] auto history_question(change_run_kind aKind, const history_target& aTarget, const std::optional<git_commit_oid>& aTrackingTip = std::nullopt) -> std::string;

	/// Facts read from Git after the process exits, independent of its answer.
	struct history_observation
	{
		std::string                   InProgress;
		bool                          Complete  = false;
		bool                          Identical = false;
		std::uint32_t                 Before    = 0U;
		std::uint32_t                 After     = 0U;
		std::vector<std::string>      DraftPaths;
		std::vector<std::string>      TargetPaths;
		std::optional<git_commit_oid> TargetTip;
	};
	struct history_result
	{
		git_commit_oid                Before;
		std::optional<git_commit_oid> After;
		std::optional<git_commit_oid> TargetTip;
		bool                          SameMaterial = false;
		std::vector<std::string>      Combined;
		std::vector<std::string>      Lines;
		auto                          operator<=>(const history_result&) const = default;
	};
	[[nodiscard]] auto assess_history(change_run_kind aKind, const history_target& aTarget, const change_run_ref_report& aRefs,
									  const local_worktree_status& aStatus, history_observation aObserved) -> history_result;
	/// Only a verified identical squash may keep the candidate's ordinal.
	[[nodiscard]] auto capture_history(const local_draft& aDraft, const history_result& aExpected, local_draft_candidate aObserved, std::int64_t aNow)
		-> std::expected<local_draft, draft_refusal>;

}

#endif
