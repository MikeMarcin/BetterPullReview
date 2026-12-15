#ifndef BPR_SRC_ADAPTERS_QT_SRC_LOCAL_DRAFT_PUBLISH_WORDS_HPP
#define BPR_SRC_ADAPTERS_QT_SRC_LOCAL_DRAFT_PUBLISH_WORDS_HPP

#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/application/review_tour_projection.hpp"
#include "bpr/core/author_mode.hpp"

#include <QString>

#include <optional>
#include <vector>

/// \file
/// \brief [[BPR-2629]], RFC-BPR-0111. What a local draft's publish steps say
/// in Author's checklist: the branch, the creation, the pull request, what
/// stopped, and what is sent. The marks and the steps are the core's
/// (`core::decide_author_checklist`); these are only their words.
namespace bpr::qt::detail {
	/// \brief Where the worktree's branch stands against GitHub's.
	[[nodiscard]] auto push_state_words(std::optional<core::local_push_state> aState) -> QString;

	/// \brief The branch step. `aFailure` is what Git said when the last push stopped.
	[[nodiscard]] auto branch_step_words(const application::local_draft_workbench_projection& aProjection, const core::author_checklist& aChecklist, const QString& aFailure) -> QString;

	/// \brief The creation, or the link to a pull request already open. Empty
	/// when it stopped: the failure card under the step says why.
	[[nodiscard]] auto creation_step_words(const application::local_draft_workbench_projection& aProjection, const core::author_checklist& aChecklist, const core::checklist_row& aRow) -> QString;

	/// \brief The pull request this draft is linked to, its drift included.
	[[nodiscard]] auto pull_request_step_words(const core::local_draft& aDraft) -> QString;

	/// \brief What stopped the creation or its follow-up, in the error role
	/// (X18), with the step that moves on.
	[[nodiscard]] auto publication_banner(const core::local_draft& aDraft) -> std::optional<application::tour_publication_banner>;

	struct sent_line
	{
		QString Label;
		QString Value;
	};
	/// \brief What creating the pull request sends, and what stays here.
	[[nodiscard]] auto sent_lines(const core::local_draft& aDraft) -> std::vector<sent_line>;
} // namespace bpr::qt::detail

#endif
