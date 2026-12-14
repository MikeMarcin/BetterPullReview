#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_THREAD_REPLY_CARRY_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_THREAD_REPLY_CARRY_HPP

#include <cstdint>

namespace bpr::core {
	/// [[BPR-2575]]. Receipt for one unsent thread reply moved to a new head
	/// in the same private review. The new draft always starts at revision 1.
	struct thread_reply_carry
	{
		std::uint64_t Previous;
		std::uint64_t Revision;
		std::uint64_t Current;
	};
} // namespace bpr::core
#endif
