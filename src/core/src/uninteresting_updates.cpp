#include "bpr/core/uninteresting_updates.hpp"

#include "bpr/core/diff_compute_components.hpp"
#include "bpr/core/local_changes.hpp"
#include "bpr/core/returning_review.hpp"

#include <algorithm>
#include <iterator>
#include <utility>

namespace bpr::core {
	namespace {
		/// \brief One line a change shows: removed or added, as the options
		/// compare it.
		struct shown_line
		{
			bool                      Added = false;
			std::vector<std::uint8_t> Text;

			auto operator<=>(const shown_line&) const = default;
		};

		[[nodiscard]] constexpr auto blank(const std::uint8_t aByte) noexcept -> bool
		{
			return aByte == 0x20U || aByte == 0x09U;
		}

		/// \brief One line's content as the diff engine compares it: blanks
		/// dropped or trailing ones trimmed as the whitespace policy says, and
		/// the ending kept unless line endings are normalized.
		[[nodiscard]] auto compared_line(const decoded_text_document& aDocument, const decoded_text_line& aLine, const diff_options& aOptions) -> std::vector<std::uint8_t>
		{
			const auto content = std::span<const std::uint8_t>{ aDocument.Bytes }.subspan(static_cast<std::size_t>(aLine.Content.Begin),
																						  static_cast<std::size_t>(aLine.Content.End - aLine.Content.Begin));
			auto       text    = std::vector<std::uint8_t>{ };
			text.reserve(content.size() + 2U);
			std::ranges::copy_if(content, std::back_inserter(text), [&aOptions](const std::uint8_t aByte) { return aOptions.Whitespace != whitespace_policy::ignore_all || !blank(aByte); });
			if (aOptions.Whitespace == whitespace_policy::ignore_trailing) {
				while (!text.empty() && blank(text.back())) {
					text.pop_back();
				}
			}
			if (aOptions.LineEndings == line_ending_policy::exact && aLine.Ending == text_line_ending::crlf) {
				text.push_back('\r');
			}
			if (aLine.Ending != text_line_ending::none) {
				text.push_back('\n');
			}
			return text;
		}

		/// \brief The lines one comparison removes and adds, hunk by hunk:
		/// each hunk's removed lines, then its added lines.
		[[nodiscard]] auto shown_lines(const computed_material_diff& aDiff, const diff_options& aOptions) -> std::vector<shown_line>
		{
			static const auto empty = decoded_text_document{ };
			const auto&       left  = aDiff.LeftDocument ? *aDiff.LeftDocument : empty;
			const auto&       right = aDiff.RightDocument ? *aDiff.RightDocument : empty;
			auto              lines = std::vector<shown_line>{ };
			const auto        take  = [&lines, &aOptions](const decoded_text_document& aDocument, const std::uint32_t aBegin, const std::uint32_t aEnd, const bool aAdded) {
				for (auto index = aBegin; index < aEnd && index < aDocument.Lines.size(); ++index) {
					lines.push_back({ .Added = aAdded, .Text = compared_line(aDocument, aDocument.Lines[index], aOptions) });
				}
			};
			for (const auto& hunk : change_hunks(aDiff)) {
				take(left, hunk.LeftBegin, hunk.LeftEnd, false);
				take(right, hunk.RightBegin, hunk.RightEnd, true);
			}
			return lines;
		}

		[[nodiscard]] auto bytes_of(const std::optional<std::string>& aSide) -> std::optional<std::span<const std::uint8_t>>
		{
			if (!aSide) {
				return std::nullopt;
			}
			return std::span<const std::uint8_t>{ reinterpret_cast<const std::uint8_t*>(aSide->data()), aSide->size() };
		}

		/// \brief One end's change, computed by the review's engine; none when
		/// it cannot be.
		[[nodiscard]] auto compute_change(std::string_view aPath, const std::optional<std::string>& aBase, const std::optional<std::string>& aHead, const diff_options& aOptions,
										  diff_components& aComponents) -> std::optional<computed_material_diff>
		{
			const auto left  = bytes_of(aBase);
			const auto right = bytes_of(aHead);
			const auto key   = returning_comparison(aPath, left, right, aOptions);
			if (!key) {
				return std::nullopt;
			}
			auto outcome = compute_material_diff({ .Key = *key, .Options = aOptions, .LeftBytes = left, .RightBytes = right, .Limits = { } }, aComponents);
			return std::move(outcome.Result);
		}

