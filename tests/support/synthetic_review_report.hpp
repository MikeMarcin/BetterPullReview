#ifndef BPR_TESTS_SUPPORT_SYNTHETIC_REVIEW_REPORT_HPP
#define BPR_TESTS_SUPPORT_SYNTHETIC_REVIEW_REPORT_HPP

#include <cstddef>
#include <string>

/// \file
/// \brief [[BPR-2464]]. A made-up agent review report of the shape the owner
/// saw drawn as plain source: a verdict, headings, findings that each open
/// with a code-span link to a path and line range, C++ code with deep
/// indentation and aligned continuation lines, a list, a half-open range in
/// prose and a suggestion block. Nothing in it comes from a real repository.
namespace bpr::test {
	[[nodiscard]] inline auto synthetic_review_finding(const std::size_t aIndex) -> std::string
	{
		const auto number = std::to_string(aIndex);
		const auto first  = std::to_string(1'200U + aIndex * 37U);
		const auto last   = std::to_string(1'203U + aIndex * 37U);
		const auto end    = std::to_string(1'204U + aIndex * 37U);
		return "### suggestion: Collapse the two flag branches that call the same function (" + number + ")\n\n"
			+ "[`PacketRouter" + number + ".cpp:" + first + "-" + last + "`](Engine/Network/PacketRouter" + number + ".cpp#L" + first + "-L" + last + ")\n\n"
			+ "Both arms of the `if (Flags::RouterBatching)` test call `routePacket(packet, peerId)` with the same\n"
			  "arguments, so the flag no longer changes behaviour. The half-open range ["
			+ first + ", " + end
			+ ") is all that\n"
			  "differs between them, and `pending_[peerId]` is read twice.\n\n"
			  "```cpp\n"
			  "void PacketRouter::flushPending(const PeerId peerId, std::vector<Packet>& outPackets)\n"
			  "{\n"
			  "\tif (Flags::RouterBatching) {\n"
			  "\t\tfor (auto& packet : pending_[peerId]) {\n"
			  "\t\t\tif (packet.reliability == Reliability::Reliable || packet.channel != Channel::Ordered) {\n"
			  "\t\t\t\toutPackets.push_back(routePacket(packet, peerId, RouteOptions{ .batched = true,\n"
			  "\t\t\t\t                                                                 .priority = packet.priority,\n"
			  "\t\t\t\t                                                                 .deadline = clock_->now() + kFlushBudget }));\n"
			  "\t\t\t}\n"
			  "\t\t}\n"
			  "\t} else {\n"
			  "\t\toutPackets.push_back(routePacket(pending_[peerId].front(), peerId, RouteOptions{ }));\n"
			  "\t}\n"
			  "}\n"
			  "```\n\n"
			  "- Keep one call and drop the flag test, or\n"
			  "- make the branches differ the way the flag's description says (`batched` only when on).\n\n"
			  "```suggestion\n"
			  "\toutPackets.push_back(routePacket(packet, peerId, options));\n"
			  "```\n\n";
	}

	/// \brief A report with `aFindings` findings: about 1.3 KB each over a
	/// half-kilobyte frame, so 20 findings is about 27 KB.
	[[nodiscard]] inline auto synthetic_review_report(const std::size_t aFindings) -> std::string
	{
		auto report = std::string{ "# Review of #4242\n\n"
								   "**Verdict:** Ready with comments\n\n"
								   "The change moves packet routing behind `Flags::RouterBatching` and adds a per-peer pending queue. The\n"
								   "routing itself reads correctly; the comments below are about duplicated branches and two places where\n"
								   "the queue can grow without a bound.\n\n"
								   "## Worth a look\n\n" };
		for (std::size_t index = 0U; index < aFindings; ++index) {
			report += synthetic_review_finding(index);
		}
		report += "## Not reviewed\n\n"
				  "- `Engine/Network/Legacy/*`: generated stubs, unchanged in behaviour.\n"
				  "- The Windows-only socket path, which the tests do not build here.\n";
		return report;
	}
} // namespace bpr::test

#endif
