#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_REVIEW_TOUR_PROJECTION_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_REVIEW_TOUR_PROJECTION_HPP
#include "bpr/core/review_tour.hpp"
#include "bpr/core/review_tour_destination.hpp"
#include "bpr/core/review_tour_repair.hpp"
#include "bpr/core/tour_leftover_review.hpp"
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <utility>
#include <vector>
namespace bpr::application {
	enum class tour_store_failure : std::uint8_t { unavailable,
												   cancelled,
												   corrupt,
												   schema_mismatch,
												   conflict,
												   bounds,
												   wrong_profile };
	enum class tour_presentation_origin : std::uint8_t { unknown,
														 desktop,
														 terminal,
														 command_client };
	/// \brief Optional resume position; never a mutation target or author visit.
	/// [[BPR-2274]]. A tour is its stops, so the position is a stop alone.
	struct tour_resume_hint
	{
		core::tour_stop_id Stop;
		auto               operator==(const tour_resume_hint&) const -> bool = default;
	};
	/// \brief Inert private-draft and local-save projection; no database or remote capability.
	struct tour_stop_destination
	{
		core::tour_stop_id          Stop;
		core::tour_destination_plan Plan;
		std::string                 SourceLink;
	};
	/// \brief [[BPR-1782]]. Where the tour's own publication stands, so Publish
	/// can read as working from the press until GitHub answers.
	/// [[BPR-1992]]: `stopped` is a publication left part-sent, which the
	/// head and the panel say in the error role; `attention` is one that sent
	/// nothing and did not finish.
	enum class tour_publication_phase : std::uint8_t { idle,
													   publishing,
													   published,
													   attention,
													   stopped,
													   /// [[BPR-2680]]. The account's own unsent
													   /// review is being submitted or discarded,
													   /// before the tour's first step.
													   clearing };
	/// \brief [[BPR-1992]]. RFC-BPR-0099, steps that advance: each write's state.
	enum class tour_step_state : std::uint8_t { waiting,
												sending,
												sent,
												failed,
												not_sent };
	struct tour_publication_step_view
	{
		std::string     Label;
		tour_step_state State = tour_step_state::waiting;
		/// The provider's short reason, on the step that failed.
		std::string Reason;
		auto        operator==(const tour_publication_step_view&) const -> bool = default;
	};
	/// \brief [[BPR-1992]]. What a failure banner offers; the first is primary.
	enum class tour_publication_remedy : std::uint8_t { resume,
														check_status,
														preview_again,
														move_stops,
														other_connection,
														/// [[BPR-2676]]. The account's own pending review, on GitHub.
														open_pending,
														/// [[BPR-2680]]. Submit that review as a
														/// comment review, then publish.
														submit_pending,
														/// [[BPR-2680]]. Delete that review, after the
														/// banner's `Discard` question, then publish.
														discard_pending };
	/// \brief [[BPR-1992]]. RFC-BPR-0099, failures that read as failures: what
	/// stopped and where, why, what is on GitHub and what is not, and the
	/// actions that move forward.
	struct tour_publication_banner
	{
		std::string                          Title, Why, OnGitHub;
		std::vector<tour_publication_remedy> Actions;
		/// The first stop Move… opens, for a refusal that names stops.
		core::tour_stop_id MoveTo;
		/// [[BPR-2680]]. What each offered choice does, said under `Why`;
		/// empty for a banner whose actions need no explaining.
		std::string Choices = { };
		/// [[BPR-2680]]. What `discard_pending` asks before anything is
		/// deleted, as the core words it.
		std::optional<core::leftover_review_question> Discard                                                  = std::nullopt;
		auto                                          operator==(const tour_publication_banner&) const -> bool = default;
	};
	/// \brief [[BPR-2680]]. The banner for the account's own unsent review
	/// that keeps a tour from being published, as `aNotice` words it.
	[[nodiscard]] auto tour_leftover_banner(const core::leftover_review_notice& aNotice, const core::leftover_review_question& aDiscard) -> tour_publication_banner;
	/// \brief [[BPR-2462]]. One stop no form of the tour carries on this
	/// connection, and why: an operation the connection cannot make
	/// (`Problem`), or lines GitHub cannot show (`source_unavailable`, with
	/// its `Gap`).
	struct tour_refused_stop
	{
		std::size_t                    Number = 0U;
		core::tour_stop_id             Id;
		core::tour_destination_problem Problem = core::tour_destination_problem::none;
		core::tour_source_gap          Gap     = core::tour_source_gap::none;
	};
	/// \brief [[BPR-2462]]. The banner for a tour refused before any write,
	/// naming the stops in `aRefused` (route order) and what each needs.
	/// Use another connection is offered only for a stop that needs an
	/// operation another connection may make; a stop whose lines GitHub
	/// cannot show is moved, or the tour previewed again once the pull
	/// request's files are read. `aStops` counts the tour's stops.
	[[nodiscard]] auto tour_publication_refusal(std::span<const tour_refused_stop> aRefused, std::size_t aStops) -> tour_publication_banner;
	/// \brief [[BPR-2462]]. How many of the tour's stops publish as they are,
	/// in words: "None of the four stops can publish as they are.", "One of
	/// four stops can publish as it is.", "Seven of nine stops can publish as
	/// they are.", "The stop cannot publish as it is."
	[[nodiscard]] auto tour_stops_that_publish(std::size_t aCarried, std::size_t aStops) -> std::string;
	struct tour_publication_presentation
	{
		std::string                                Status = "Saved locally. Prepare a publication preview when the tour is ready.";
		std::string                                Markdown;
		std::vector<core::tour_destination_repair> Repairs;
		tour_publication_phase                     Phase = tour_publication_phase::idle;
		/// [[BPR-1992]]. The captured plan's steps and where each stands, and
		/// the one-based step under way or stopped at, of `Total`.
		std::vector<tour_publication_step_view> Steps;
		std::size_t                             Step = 0U, Total = 0U;
		/// [[BPR-1992]]. The form the plan chose, in one sentence with the
		/// stops that forced it; and, when that is not one review, the stops
		/// to move to keep it to one.
		std::string                                             Form;
		std::vector<std::pair<core::tour_stop_id, std::string>> KeepOneReview;
		std::optional<tour_publication_banner>                  Banner;
		/// [[BPR-2680]]. In `clearing`, the waiting panel's title:
		/// "Discarding your unsent review…".
		std::string Working;
		/// Once published: where GitHub shows the tour.
		std::string Link;
		bool        Publish = false, Resume = false, Reconcile = false, Stop = false;
	};
	struct tour_presentation
	{
		std::shared_ptr<const core::review_tour> Draft;
		std::shared_ptr<const core::review_tour> Conflict;
		std::optional<tour_store_failure>        Failure;
		core::tour_refusal                       Refusal = core::tour_refusal::none;
		core::tour_stop_id                       Selected;
		std::uint64_t                            SelectionRevision = 0;
		std::uint64_t                            SavedRevision     = 0;
		std::vector<std::string>                 ImportChoices;
		/// [[BPR-2676]]. GitHub's identity of each choice's tour, in the
		/// choices' order. A choice is named in words; this tells two apart
		/// for whoever selects by identity, and is never shown.
		std::vector<std::string> ImportEntities;
		/// [[BPR-1781]]. The first published tour GitHub offers for import, so
		/// Overview can show a reader its brief and stop titles before Start tour.
		std::shared_ptr<const core::review_tour> Offered;
		std::vector<tour_stop_destination>       Destinations;
		std::string                              ImportNotice;
		bool                                     Loading = false;
		bool                                     Saving  = false;
		bool                                     CanUndo = false;
		bool                                     CanRedo = false;
		std::string                              UndoLabel, RedoLabel;
		tour_resume_hint                         Resume{ };
		/// [[BPR-2014]]. The pull request's changed paths, as the window that
		/// shows the tour knows them now; empty while it does not. Accept
		/// resolves a stop's references against them.
		std::vector<std::string> ChangedFiles;
	};
}
#endif
