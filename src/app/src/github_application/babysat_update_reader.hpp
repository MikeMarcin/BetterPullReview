#ifndef BPR_APP_GITHUB_APPLICATION_BABYSAT_UPDATE_READER_HPP
#define BPR_APP_GITHUB_APPLICATION_BABYSAT_UPDATE_READER_HPP

#include "bpr/application/diagnostic_log_port.hpp"
#include "bpr/application/epoch_application_host.hpp"
#include "bpr/application/epoch_projection.hpp"
#include "bpr/application/github_application_host.hpp"
#include "bpr/application/github_epoch_handoff.hpp"
#include "bpr/application/github_provider_port.hpp"
#include "bpr/application/github_window_read_host.hpp"
#include "bpr/application/port.hpp"
#include "bpr/application/profile_epoch_actor_registry.hpp"
#include "bpr/application/workbench_runtime_ports.hpp"
#include "bpr/core/babysitting.hpp"
#include "bpr/core/babysitting_preparation.hpp"
#include "bpr/core/epoch_model.hpp"
#include "bpr/core/generated_files.hpp"
#include "bpr/core/profile_window.hpp"
#include "bpr/core/review_queue.hpp"
#include "bpr/core/uninteresting_updates.hpp"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace bpr::app {
	/// \brief The profile's ports the reader composes over: the same as a
	/// review window's, so it reads the same pull request into the same Git
	/// cache.
	struct babysat_update_reader_ports
	{
		application::github_application_host&      Host;
		application::github_pull_request_port&     Reads;
		application::decision_executor&            DecisionLane;
		application::profile_epoch_actor_registry& Actors;
		application::epoch_catalog_port&           Catalogs;
		application::epoch_entropy_port&           Entropy;
		application::epoch_clock_port&             Clock;
		application::effect_executor&              EpochEffects;
		application::effect_executor&              ClassifyEffects;
		/// The profile's review-ledger lane, which the window's ledger uses:
		/// the reader reads my exclusions and generated marks there.
		application::effect_executor&                     LedgerEffects;
		std::filesystem::path                             ApplicationDataRoot;
		std::shared_ptr<application::diagnostic_log_port> Log;
		core::bpr_profile_id                              Profile;
		core::application_session_id                      Session;
	};

	/// \brief One update to read: my returning point and the head the
	/// babysat read last saw.
	struct babysat_update_target
	{
		core::pull_request_ref Ref;
		std::string            ReturningHead;
		std::string            ReturningBase;
		std::string            Head;
	};

	/// \brief What the reader read: the update's classification, decided by
	/// the core from both ends' bytes, and the facts the row says.
	struct babysat_update_reading
	{
		core::pull_request_ref      Ref;
		std::string                 Head;
		std::string                 Base;
		core::update_classification Classification;
		core::babysat_update_facts  Facts;
		/// RFC-BPR-0141 ([[BPR-2562]]). The review conversations Was this
		/// addressed may be asked about.
		std::vector<core::babysat_update_conversation> Conversations;
	};

	/// \brief RFC-BPR-0140 ([[BPR-2559]]). Reads a babysat reviewed pull
	/// request's update in the background, with no window open.
	///
	/// \details The read goes the review window's way: a GitHub read host
	/// under the profile's accepted session hands its accepted pull request,
	/// with the smart-Git authority bound exactly as a window's is, to an
	/// epoch host the profile owns on the profile's epoch actors and catalogs.
	/// The catalog gives a repository one cache scope, and the Git cache keeps
	/// one clone per scope, so the reader fetches into the clone the review
	/// window fetches into for that pull request. It reads both ends' changes
	/// (returning point against its merge base, new head against its merge
	/// base) through the returning-change read, the head's `.gitattributes`
	/// through the review's own attribute read, and my exclusions and
	/// generated marks from the review's ledger; the core classifies them,
	/// under the diff options the review compares with, off the decision
	/// lane. One read at a time.
	class babysat_update_reader final : public application::github_epoch_handoff_port,
										public application::epoch_projection_port
	{
	public:
		using completion = std::function<void(std::optional<babysat_update_reading>)>;

		[[nodiscard]] static auto make(const babysat_update_reader_ports& aPorts) -> std::unique_ptr<babysat_update_reader>;
		~babysat_update_reader() override;
		babysat_update_reader(const babysat_update_reader&)                    = delete;
		auto operator=(const babysat_update_reader&) -> babysat_update_reader& = delete;

		/// \brief Starts reading `aTarget`; false when a read is under way, the
		/// reader is closing or no session is accepted. `aDone` answers once,
		/// on the decision lane: none when the update could not be read.
		[[nodiscard]] auto read(babysat_update_target aTarget, completion aDone) -> bool;
		[[nodiscard]] auto busy() const noexcept -> bool;
		/// \brief The authority the reader's epoch host accepted last: its
		/// cache scope names the clone it reads.
		[[nodiscard]] auto accepted_authority() const -> std::optional<core::pull_request_authority>;
		/// \brief Where the last read stopped, for a course's diagnostics.
		[[nodiscard]] auto stopped() const -> const std::string&;
		void               shutdown();
		[[nodiscard]] auto is_quiescent() const noexcept -> bool;

		void accept(application::accepted_pull_request_handoff aHandoff) override;
		void invalidate(application::pull_request_authority_invalidation aInvalidation) override;
		void publish(const application::epoch_presentation_update& aUpdate) override;

	private:
		explicit babysat_update_reader(const babysat_update_reader_ports& aPorts);
		void               observe_read(const application::github_window_read_update& aUpdate);
		void               resolve();
		void               observe_change(const application::returning_change_observation& aObservation);
		void               read_attributes();
		void               read_ledger();
		void               classify();
		[[nodiscard]] auto conversations() const -> std::vector<core::babysat_update_conversation>;
		void               finish(std::optional<babysat_update_reading> aReading);

		enum class phase : std::uint8_t {
			idle,
			reading,
			ingesting,
			resolving,
			attributes,
			ledger,
			classifying,
		};

		babysat_update_reader_ports                                  Ports;
		std::shared_ptr<application::github_window_read_host>        Read;
		std::unique_ptr<application::epoch_application_host>         Epoch;
		std::shared_ptr<bool>                                        Alive = std::make_shared<bool>(true);
		phase                                                        Phase = phase::idle;
		std::optional<babysat_update_target>                         Target;
		std::optional<application::workbench_pull_request_authority> Authority;
		std::string                                                  Head;
		std::string                                                  Base;
		/// The review's ledger scope, from the accepted handoff.
		std::string  Hostname;
		std::string  Account;
		std::string  Repository;
		std::int64_t Number = 0;
		/// What the core decides from, gathered step by step.
		std::optional<core::update_observation>                Observed;
		core::babysat_update_facts                             Facts;
		bool                                                   MergedBase = false;
		std::shared_ptr<const core::generated_attribute_rules> Rules;
		completion                                             Done;
		std::size_t                                            Classifying = 0U;
		bool                                                   Closing     = false;
		std::string                                            Stopped;
	};
}

#endif
