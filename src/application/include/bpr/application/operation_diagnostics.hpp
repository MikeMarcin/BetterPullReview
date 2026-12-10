#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_OPERATION_DIAGNOSTICS_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_OPERATION_DIAGNOSTICS_HPP

#include "bpr/application/agent_launch.hpp"
#include "bpr/application/agent_workspace.hpp"
#include "bpr/application/device_authorization_projection.hpp"
#include "bpr/application/diagnostic_log_port.hpp"
#include "bpr/application/github_credential_vault.hpp"
#include "bpr/application/review_mutation_port.hpp"
#include "bpr/application/staged_review_publication.hpp"
#include "bpr/core/agent_setup.hpp"
#include "bpr/core/device_authorization_model.hpp"
#include "bpr/core/operation_diagnosis.hpp"
#include "bpr/core/release_update.hpp"
#include "bpr/core/review_submission_unknown.hpp"

#include <chrono>
#include <cstdint>
#include <string_view>

namespace bpr::application {
	/// \brief [[BPR-1828]]. The diagnostic operation an operation line's
	/// action is logged as.
	[[nodiscard]] auto diagnostic_operation_of(core::operation_action aAction) noexcept -> diagnostic_operation;

	/// \brief [[BPR-1828]]. Records one operation line: started, succeeded,
	/// failed or cancelled, the outcome following the diagnosis's failure
	/// (`cancelled` is a cancellation). Logging never changes what the
	/// operation does: a null log, an invalid line or a full queue is a
	/// dropped record and nothing else.
	/// [[BPR-2323]]. `aSubject`, when not zero, is the line's request
	/// identity: what an anonymized line names only by its session's label.
	void record_operation(diagnostic_log_port* aLog, const core::operation_diagnosis& aDiagnosis, bool aStarted = false, std::uint64_t aSubject = 0U) noexcept;

	/// \brief [[BPR-2323]]. The identity a side chat line names its item by:
	/// a digest of the item's key, never zero, never the key. An anonymized
	/// line keeps only its session's `request_label` for it, so every line
	/// about one finding reads as one, and none says which.
	[[nodiscard]] auto side_chat_subject(std::string_view aKey) noexcept -> std::uint64_t;

	/// \brief Records a safe tour lifecycle line, correlated by the full authority/key digest.
	void record_tour_publication(diagnostic_log_port*, core::tour_publication_stage, const staged_review_plan*, const staged_publication_result* = nullptr,
								 bool aStarted = false, core::operation_failure aFailure = core::operation_failure::none, std::uint16_t aHttpStatus = 0, bool aWritten = false) noexcept;
	/// \brief [[BPR-2263]]. Why a review submission run that sent nothing
	/// stopped, by the failure it ended with: each failure its own stop.
	[[nodiscard]] auto review_submission_stop_of(review_mutation_failure aFailure) noexcept -> core::review_submission_stop;
	/// \brief [[BPR-2263]]. Records how a review submission run ended, as
	/// its fixed line. An ending whose line cannot be written (it is not
	/// valid) is still recorded, as a failed review submission with the
	/// fixed text `review_submission_ending=unrecorded`, never dropped
	/// silently; a null log records nothing.
	void record_review_submission_ending(diagnostic_log_port* aLog, const core::review_submission_ending_diagnosis& aEnding, std::uint16_t aHttpStatus = 0U) noexcept;
	/// \brief The diagnostic stage for one finite publication request.
	[[nodiscard]] auto tour_stage(staged_review_operation) noexcept -> core::tour_publication_stage;
	/// \brief [[BPR-1828]]. Milliseconds since an operation started, on the
	/// steady clock, saturated to 32 bits.
	class operation_stopwatch
	{
	public:
		[[nodiscard]] auto milliseconds() const noexcept -> std::uint32_t;

	private:
		std::chrono::steady_clock::time_point Started = std::chrono::steady_clock::now();
	};

	/// \brief [[BPR-1828]]. Each family's typed failure, as an operation line names it.
	[[nodiscard]] auto operation_failure_of(core::agent_setup_failure aFailure) noexcept -> core::operation_failure;
	[[nodiscard]] auto operation_failure_of(const agent_workspace_error& aError) noexcept -> core::operation_failure;
	[[nodiscard]] auto operation_failure_of(review_mutation_failure aFailure) noexcept -> core::operation_failure;
	[[nodiscard]] auto operation_process_of(agent_run_outcome aOutcome) noexcept -> core::operation_process;

	/// \brief [[BPR-1829]]. A device sign-in that reached a terminal stage,
	/// as an operation line names it: `none` for `authorized`, `cancelled`
	/// for `cancelled`, and otherwise the stage or its terminal reason.
	[[nodiscard]] auto operation_failure_of(core::device_authorization_stage aStage, core::device_authorization_reason_code aReason) noexcept -> core::operation_failure;
	[[nodiscard]] auto operation_failure_of(device_authorization_refresh_failure aFailure) noexcept -> core::operation_failure;
	[[nodiscard]] auto operation_failure_of(github_credential_vault_failure aFailure) noexcept -> core::operation_failure;
	/// \brief [[BPR-1829]]. An updater job's ending reason. A policy reason
	/// is `policy_refused`; `none` stays `none`.
	[[nodiscard]] auto operation_failure_of(core::release_update_reason aReason) noexcept -> core::operation_failure;
	/// \brief [[BPR-1829]]. The action an updater effect job is recorded as.
	[[nodiscard]] auto operation_action_of(core::release_update_operation aOperation) noexcept -> core::operation_action;

	/// \brief [[BPR-1830]]. A `bpr tour` error as a tour line names it: from
	/// its stable code where that names a class, otherwise from its exit
	/// status. Neither the message nor any other text is read.
	[[nodiscard]] auto tour_cli_failure(std::string_view aCode, int aExit) noexcept -> core::operation_failure;
} // namespace bpr::application

#endif // BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_OPERATION_DIAGNOSTICS_HPP
