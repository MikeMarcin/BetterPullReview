#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_GITHUB_WINDOW_READ_HOST_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_GITHUB_WINDOW_READ_HOST_HPP

#include "bpr/application/body_digest_port.hpp"
#include "bpr/application/cached_review_overview_port.hpp"
#include "bpr/application/cached_review_source_port.hpp"
#include "bpr/application/diagnostic_log_port.hpp"
#include "bpr/application/github_epoch_handoff.hpp"
#include "bpr/application/github_projection.hpp"
#include "bpr/application/github_provider_port.hpp"
#include "bpr/application/identity_avatar_window.hpp"
#include "bpr/application/markdown_image_window.hpp"
#include "bpr/application/port.hpp"
#include "bpr/application/public_preview_projection.hpp"
#include "bpr/application/review_mutation_port.hpp"
#include "bpr/application/review_preflight_observation.hpp"
#include "bpr/core/anonymous_read_policy.hpp"
#include "bpr/core/github_window_read.hpp"
#include "bpr/core/pull_request_link_route.hpp"
#include "bpr/core/refresh_feedback.hpp"

#include <expected>
#include <functional>
#include <memory>
#include <span>
#include <string>

namespace bpr::application {
	class device_authorization_browser_port;
	class github_read_admission;
	enum class github_public_preview_refusal_cause : std::uint8_t {
		/// No anonymous read authority is composed, so the mode cannot be
		/// entered at all. This is a composition fact the host reports
		/// rather than a policy the core decided.
		public_preview_unavailable,
		/// The core policy refused. `Policy` carries its typed refusal.
		policy_refused,
	};

	/// \brief Describes a refused public-preview activation or read.
	///
	/// Sign-in is offered from every refusal, because `core::anonymous_refusal`
	/// makes that a property of the type rather than a flag a caller sets.
	struct github_public_preview_refusal
	{
		github_public_preview_refusal_cause Cause
			= github_public_preview_refusal_cause::public_preview_unavailable;
		std::optional<core::anonymous_refusal> Policy;

		auto operator<=>(const github_public_preview_refusal&) const = default;
	};

	/// Trusted observation published only after the profile owner accepts identity.
	struct github_profile_session
	{
		core::bpr_profile_id             BprProfile;
		core::application_session_id     ApplicationSession;
		github_profile_authority         ProfileAuthority;
		github_session_read_model        Session;
		core::github_identity_generation Generation;
		github_capability_cache_entry    CapabilityEvidence;
		github_account_transport         AccountTransport;
		auto                             operator==(const github_profile_session&) const -> bool = default;
	};

	struct github_window_read_update
	{
		core::bpr_window_context                     Window;
		core::github_transition_output               Transition;
		std::optional<github_provider_error>         ProviderError;
		std::optional<github_public_preview_refusal> PublicPreviewRefusal;
		/// Provider-free presentation mapped inside the window host publication boundary.
		github_presentation_update Presentation;
	};

	/// \brief [[BPR-1338]]. The canonical address of an admitted pull request page:
	/// HTTPS on the admitted hostname, then owner, repository, "pull" and number,
	/// exactly what the provider contract requires a pull request's `html_url` to be.
	[[nodiscard]] auto pull_request_page_address(const core::pull_request_page& aPage) -> std::string;
	/// \brief RFC-BPR-0089. One listed commit's page within its pull request:
	/// the admitted page address, "commits" and the full commit ID.
	[[nodiscard]] auto pull_request_commit_page_address(const core::pull_request_page& aPage, const core::git_commit_oid& aCommit) -> std::string;
	/// \brief [[BPR-2327]]. The pull request's conflict page: the admitted
	/// page address and "conflicts", where GitHub lists and resolves them.
	[[nodiscard]] auto pull_request_conflicts_page_address(const core::pull_request_page& aPage) -> std::string;

	/// \brief A clicked body link into the window's own pull request that the
	/// application shows itself: the core's decision and the link as read.
	struct markdown_in_app_link
	{
		core::pull_request_link_decision Decision;
		core::setup_destination          Destination;

		auto operator==(const markdown_in_app_link&) const -> bool = default;
	};

	/// \brief [[BPR-2181]]. A read of a pull request answered 404 or refused
	/// permission: the pull request is no longer readable under this authority.
	struct github_pull_request_access_loss
	{
		core::host_profile_id     Profile;
		core::github_account_id   Account;
		core::github_access_mode  Mode{ };
		core::repository_locator  Repository;
		core::pull_request_number Number;

		auto operator==(const github_pull_request_access_loss&) const -> bool = default;
	};

