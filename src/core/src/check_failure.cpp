#include "bpr/core/check_failure.hpp"

#include "bpr/core/utf8.hpp"

#include <algorithm>
#include <utility>

namespace bpr::core {
	namespace {
		/// `aText` cut to `aBytes` at a character's boundary.
		[[nodiscard]] auto cut_text(std::string aText, const std::size_t aBytes) -> std::string
		{
			if (aText.size() > aBytes) {
				aText.resize(aBytes);
				while (!aText.empty() && (static_cast<unsigned char>(aText.back()) & 0xC0U) == 0x80U) {
					aText.pop_back();
				}
				if (!aText.empty() && static_cast<unsigned char>(aText.back()) >= 0xC0U) {
					aText.pop_back();
				}
			}
			return aText;
		}

		/// The first line of `aText`, cut to `aBytes`.
		[[nodiscard]] auto one_line(std::string aText, const std::size_t aBytes) -> std::string
		{
			if (const auto newline = aText.find_first_of("\r\n"); newline != std::string::npos) {
				aText.resize(newline);
			}
			return cut_text(std::move(aText), aBytes);
		}

		[[nodiscard]] auto full_hex(const std::string_view aOid) noexcept -> bool
		{
			return aOid.size() == 40U && std::ranges::all_of(aOid, [](const char aByte) { return (aByte >= '0' && aByte <= '9') || (aByte >= 'a' && aByte <= 'f'); });
		}

		[[nodiscard]] auto line_ok(const std::string_view aText, const std::size_t aBytes) noexcept -> bool
		{
			return aText.size() <= aBytes && aText.find_first_of("\r\n") == std::string_view::npos && utf8::valid(aText);
		}

		/// Whether every line of `aText` is behind `> ` (or is `>` alone).
		[[nodiscard]] auto quoted(const std::string_view aText) noexcept -> bool
		{
			auto begin = std::size_t{ 0U };
			while (begin < aText.size()) {
				const auto end  = aText.find('\n', begin);
				const auto line = aText.substr(begin, end == std::string_view::npos ? std::string_view::npos : end - begin);
				if (line != ">" && !line.starts_with("> ")) {
					return false;
				}
				if (end == std::string_view::npos) {
					break;
				}
				begin = end + 1U;
			}
			return true;
		}

		[[nodiscard]] auto valid_check(const check_failure& aCheck) -> bool
		{
			return !aCheck.Name.empty() && line_ok(aCheck.Name, maximum_check_name_bytes) && line_ok(aCheck.Producer, maximum_check_producer_bytes)
				&& line_ok(aCheck.Conclusion, maximum_check_conclusion_bytes) && line_ok(aCheck.DetailsUrl, maximum_check_details_bytes)
				&& (aCheck.Commit.empty() || full_hex(aCheck.Commit)) && utf8::valid(aCheck.Summary) && quoted(aCheck.Summary)
				// Each line gains two bytes and a line break may be added.
				&& aCheck.Summary.size() <= (maximum_check_summary_bytes * 3U) + 2U;
		}
	} // namespace

	auto quote_provider_text(const std::string_view aText) -> std::string
	{
		auto out   = std::string{ };
		auto begin = std::size_t{ 0U };
		while (begin < aText.size()) {
			auto end  = aText.find('\n', begin);
			auto line = aText.substr(begin, end == std::string_view::npos ? std::string_view::npos : end - begin);
			if (line.ends_with('\r')) {
				line.remove_suffix(1U);
			}
			if (!out.empty()) {
				out.push_back('\n');
			}
			out += line.empty() ? std::string_view{ ">" } : std::string_view{ "> " };
			out += line;
			if (end == std::string_view::npos) {
				break;
			}
			begin = end + 1U;
		}
		return out;
	}

	auto bound_check_failures(std::vector<check_failure_input> aChecks, std::string aHead) -> std::optional<supplement_check_failure>
	{
		if (aChecks.empty() || !full_hex(aHead)) {
			return std::nullopt;
		}
		auto material = supplement_check_failure{ .Head = std::move(aHead) };
		if (aChecks.size() > maximum_check_failures) {
			material.Omitted = aChecks.size() - maximum_check_failures;
			aChecks.resize(maximum_check_failures);
		}
		for (auto& input : aChecks) {
			const auto texts = { std::string_view{ input.Name }, std::string_view{ input.Producer }, std::string_view{ input.Conclusion }, std::string_view{ input.Summary },
								 std::string_view{ input.DetailsUrl } };
			if (!std::ranges::all_of(texts, [](const std::string_view aText) { return utf8::valid(aText); }) || (!input.Commit.empty() && !full_hex(input.Commit))) {
				return std::nullopt;
			}
			auto check = check_failure{
				.Name       = one_line(std::move(input.Name), maximum_check_name_bytes),
				.Producer   = one_line(std::move(input.Producer), maximum_check_producer_bytes),
				.Conclusion = one_line(std::move(input.Conclusion), maximum_check_conclusion_bytes),
				.SummaryCut = input.Summary.size() > maximum_check_summary_bytes,
				.DetailsUrl = input.DetailsUrl.size() <= maximum_check_details_bytes && input.DetailsUrl.find_first_of("\r\n") == std::string::npos ? std::move(input.DetailsUrl) : std::string{ },
				.Commit     = std::move(input.Commit),
			};
			check.Summary = quote_provider_text(cut_text(std::move(input.Summary), maximum_check_summary_bytes));
			if (check.Name.empty()) {
				return std::nullopt;
			}
			material.Checks.push_back(std::move(check));
		}
		if (!valid(material)) {
			return std::nullopt;
		}
		return material;
	}

	auto valid(const supplement_check_failure& aMaterial) -> bool
	{
		return !aMaterial.Checks.empty() && aMaterial.Checks.size() <= maximum_check_failures && full_hex(aMaterial.Head) && std::ranges::all_of(aMaterial.Checks, valid_check);
	}

	auto stable_name(const check_chip_state aState) noexcept -> std::string_view
	{
		switch (aState) {
		case check_chip_state::current:    return "current";
		case check_chip_state::head_moved: return "head-moved";
		case check_chip_state::gone:       return "gone";
		}
		return "unknown";
	}

	auto decide_check_chip(const std::string_view aCommit, const std::string_view aHead, const bool aListed) noexcept -> check_chip_state
	{
		if (!aListed) {
			return check_chip_state::gone;
		}
		if (!aCommit.empty() && !aHead.empty() && aCommit != aHead) {
			return check_chip_state::head_moved;
		}
		return check_chip_state::current;
	}
} // namespace bpr::core
