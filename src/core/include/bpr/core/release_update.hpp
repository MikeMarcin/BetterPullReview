#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_RELEASE_UPDATE_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_RELEASE_UPDATE_HPP

#include "bpr/core/model.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace bpr::core {

	inline constexpr std::uint64_t release_update_day_seconds           = 86'400U;
	inline constexpr std::size_t   release_update_maximum_releases      = 30U;
	inline constexpr std::size_t   release_update_maximum_assets        = 128U;
	inline constexpr std::size_t   release_update_maximum_tag_bytes     = 128U;
	inline constexpr std::uint64_t release_update_maximum_archive_bytes = 512U * 1024U * 1024U;
	inline constexpr std::uint32_t release_update_maximum_build_number  = 9999U;

	/// \brief Marketing-version precedence; SemVer build metadata never changes ordering.
	struct release_update_version
	{
		std::uint64_t Major                                            = 0U;
		std::uint64_t Minor                                            = 0U;
		std::uint64_t Patch                                            = 0U;
		auto          operator<=>(const release_update_version&) const = default;
	};

	/// \brief Parses bounded [v]MAJOR.MINOR.PATCH[+BUILD], refusing prereleases.
	[[nodiscard]] auto parse_release_update_version(std::string_view aTag) noexcept
		-> std::optional<release_update_version>;

	/// \brief The distribution's numbered GitHub prerelease tag, vMAJOR.MINOR.PATCH-build.N.
	/// \details MarketingTag is a view into the input tag.
	struct release_update_prerelease_tag
	{
		std::string_view MarketingTag;
		std::uint32_t    BuildNumber;
	};
	[[nodiscard]] auto parse_release_update_prerelease_tag(std::string_view aTag) noexcept
		-> std::optional<release_update_prerelease_tag>;

	struct release_update_release_id_tag;
	struct release_update_asset_id_tag;
	struct release_update_access_id_tag;
	struct release_update_generation_tag;
	using release_update_release_id = strong_id<release_update_release_id_tag>;
	using release_update_asset_id   = strong_id<release_update_asset_id_tag>;
	using release_update_access_id  = strong_id<release_update_access_id_tag>;
	using release_update_generation = strong_id<release_update_generation_tag>;

	enum class release_update_source : std::uint8_t { unrecognized,
													  better_pull_review_github_com };
	enum class release_update_access_kind : std::uint8_t { unavailable,
														   native_github_com };
	enum class release_update_capability : std::uint8_t {
		eligible,
		managed,
		unsupported_platform,
		untrusted_installation,
		read_only,
		translocated,
		mounted_image,
	};
	enum class release_update_phase : std::uint8_t { idle,
													 checking,
													 available,
													 downloading,
													 verifying,
													 ready,
													 quiescing,
													 handed_off,
													 recovered,
													 failed };
	enum class release_update_operation : std::uint8_t { check,
														 download,
														 verify,
														 refresh_install,
														 install };
	enum class release_update_channel : std::uint8_t { stable,
													   include_prereleases };
	enum class release_update_check_mode : std::uint8_t { automatic,
														  manual };
	enum class release_update_reason : std::uint8_t {
		none,
		current,
		skipped,
		disabled,
		managed,
		unsupported_platform,
		untrusted_installation,
		read_only,
		translocated,
		mounted_image,
		access_required,
		unauthenticated,
		forbidden,
		inaccessible,
		offline,
		rate_limited,
		malformed_release,
		invalid_version,
		unstable_release,
		no_compatible_asset,
		ambiguous_asset,
		invalid_digest,
		size_limit,
		certificate,
		redirect,
		timed_out,
		cancelled,
		unavailable,
		unsafe_archive,
		invalid_bundle,
		wrong_architecture,
		wrong_signer,
		digest_mismatch,
		changed_candidate,
		busy,
		not_due,
		no_candidate,
		stale_completion,
		invalid_progress,
		identity_exhausted,
		installer_unavailable,
		flush_failed,
		quit_refused,
		recovery_required,
		shutdown,
	};

	/// \brief Provider-free asset metadata, bounded before policy is invoked.
	struct release_update_asset
	{
		release_update_asset_id    Id;
		std::string                Name;
		std::uint64_t              Size = 0U;
		std::optional<std::string> Digest;
		bool                       Uploaded = true;
	};

	/// \brief A published-release observation; no URL, note, token or provider type.
	struct release_update_release
	{
		release_update_source             Source = release_update_source::unrecognized;
		release_update_release_id         Id;
		std::string                       Tag;
		bool                              Draft      = false;
		bool                              Prerelease = false;
		std::vector<release_update_asset> Assets;
	};

	/// \brief Complete immutable selection identity, with bounded string fields.
	struct release_update_candidate
	{
		release_update_release_id                   Release;
		release_update_asset_id                     Asset;
		release_update_version                      Version;
		std::string                                 Tag;
		std::string                                 AssetName;
		std::uint64_t                               Size = 0U;
		std::optional<std::array<std::uint8_t, 32>> Sha256;
		std::uint32_t                               BuildNumber                                        = 0U;
		auto                                        operator<=>(const release_update_candidate&) const = default;
	};

	/// \brief Selection either offers one exact newer universal ZIP or explains refusal.
	struct release_update_selection
	{
		std::optional<release_update_candidate> Candidate;
		release_update_reason                   Reason = release_update_reason::none;
	};
	/// \brief Validates the exact universal ZIP for a stable or numbered prerelease tag.
	[[nodiscard]] auto release_update_asset_candidate(release_update_release_id aRelease,
													  std::string_view aTag, const release_update_asset& aAsset) -> release_update_selection;
	/// \brief Selects a newer marketing version or a newer cohort of the same version.
	[[nodiscard]] auto select_release_update(const release_update_version& aInstalled,
											 const release_update_release& aRelease,
											 std::uint32_t                 aInstalledBuildNumber = 0U,
											 release_update_channel        aChannel              = release_update_channel::stable) -> release_update_selection;

	/// \brief Explicit host clock facts. Monotonic time is never persisted.
	struct release_update_time
	{
		std::int64_t  WallSeconds      = 0;
		std::uint64_t MonotonicSeconds = 0U;
	};

	/// \brief Nonsecret preferences and separate attempted/successful check facts.
	struct release_update_preferences
	{
		bool                                  AutomaticChecks = true;
		std::optional<release_update_version> SkippedVersion;
		std::optional<std::int64_t>           LastAttempt;
		std::optional<std::int64_t>           LastSuccess;
		release_update_channel                Channel                                              = release_update_channel::stable;
		auto                                  operator<=>(const release_update_preferences&) const = default;
	};

	/// \brief Every completion is sealed to session, request, generation and authority.
	struct release_update_context
	{
		application_session_id                  Session;
		request_id                              Request;
		release_update_generation               Generation;
		release_update_access_id                Access;
		release_update_operation                Operation = release_update_operation::check;
		std::optional<release_update_candidate> Candidate;
		release_update_channel                  Channel                                          = release_update_channel::stable;
		auto                                    operator<=>(const release_update_context&) const = default;
	};

	enum class release_update_command : std::uint8_t { check,
													   download,
													   later,
													   skip,
													   cancel,
													   install };
	/// \brief Candidate-bearing gestures must name the exact accepted selection.
	struct release_update_intent
	{
		release_update_command                  Command = release_update_command::check;
		std::optional<release_update_candidate> Candidate;
	};
	/// \brief A host scheduling opportunity; core still decides whether a check is due.
	struct release_update_tick
	{ };
	/// \brief Changes automatic discovery without disabling explicit manual checks.
	struct release_update_set_automatic
	{
		bool Enabled = true;
	};
	struct release_update_set_channel
	{
		release_update_channel Channel;
	};
	/// \brief Replaces or revokes the separately selected release authority.
	struct release_update_access_changed
	{
		release_update_access_id   Access;
		release_update_access_kind Kind = release_update_access_kind::unavailable;
	};
	/// \brief Closes admission and invalidates all candidate and request authority.
	struct release_update_shutdown
	{ };
	/// \brief One complete bounded metadata observation, never a partial asset page.
	struct release_update_checked
	{
		release_update_context              Context;
		std::vector<release_update_release> Releases;
	};
	/// \brief Actual received bytes for one exact pending download.
	struct release_update_progress
	{
		release_update_context Context;
		std::uint64_t          Bytes = 0U;
	};
	/// \brief Completion requires actual bytes to equal the selected advertised size.
	struct release_update_downloaded
	{
		release_update_context Context;
		std::uint64_t          Bytes = 0U;
	};
	/// \brief Success supplied only by the platform's complete native validation port.
	struct release_update_verified
	{
		release_update_context Context;
	};
	/// \brief A qualified installer accepted ownership; success still needs a startup receipt.
	struct release_update_handed_off
	{
		release_update_context Context;
	};
	/// \brief Journal-proven platform outcome, separate from release access and progress.
	struct release_update_installation_result
	{
		bool Installed = false;
	};
	/// \brief Typed effect failure; a rate limit supplies a relative monotonic delay.
	struct release_update_failed
	{
		release_update_context Context;
		release_update_reason  Reason            = release_update_reason::unavailable;
		std::uint64_t          RetryAfterSeconds = 0U;
	};
	using release_update_event = std::variant<release_update_intent, release_update_tick,
											  release_update_set_automatic, release_update_set_channel, release_update_access_changed, release_update_shutdown,
											  release_update_checked, release_update_progress, release_update_downloaded,
											  release_update_verified, release_update_handed_off, release_update_failed, release_update_installation_result>;

	/// \brief A semantic effect request, or cancellation of the exact previous effect.
	struct release_update_request
	{
		release_update_context Context;
		bool                   Cancel = false;
	};
	/// \brief Command legality and its reason, shared with gesture admission.
	struct release_update_command_projection
	{
		release_update_command Command;
		release_update_reason  DisabledReason = release_update_reason::none;
		[[nodiscard]] auto     enabled() const noexcept -> bool { return DisabledReason == release_update_reason::none; }
	};

	/// \brief Compact deterministic state; retains one candidate and one pending operation.
	struct release_update_state
	{
		application_session_id                  Session;
		request_id                              NextRequest{ 1U };
		release_update_generation               Generation{ 1U };
		release_update_access_id                Access;
		std::optional<release_update_version>   Installed;
		std::uint32_t                           InstalledBuildNumber = 0U;
		release_update_capability               Capability           = release_update_capability::untrusted_installation;
		release_update_preferences              Preferences;
		release_update_phase                    Phase  = release_update_phase::idle;
		release_update_reason                   Reason = release_update_reason::none;
		std::optional<release_update_candidate> Candidate;
		std::optional<release_update_context>   Pending;
		release_update_check_mode               CheckMode          = release_update_check_mode::manual;
		bool                                    OfferVisible       = false;
		bool                                    Stopped            = false;
		bool                                    Exhausted          = false;
		bool                                    InstallerAvailable = false;
		std::optional<bool>                     InstallationOutcome;
		std::uint64_t                           Bytes            = 0U;
		std::uint64_t                           MonotonicSeconds = 0U;
		std::uint64_t                           ScheduleAnchor   = 0U;
		std::uint64_t                           ScheduleDelay    = 0U;
		std::uint64_t                           RateAnchor       = 0U;
		std::uint64_t                           RateDelay        = 0U;
	};

	/// \brief Accepted distinguishes a valid observation from a stale/illegal event.
	struct release_update_output
	{
		bool                                Changed            = false;
		bool                                PreferencesChanged = false;
		bool                                Accepted           = false;
		release_update_reason               Diagnostic         = release_update_reason::none;
		std::vector<release_update_request> Requests;
	};

	/// \brief Normalizes persisted wall-clock facts and starts the monotonic schedule.
	[[nodiscard]] auto make_release_update_state(application_session_id aSession,
												 std::string_view aInstalled, release_update_capability aCapability,
												 release_update_preferences aPreferences, release_update_time aTime,
												 std::uint32_t aInstalledBuildNumber = 0U) -> release_update_state;
	/// \brief Projects every updater command, including the uncomposed installer refusal.
	[[nodiscard]] auto release_update_commands(const release_update_state& aState)
		-> std::array<release_update_command_projection, 6>;
	/// \brief Channel changes are allowed until the installer owns the handoff.
	[[nodiscard]] auto release_update_can_change_channel(const release_update_state& aState) noexcept -> bool;
	/// \brief Applies policy without clocks, credentials, I/O or platform dependencies.
	[[nodiscard]] auto transition(release_update_state&       aState,
								  const release_update_event& aEvent, release_update_time aTime) -> release_update_output;

	/// \brief [[BPR-2043]]. What the installation's update lifetime says about this start.
	/// \details Every value but `proceed` refuses the start before any profile opens,
	/// so none of them is a profile failure and a profile reset answers none.
	enum class release_update_lifetime_start : std::uint8_t {
		proceed,
		/// Another process holds the update control folder: a second copy, or the helper.
		busy,
		/// The control folder cannot be written, and an update is waiting to finish.
		read_only,
		/// An update journal this start cannot continue, or a missing state root.
		interrupted,
		/// The join could not record this process as a participant.
		unrecorded,
		/// The start carried an update instruction it cannot use.
		invalid_instruction,
	};
	/// \brief Decides a native start from its update-lifetime join.
	/// \param aJoin `none` when the join was accepted, otherwise the refusal it reported.
	/// \param aStartupTransaction Whether the start carried an update transaction.
	/// \param aStartupRoot Whether an accepted join named the transaction's state root.
	/// \details A read-only installation starts normally with no installer; only a
	/// start that must finish an update needs the folder to be writable.
	[[nodiscard]] auto release_update_lifetime_decision(release_update_reason aJoin, bool aStartupTransaction, bool aStartupRoot) noexcept
		-> release_update_lifetime_start;
	/// \brief Whether the refusal concerns the installation's update control folder.
	[[nodiscard]] auto release_update_lifetime_names_folder(release_update_lifetime_start aStart) noexcept -> bool;
	/// \brief The refusal's stable diagnostic name.
	[[nodiscard]] auto release_update_lifetime_start_name(release_update_lifetime_start aStart) noexcept -> std::string_view;
}

#endif