	/// Owns one PR request, accepted snapshot and its revocable epoch authorities.
	/// [[BPR-1447]]. With \p aBodyDigests, a fetched snapshot's feedback bodies
	/// are digested on the provider's completion thread, before the snapshot
	/// is posted to the decision lane; the port must outlive the host.
	/// All commands and publications run on the decision lane. Provider terminals
	/// post to that lane; ports and lane remain alive until quiescent.
	class github_window_read_host
	{
	public:
		using publication = std::function<void(const github_window_read_update&)>;
		/// \brief [[BPR-2181]]. Told on the decision lane when a read of this
		/// window answers 404 or refused permission. Opening another pull
		/// request, closing one or retiring the window never tells it.
		using access_loss_observer = std::function<void(const github_pull_request_access_loss&)>;
		github_window_read_host(core::bpr_window_context     aWindow,
								core::application_session_id aSession, github_pull_request_port& aReads,
								decision_executor& aDecision, publication aPublication,
								github_epoch_handoff_port*             aEpochs          = nullptr,
								github_pull_request_port*              aAnonymousReads  = nullptr,
								git_smart_transport_factory_port*      aAnonymousGit    = nullptr,
								diagnostic_log_port*                   aLog             = nullptr,
								cached_review_overview_port*           aOverviews       = nullptr,
								effect_executor*                       aCacheEffects    = nullptr,
								cached_review_source_port*             aSources         = nullptr,
								std::shared_ptr<github_read_admission> aAdmission       = nullptr,
								const body_digest_port*                aBodyDigests     = nullptr,
								markdown_image_service*                aImages          = nullptr,
								markdown_image_resolution_port*        aImageResolution = nullptr);
		~github_window_read_host();
		github_window_read_host(const github_window_read_host&)                                  = delete;
		auto               operator=(const github_window_read_host&) -> github_window_read_host& = delete;
		[[nodiscard]] auto adopt(const github_profile_session& aSession) -> bool;
		[[nodiscard]] auto retire(const github_profile_session& aSession) -> bool;
		/// \brief The adopted account session, as this window would have presented its acceptance.
		/// \details [[BPR-1017]]. An account session's acceptance is published when it
		/// happens, so a window attached afterwards never presented it. This is that
		/// presentation: the adoption's transition and the accepted session, with no pull
		/// request, read or credential behind it. Empty before adoption, once this window
		/// has moved on from it, and for a public-preview session, whose presentation is
		/// the profile host's.
		[[nodiscard]] auto adopted_presentation() const -> std::optional<github_presentation_update>;
		void               advance_request_floor(core::request_id aNext) noexcept;
		/// \brief Opens, rereads or closes this window's pull request.
		/// \details [[BPR-1573]]. A close the core accepts stops any read in
		/// flight and invalidates the epoch authority, the release opening
		/// another pull request makes; a refused close changes nothing.
		/// [[BPR-2315]]. `aCause`, for a refresh, is what asked for it: the
		/// read's `started` line names it as `refresh_cause=NAME`.
		void dispatch(const core::github_window_read_event& aEvent, std::optional<core::refresh_cause> aCause = std::nullopt);
		/// Share one immutable accepted server observation with bounded sibling
		/// readers. Does not fetch, move comparisons, or hand off another epoch.
		void share_snapshot(std::span<const std::shared_ptr<github_window_read_host>> aWindows, std::uint64_t aSequence);
		/// \brief The exact address a displayed body gesture would open, or why it would not.
		/// \details The same admission `open_markdown_link` makes, with no
		/// effect, so the window can show the reviewer the full address before anything
		/// opens. A confirmed gesture goes back through `open_markdown_link`, which admits
		/// it again: a publication that replaced the body meanwhile makes it stale.
		[[nodiscard]] auto markdown_link_address(const core::markdown_link_intent& aIntent, const device_authorization_browser_port* aBrowser) const
			-> std::expected<std::string, core::markdown_link_result>;
		/// \brief Where a displayed body link into this pull request goes
		/// inside the application, in place of the link question and the browser.
		/// \details The same admission as `markdown_link_address`, under this
		/// window's current publication, then the admitted address read as a
		/// pull request link (`parse_setup_destination`) and decided by
		/// `core::route_pull_request_link` against this pull request's own
		/// host, owner, repository and number, the published tours `aRoots`
		/// and the accepted read's location facts. No browser takes part, so
		/// none is needed; nothing opens or is read here. Empty for every
		/// link the core keeps external, which keeps its question.
		[[nodiscard]] auto markdown_in_app_link_of(const core::markdown_link_intent& aIntent, std::span<const core::tour_remote_binding> aRoots, bool aRightIsHead) const
			-> std::optional<markdown_in_app_link>;
		/// \brief Revalidates a displayed body gesture on the decision lane before the browser handoff.
		[[nodiscard]] auto open_markdown_link(const core::markdown_link_intent& aIntent, device_authorization_browser_port* aBrowser) -> core::markdown_link_result;
		/// \brief [[BPR-1338]]. Opens the accepted pull request's own page for a gesture against
		/// this window's current publication. The address is built from the accepted profile
		/// authority's hostname and the accepted snapshot, never from remote or typed text.
		[[nodiscard]] auto open_pull_request_page(const core::markdown_context& aContext, device_authorization_browser_port* aBrowser) -> core::markdown_link_result;
		/// \brief Opens the page of the pull request this window is still loading,
		/// once the read's metadata was observed and while the gesture names
		/// that read's pull request. The address is built from the pending
		/// read's profile hostname and locator, never from the gesture's names.
		[[nodiscard]] auto open_loading_pull_request_page(const loading_pull_request_page& aIntent, device_authorization_browser_port* aBrowser) -> core::markdown_link_result;
		/// \brief RFC-BPR-0089. Opens one of the accepted pull request's listed
		/// commits on its host. A commit the accepted list does not name, or a
		/// malformed ID, is refused before any address exists.
		[[nodiscard]] auto open_pull_request_commit_page(const std::string& aCommit, device_authorization_browser_port* aBrowser) -> core::markdown_link_result;
		/// \brief [[BPR-2327]]. Opens the accepted pull request's conflict page
		/// on its host. The address is built from the accepted profile
		/// authority and snapshot only.
		[[nodiscard]] auto open_pull_request_conflicts_page(device_authorization_browser_port* aBrowser) -> core::markdown_link_result;
		void               read_cached_source(std::string aPath);
		/// \brief RFC-BPR-0084. Admits a rendered body's image references against the
		/// current publication and starts their resolution and loads; results arrive
		/// as `github_presentation_update::Images`.
		void request_markdown_images(const core::markdown_image_intent& aIntent);
		/// \brief [[BPR-1807]]. Admits the people's pictures a presentation drew and
		/// starts their loads; results arrive as `github_presentation_update::Avatars`.
		void request_identity_avatars(std::span<const core::identity_avatar_intent> aIntents);
		/// \brief Stops the read in flight; its cancelled line names \p aCause
		/// ([[BPR-1875]]).
		void               cancel(pull_request_cancel_cause aCause);
		void               shutdown();
		[[nodiscard]] auto state() const noexcept -> const core::github_state&;
		[[nodiscard]] auto window() const noexcept -> core::bpr_window_context;
		[[nodiscard]] auto accepted_snapshot() const noexcept -> const std::optional<github_pull_request_snapshot>&;
		/// \brief Take the preflight prepared for the currently accepted read
		/// under this exact scope. A shared or changed snapshot has no result.
		[[nodiscard]] auto take_review_preflight(const core::cached_review_key& aScope) -> std::optional<review_preflight_observation>;
		/// \brief [[BPR-2181]]. The accepted pull request's epoch handoff,
		/// rewritten for another holder's application session and carrying
		/// no smart-Git lease.
		/// \details For `github_application_host`, which mints the holder's
		/// lease and owns its revocation. Empty while closing, before a
		/// snapshot is accepted, for this window's own session and for a zero
		/// one.
		[[nodiscard]] auto lend_epoch_handoff(core::application_session_id aHolder) -> std::optional<accepted_pull_request_handoff>;
		/// \brief [[BPR-2181]]. Sets, or with an empty function clears, the
		/// one observer of this window's lost access.
		void observe_access_loss(access_loss_observer aObserver);
		/// \brief [[BPR-2184]] (review N3). Counts what each merge brought in,
		/// on the authority and account of the read that answered the
		/// accepted snapshot; answers on the decision lane, with nothing when
		/// there is no such read or the window is signed out.
		void count_merges(std::vector<github_merge_to_count> aMerges, github_merge_count_handler aDone);
		/// \brief [[BPR-2316]]. Asks GitHub whether the accepted pull request
		/// changed since it was shown, on the authority and account of the read
		/// that answered it, and answers on the decision lane.
		/// \details The probe's stamp is compared with the stamp of the
		/// accepted snapshot (`freshness_stamp_of`), never with an earlier
		/// probe. Signed out, before a snapshot, while a read runs, or when
		/// the probe fails the answer is `unknown`. Each answer is logged as a
		/// `github.pull_request` line naming `freshness_probe=ANSWER`.
		void               probe_freshness(std::function<void(core::freshness_answer)> aDone);
		[[nodiscard]] auto mutation_transport() const noexcept -> review_mutation_transport;
		[[nodiscard]] auto rate_limits() const noexcept -> const github_rate_limit_state&;
		[[nodiscard]] auto is_quiescent() const noexcept -> bool;
		[[nodiscard]] auto projection_delivery_failed() const noexcept -> bool;
		[[nodiscard]] auto epoch_handoff_delivery_failed() const noexcept -> bool;
		[[nodiscard]] auto epoch_handoff_unavailable() const noexcept -> bool;

	private:
		struct implementation;
		std::shared_ptr<implementation> Implementation;
	};
}
#endif