		[[nodiscard]] auto text(const computed_material_diff& aDiff) noexcept -> bool
		{
			return aDiff.Alignment.Content == diff_content_state::text && (!aDiff.Alignment.Key.LeftPresent || aDiff.LeftDocument.has_value())
				&& (!aDiff.Alignment.Key.RightPresent || aDiff.RightDocument.has_value());
		}

		[[nodiscard]] auto unchanged(const update_file& aFile) noexcept -> bool
		{
			return aFile.EarlierBase == aFile.CurrentBase && aFile.EarlierHead == aFile.CurrentHead;
		}

		/// \brief The first of the four reasons that holds, or none.
		[[nodiscard]] auto reason_for(const update_file& aFile, const diff_options& aOptions, diff_components& aComponents) -> std::optional<uninteresting_reason>
		{
			if (!aFile.Unreadable && same_shown_change(aFile, aOptions, aComponents) == std::optional{ true }) {
				return uninteresting_reason::same_shown_change;
			}
			if (aFile.InPullRequest && aFile.Generated) {
				return uninteresting_reason::generated;
			}
			if (aFile.Excluded) {
				return uninteresting_reason::excluded;
			}
			if (!aFile.InPullRequest) {
				return uninteresting_reason::left_pull_request;
			}
			return std::nullopt;
		}
	} // namespace

	auto name(const update_verdict aVerdict) noexcept -> std::string_view
	{
		switch (aVerdict) {
		case update_verdict::computed:
			return "computed";
		case update_verdict::earlier_unreadable:
			return "earlier_unreadable";
		case update_verdict::too_many_files:
			return "too_many_files";
		}
		return "computed";
	}

	auto same_shown_change(const update_file& aFile, const diff_options& aOptions, diff_components& aComponents) -> std::optional<bool>
	{
		if (unchanged(aFile)) {
			return true;
		}
		const auto earlier = compute_change(aFile.Path, aFile.EarlierBase, aFile.EarlierHead, aOptions, aComponents);
		const auto current = compute_change(aFile.Path, aFile.CurrentBase, aFile.CurrentHead, aOptions, aComponents);
		if (!earlier || !current) {
			return std::nullopt;
		}
		if (!text(*earlier) || !text(*current)) {
			return false;
		}
		return shown_lines(*earlier, aOptions) == shown_lines(*current, aOptions);
	}

	auto classify_update(const update_observation& aObservation, diff_components& aComponents) -> update_classification
	{
		auto files = std::vector<const update_file*>{ };
		files.reserve(aObservation.Files.size());
		for (const auto& file : aObservation.Files) {
			files.push_back(&file);
		}
		std::ranges::stable_sort(files, { }, [](const update_file* aFile) -> std::string_view { return aFile->Path; });
		const auto duplicate = std::ranges::unique(files, { }, [](const update_file* aFile) -> std::string_view { return aFile->Path; });
		files.erase(duplicate.begin(), duplicate.end());

		auto result = update_classification{ };
		if (!aObservation.EarlierReadable) {
			result.Verdict = update_verdict::earlier_unreadable;
		} else if (aObservation.ChangedFiles > maximum_update_files || files.size() > maximum_update_files) {
			result.Verdict = update_verdict::too_many_files;
		}
		const auto computed = result.Verdict == update_verdict::computed;
		result.Files.reserve(files.size());
		for (const auto* file : files) {
			auto decision    = update_file_decision{ .Path = file->Path, .Changed = !unchanged(*file) };
			decision.Changed = decision.Changed || file->Unreadable;
			if (computed) {
				decision.Uninteresting = reason_for(*file, aObservation.Options, aComponents);
			}
			result.Changed += decision.Changed ? 1U : 0U;
			result.Interesting += decision.Changed && !decision.Uninteresting ? 1U : 0U;
			result.Files.push_back(std::move(decision));
		}
		if (!computed) {
			result.Interesting = std::max(result.Changed, aObservation.ChangedFiles);
			result.Changed     = result.Interesting;
		}
		return result;
	}
} // namespace bpr::core
