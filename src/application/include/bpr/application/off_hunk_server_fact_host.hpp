#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_OFF_HUNK_SERVER_FACT_HOST_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_OFF_HUNK_SERVER_FACT_HOST_HPP

#include "bpr/application/off_hunk_fact_port.hpp"
#include "bpr/application/port.hpp"

#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

/// \file
/// \brief [[BPR-2651]]. What each profile's server card says GitHub taught
/// about a comment outside the diff ([[BPR-1739]]), read off the decision
/// lane.
///
/// \details The facts are kept in the review recovery journal. Opening that
/// journal and reading it is persistence work: it waits on the file, on the
/// journal's writers and, when the open has to write, on an fsync. The
/// window used to do both in the turn that published a pull request, and a
/// refresh to a new head then held the GUI thread for as long as the disk
/// took (60 to 170 ms on the Linux release station). Here the read runs on
/// a storage lane and its answer comes back on the decision lane; the turn
/// that asks only queues it.
namespace bpr::application {
	/// \brief A profile whose server card is shown, and the host it signs in to.
	struct off_hunk_server_fact_subject
	{
		std::uint64_t Profile = 0U;
		std::string   Host;

		auto operator==(const off_hunk_server_fact_subject&) const -> bool = default;
	};

	/// \brief The entry `presented_server_off_hunk_fact` found current for
	/// each profile that has one, by profile.
	using off_hunk_server_fact_reading = std::map<std::uint64_t, off_hunk_fact_entry>;

	/// \brief Opens the profile's learned facts under `aRoot`; blocking, on
	/// the storage lane. Null while there is nothing to read.
	using off_hunk_server_fact_source = std::function<std::unique_ptr<off_hunk_fact_port>(const std::filesystem::path& aRoot)>;

	class off_hunk_server_fact_host
	{
	public:
		off_hunk_server_fact_host(effect_executor& aStorageLane, decision_executor& aDecisions, off_hunk_server_fact_source aOpen,
								  std::function<void(const off_hunk_server_fact_reading&)> aPresent);
		~off_hunk_server_fact_host();
		off_hunk_server_fact_host(const off_hunk_server_fact_host&)                    = delete;
		auto operator=(const off_hunk_server_fact_host&) -> off_hunk_server_fact_host& = delete;

		/// \brief Asks for the cards' facts as they are at `aNowUtcMs`, kept
		/// under `aRoot`. Decision lane; returns at once and touches no
		/// storage. One read runs at a time: an ask made meanwhile replaces
		/// any other waiting and is read when the one running has answered.
		/// Each answer is presented on the decision lane, in the order asked.
		/// The store opened for a root is kept for the next read of it; a
		/// source that returned null is asked again.
		void read(std::filesystem::path aRoot, std::vector<off_hunk_server_fact_subject> aSubjects, std::int64_t aNowUtcMs);
		/// \brief Presents nothing further and gives the store back on the
		/// storage lane.
		void               shutdown();
		[[nodiscard]] auto is_quiescent() const noexcept -> bool;

	private:
		struct implementation;
		std::shared_ptr<implementation> Implementation;
	};
} // namespace bpr::application

#endif // BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_OFF_HUNK_SERVER_FACT_HOST_HPP
