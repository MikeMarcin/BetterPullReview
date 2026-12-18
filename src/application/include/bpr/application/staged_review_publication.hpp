#ifndef BPR_APPLICATION_STAGED_REVIEW_PUBLICATION_HPP
#define BPR_APPLICATION_STAGED_REVIEW_PUBLICATION_HPP
#include "bpr/application/review_mutation_recovery_port.hpp"
#include "bpr/application/staged_review_contract.hpp"
#include "bpr/core/conversation_reply.hpp"
#include "bpr/core/review_tour_destination.hpp"
#include "bpr/core/review_tour_update.hpp"
#include "bpr/core/tour_leftover_review.hpp"
#include <functional>
#include <span>
#include <string_view>
namespace bpr::application {
	struct staged_tour_stop
	{
		core::tour_stop_id          Id;
		core::tour_code_destination Source;
		std::string                 Title, Narrative, SourceLink;
		core::tour_representation   Representation = core::tour_representation::native_line;
		/// [[BPR-1996]]. The stop's text as the author wrote it; `Narrative` is
		/// its published form, references made permalinks. Empty in a plan
		/// journaled before, whose narrative was the text itself.
		std::string Authored                                          = { };
		auto        operator==(const staged_tour_stop&) const -> bool = default;
	};
	struct staged_description_edit
	{
		std::string Baseline, Desired;
		/// A first publication puts the returned tour link at the top of
		/// the description ([[BPR-1786]]; it was appended before).
		bool AppendIndexLink                                          = false;
		auto operator==(const staged_description_edit&) const -> bool = default;
	};
	/// Immutable user-previewed plan. Only returned URLs may fill navigation slots.
	struct staged_review_plan
	{
		review_submission_request              Submission;
		core::tour_owner                       Owner;
		std::uint64_t                          Generation = 0;
		std::vector<staged_tour_stop>          Stops;
		bool                                   Compatibility = false;
		bool                                   Mixed         = false;
		std::optional<staged_description_edit> Description;
		/// Exact observed root/owned baselines and desired route for a non-atomic maintenance plan.
		std::optional<core::review_tour> Update;
		/// One quoted PR-level reply, using the same witnessed issue-comment lane.
		bool                           ConversationReply = false;
		core::conversation_reply_draft ReplyDraft;
		auto                           operator==(const staged_review_plan&) const -> bool = default;
	};
	/// One durable current step plus confirmed ordered identities. Cleared steps stay
	/// confirmed in the body/identity prefix. A witness cannot be reset or replayed.
	struct staged_publication_record
	{
		staged_review_plan                   Plan;
		std::uint64_t                        Revision = 1;
		std::vector<std::uint64_t>           BaselineIds;
		std::vector<std::uint64_t>           ConversationBaselineIds;
		std::vector<std::uint64_t>           FileBaselineIds;
		std::optional<staged_review_entity>  Review;
		std::optional<staged_review_comment> Index;
		std::vector<staged_review_comment>   Comments;
		std::size_t                          Patched         = 0;
		bool                                 Published       = false;
		bool                                 DescriptionDone = false;
		std::optional<staged_review_request> Pending;
		bool                                 Drafting                                                   = false;
		bool                                 PossiblyTransmitted                                        = false;
		std::size_t                          Updated                                                    = 0;
		bool                                 DestinationsPublished                                      = false;
		auto                                 operator==(const staged_publication_record&) const -> bool = default;
	};
	/// Exact next-step authorization is consumed at the transport witness.
	using staged_child_authorizer = std::function<bool(const staged_publication_record&)>;
	enum class staged_publication_state : std::uint8_t { unavailable,
														 ready,
														 staged,
														 outcome_unknown,
														 conflict,
														 published,
														 description_attention,
														 partial };
	/// \brief The bounded stage that refused a tour before its next write.
	enum class staged_publication_step : std::uint8_t { authority,
														plan_validation,
														recovery_open,
														lease,
														configuration,
														binding,
														journal_read,
														credential_scope,
														identity_check,
														request_preparation,
														baseline_read,
														journal_save,
														verification,
														recovery };
	/// \brief Classified context only: no response text, credential or source bytes.
	struct staged_publication_diagnosis
	{
		staged_publication_step                Step       = staged_publication_step::authority;
		std::optional<staged_review_operation> Operation  = std::nullopt;
		std::optional<std::uint16_t>           HttpStatus = std::nullopt;
	};
	/// \brief [[BPR-2676]], [[BPR-2680]]. A review the account already has
	/// pending on the pull request: GitHub keeps one pending review per
	/// person, and a tour is published as a review. Its identity and address
	/// are for the host's requests and the browser, never shown as text;
	/// `Holds` is what the core words.
	struct staged_leftover_review
	{
		review_database_id    Id;
		std::string           WebUrl;
		core::leftover_review Holds;
		auto                  operator==(const staged_leftover_review&) const -> bool = default;
	};
	/// \brief [[BPR-2680]]. How submitting or discarding a leftover review
	/// ended.
	struct staged_leftover_result
	{
		core::leftover_review_choice  Choice  = core::leftover_review_choice::discard;
		core::leftover_review_outcome Outcome = core::leftover_review_outcome::unavailable;
		/// The review as last read while it is still pending; none once it is
		/// out of the way.
		std::optional<staged_leftover_review>  Review     = std::nullopt;
		std::optional<review_mutation_failure> Failure    = std::nullopt;
		std::optional<std::uint16_t>           HttpStatus = std::nullopt;
	};
	struct staged_publication_result
	{
		staged_publication_state                    State = staged_publication_state::unavailable;
		std::optional<staged_publication_record>    Record;
		std::optional<review_mutation_failure>      Failure   = std::nullopt;
		std::optional<staged_publication_diagnosis> Diagnosis = std::nullopt;
		/// [[BPR-2676]]. The review the account already has pending on the
		/// pull request, found by the first read, before anything was sent.
		/// None otherwise.
		std::optional<staged_leftover_review> Leftover = std::nullopt;
	};
	/// Publication order is pending members first, then visible destinations.
	/// The immutable plan retains the author's route order throughout recovery.
	[[nodiscard]] auto staged_stop_order(const staged_review_plan&) -> std::vector<std::size_t>;
	[[nodiscard]] auto staged_stop(const staged_review_plan&, std::size_t) -> const staged_tour_stop&;
	[[nodiscard]] auto staged_review_comments(const staged_publication_record&) -> std::vector<staged_review_comment>;
	[[nodiscard]] auto staged_update_bodies(const staged_publication_record&) -> std::optional<core::tour_update_bodies>;
	[[nodiscard]] auto staged_update_request(const staged_publication_record&) -> std::optional<staged_review_request>;
	[[nodiscard]] auto valid_staged_update(const staged_publication_record&) -> bool;
	[[nodiscard]] auto confirm_staged_update(const staged_publication_record&) -> staged_publication_record;
	[[nodiscard]] auto published_tour(const staged_publication_record&, const core::review_tour&) -> std::optional<core::review_tour>;
	[[nodiscard]] auto valid(const staged_review_plan& aPlan) -> bool;
	[[nodiscard]] auto valid(const staged_publication_record& aRecord) -> bool;
	[[nodiscard]] auto valid_staged_transition(const std::optional<staged_publication_record>& aBefore, const staged_publication_record& aAfter) -> bool;
	[[nodiscard]] auto staged_initial_request(const staged_review_plan& aPlan) -> std::optional<staged_review_request>;
	[[nodiscard]] auto staged_next_request(const staged_publication_record& aRecord) -> std::optional<staged_review_request>;
	/// \brief [[BPR-1368]]. The edit of the record's next unpatched comment,
	/// `aRecord.Comments[aRecord.Patched]`, while its own review is still
	/// pending: GraphQL, by the comment's node ID, never REST.
	[[nodiscard]] auto staged_pending_edit(const staged_publication_record& aRecord, std::string aBody) -> staged_review_request;
	/// \brief [[BPR-1786]]. The description a publication writes: the desired
	/// text, below a `[Review tour](…)` line when the plan adds the link.
	[[nodiscard]] auto staged_description_body(const staged_description_edit& aEdit, std::string_view aTourLink) -> std::string;
	/// \brief [[BPR-1992]]. One write a publication makes, in the order it
	/// makes them: the step a reader sees advance.
	enum class staged_step_kind : std::uint8_t {
		/// The pending review, created with the stops that go in it.
		review_create,
		/// One stop created as its own comment (compatibility or mixed).
		stop_create,
		/// The compatibility index comment.
		index_create,
		/// A stop's navigation links patched in.
		stop_links,
		/// The pending review submitted as a COMMENT.
		review_submit,
		/// An update's edits to the tour's published comments.
		existing_edits,
		/// The pull request description.
		description,
	};
	struct staged_publication_write
	{
		staged_step_kind Kind = staged_step_kind::review_create;
		/// One-based route number of the stop, for a stop's step.
		std::size_t               Stop                                                      = 0U;
		core::tour_representation Representation                                            = core::tour_representation::native_line;
		auto                      operator==(const staged_publication_write&) const -> bool = default;
	};
	/// \brief [[BPR-1992]]. The plan's writes, in the order
	/// `staged_next_request` makes them.
	[[nodiscard]] auto staged_publication_steps(const staged_review_plan& aPlan) -> std::vector<staged_publication_write>;
	/// \brief [[BPR-1992]]. How many of `staged_publication_steps` the record
	/// holds GitHub's confirmation for: a step counts only once its returned
	/// identity or confirmed edit is in the record.
	[[nodiscard]] auto staged_publication_confirmed(const staged_publication_record& aRecord) -> std::size_t;
	/// \brief [[BPR-1992]]. Stop numbers in words: "stop 4", "stops 4 and 8",
	/// "stops 1 to 7", "stops 1 to 3, 5 and 9".
	[[nodiscard]] auto staged_stop_list(std::span<const std::size_t> aNumbers) -> std::string;
	/// \brief [[BPR-1782]], [[BPR-1992]]. Each of `staged_publication_steps`
	/// in the reader's words, each starting a sentence.
	[[nodiscard]] auto staged_publication_stages(const staged_review_plan& aPlan) -> std::vector<std::string>;
	/// \brief [[BPR-1782]]. Where GitHub shows a published tour: the review,
	/// the index comment or the updated root's returned address; empty until
	/// the record is published.
	[[nodiscard]] auto staged_published_link(const staged_publication_record& aRecord) -> std::string;
	[[nodiscard]] auto staged_final_bodies(const staged_publication_record& aRecord) -> std::optional<std::pair<std::string, std::vector<std::string>>>;
}
#endif
