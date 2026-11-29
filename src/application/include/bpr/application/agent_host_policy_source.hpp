#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AGENT_HOST_POLICY_SOURCE_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AGENT_HOST_POLICY_SOURCE_HPP

#include "bpr/core/agent_profile.hpp"

#include <memory>
#include <mutex>
#include <optional>
#include <utility>
#include <vector>

namespace bpr::application {
	/// \brief [[BPR-2257]]. The agent policies of the Git hosts a profile can
	/// review, as the core stated them for its host profiles.
	///
	/// \details Hosts are allocated while the application runs (a server added
	/// in the account setup, a `gh` account on a new hostname), so the list is
	/// replaced as they appear, on the decision lane, and read on whichever
	/// lane decides a launch, a chat turn or a setup row. A reader gets the
	/// policy as it stands when it asks; a host not in the list has none, and
	/// `core::decide_agent_invocation` refuses it `host_not_mapped`. Nothing
	/// here decides a policy: the list is `core::built_in_agent_policies`'
	/// answer, or a fixed list a test states.
	class agent_host_policy_source final
	{
	public:
		agent_host_policy_source() = default;

		/// \brief A source that starts with \p aPolicies.
		explicit agent_host_policy_source(std::vector<core::agent_host_policy> aPolicies)
			: Policies{ std::move(aPolicies) }
		{
		}

		/// \brief Replaces every policy at once.
		void replace(std::vector<core::agent_host_policy> aPolicies)
		{
			const std::scoped_lock lock{ Mutex };
			Policies = std::move(aPolicies);
		}

		/// \brief The policy of \p aHost, if it is mapped at all.
		[[nodiscard]] auto policy_for(const core::git_host_id aHost) const -> std::optional<core::agent_host_policy>
		{
			const std::scoped_lock lock{ Mutex };
			return core::policy_for_host(Policies, aHost);
		}

		/// \brief Every policy, as it stands now.
		[[nodiscard]] auto policies() const -> std::vector<core::agent_host_policy>
		{
			const std::scoped_lock lock{ Mutex };
			return Policies;
		}

	private:
		mutable std::mutex                   Mutex;
		std::vector<core::agent_host_policy> Policies;
	};

	/// \brief A source that holds \p aPolicies for good, for a host composed
	/// with a fixed list.
	[[nodiscard]] inline auto fixed_agent_host_policies(std::vector<core::agent_host_policy> aPolicies)
		-> std::shared_ptr<const agent_host_policy_source>
	{
		return std::make_shared<const agent_host_policy_source>(std::move(aPolicies));
	}
} // namespace bpr::application

#endif // BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AGENT_HOST_POLICY_SOURCE_HPP
