/// \file
/// \brief RFC-BPR-0140 ([[BPR-2558]]). Which files of an update to a reviewed
/// pull request are uninteresting, and what becomes of their receipts. Fixture
/// pairs of heads, decided by the core with the product's diff engine; no
/// clock, request or Qt.

#include "bpr/application/diff_line_matcher.hpp"
#include "bpr/core/review_ledger.hpp"
#include "bpr/core/uninteresting_updates.hpp"
#include "product_diff.hpp"

#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using reason = core::uninteresting_reason;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	auto classify(const core::update_observation& aObservation) -> core::update_classification
	{
		auto matching = application::diff_line_matching{ *tests::product_line_matcher() };
		return core::classify_update(aObservation, matching);
	}

	auto one(core::update_file aFile, const core::diff_options aOptions = { }) -> core::update_file_decision
	{
		const auto result = classify({ .EarlierReadable = true, .ChangedFiles = 1U, .Options = aOptions, .Files = { std::move(aFile) } });
		expect(result.Verdict == core::update_verdict::computed && result.Files.size() == 1U, "one file is decided");
		return result.Files.front();
	}

	// The base the pull request grew from, and the same file once main moved:
	// main edited the top of the file and the pull request changed its middle.
	constexpr auto Base       = std::string_view{ "header\none\ntwo\nthree\nfour\nfive\n" };
	constexpr auto Head       = std::string_view{ "header\none\ntwo\nTHREE\nfour\nfive\n" };
	constexpr auto MergedBase = std::string_view{ "header v2\none\ntwo\nthree\nfour\nfive\n" };
	constexpr auto MergedHead = std::string_view{ "header v2\none\ntwo\nTHREE\nfour\nfive\n" };

	/// AC02. A merge of the base that touches a reviewed file, a clean rebase,
	/// and a one-line difference.
	void a_merge_of_the_base_keeps_the_shown_change()
	{
		for (const auto policy : { core::line_ending_policy::exact, core::line_ending_policy::normalize }) {
			const auto check = [policy](const std::string& aBefore, const std::string& aAfter) {
				return one({ .Path = "a.cpp", .EarlierBase = "old\n", .EarlierHead = aBefore, .CurrentBase = "old\n", .CurrentHead = aAfter }, { .LineEndings = policy });
			};
			for (const auto* const ended : { "new\n", "new\r\n" }) {
				expect(!check(ended, "new").Uninteresting && !check("new", ended).Uninteresting, "a changed final terminator reopens the change in either direction");
			}
			expect(check("new\n", "new\r\n").Uninteresting.has_value() == (policy == core::line_ending_policy::normalize), "only normalized LF and CRLF are equivalent");
		}
		const auto merged = one({ .Path = "src/a.cpp", .EarlierBase = std::string{ Base }, .EarlierHead = std::string{ Head }, .CurrentBase = std::string{ MergedBase }, .CurrentHead = std::string{ MergedHead } });
		expect(merged.Changed && merged.Uninteresting == reason::same_shown_change, "the base touched the file; its own change is line for line the one reviewed");

		// A clean rebase onto a base that inserted lines above the change: the
		// change moved down and is the same.
		const auto rebased = one({ .Path        = "src/a.cpp",
								   .EarlierBase = std::string{ Base },
								   .EarlierHead = std::string{ Head },
								   .CurrentBase = "header\nnew1\nnew2\none\ntwo\nthree\nfour\nfive\n",
								   .CurrentHead = "header\nnew1\nnew2\none\ntwo\nTHREE\nfour\nfive\n" });
		expect(rebased.Uninteresting == reason::same_shown_change, "a rebase that moved the code around the change keeps it");

		const auto differs = one({ .Path = "src/a.cpp", .EarlierBase = std::string{ Base }, .EarlierHead = std::string{ Head }, .CurrentBase = std::string{ MergedBase }, .CurrentHead = "header v2\none\ntwo\nTHREE\nfour\nFIVE\n" });
		expect(differs.Changed && !differs.Uninteresting, "a change that differs by one line is interesting");

		const auto untouched = one({ .Path = "src/b.cpp", .EarlierBase = std::string{ Base }, .EarlierHead = std::string{ Head }, .CurrentBase = std::string{ Base }, .CurrentHead = std::string{ Head } });
		expect(!untouched.Changed && untouched.Uninteresting == reason::same_shown_change, "a file nothing touched is unchanged and uninteresting");

		const auto added = one({ .Path = "src/new.cpp", .EarlierBase = std::nullopt, .EarlierHead = "x\n", .CurrentBase = std::nullopt, .CurrentHead = "x\ny\n" });
		expect(!added.Uninteresting, "a file the pull request adds, changed again, is interesting");
	}

	/// AC02. The same inputs give the same answer.
	void the_decision_is_deterministic()
	{
		auto observation = core::update_observation{ .EarlierReadable = true, .ChangedFiles = 3U };
		observation.Files.push_back({ .Path = "z.cpp", .EarlierBase = std::string{ Base }, .EarlierHead = std::string{ Head }, .CurrentBase = std::string{ MergedBase }, .CurrentHead = std::string{ MergedHead } });
		observation.Files.push_back({ .Path = "a.cpp", .EarlierBase = std::string{ Base }, .EarlierHead = std::string{ Head }, .CurrentBase = std::string{ MergedBase }, .CurrentHead = "header v2\nONE\n" });
		observation.Files.push_back({ .Path = "m.cpp", .EarlierBase = std::string{ Base }, .EarlierHead = std::string{ Head }, .CurrentBase = std::string{ Base }, .CurrentHead = std::string{ Head } });
		observation.Files.push_back({ .Path = "a.cpp", .EarlierBase = std::string{ Base }, .EarlierHead = std::string{ Head }, .CurrentBase = std::string{ Base }, .CurrentHead = std::string{ Head } });
		const auto first  = classify(observation);
		const auto second = classify(observation);
		expect(first == second, "equal inputs, equal answers");
		expect(first.Files.size() == 3U && first.Files[0].Path == "a.cpp" && first.Files[1].Path == "m.cpp" && first.Files[2].Path == "z.cpp", "sorted by path, a file observed twice decided once");
		expect(!first.Files[0].Uninteresting && first.Changed == 2U && first.Interesting == 1U && !first.uninteresting(), "one of two changed files is interesting");
	}

	/// AC03. Whitespace under each whitespace setting.
	void whitespace_follows_my_setting()
	{
		const auto file = core::update_file{ .Path = "src/w.cpp", .EarlierBase = std::string{ Base }, .EarlierHead = std::string{ Head }, .CurrentBase = std::string{ Base }, .CurrentHead = "header\none\ntwo\n  THREE  \nfour\nfive\n" };
		expect(!one(file).Uninteresting, "with whitespace compared exactly, a whitespace edit is a different change");
		expect(one(file, { .Whitespace = core::whitespace_policy::ignore_all }).Uninteresting == reason::same_shown_change, "ignoring all whitespace, it is the same change");
		expect(!one(file, { .Whitespace = core::whitespace_policy::ignore_trailing }).Uninteresting, "ignoring trailing whitespace, leading spaces still differ");
		const auto trailing = core::update_file{ .Path = "src/w.cpp", .EarlierBase = std::string{ Base }, .EarlierHead = std::string{ Head }, .CurrentBase = std::string{ Base }, .CurrentHead = "header\none\ntwo\nTHREE \t\nfour\nfive\n" };
		expect(one(trailing, { .Whitespace = core::whitespace_policy::ignore_trailing }).Uninteresting == reason::same_shown_change, "ignoring trailing whitespace, a trailing edit is the same change");
		expect(!one(trailing).Uninteresting, "and exactly it is not");
	}

	/// AC03. Generated, Excluded and gone files.
	void generated_excluded_and_gone_files_are_uninteresting()
	{
		const auto changed   = core::update_file{ .Path = "gen/out.json", .EarlierBase = std::string{ Base }, .EarlierHead = std::string{ Head }, .CurrentBase = std::string{ Base }, .CurrentHead = "regenerated\n" };
		auto       generated = changed;
		generated.Generated  = true;
		expect(one(generated).Uninteresting == reason::generated, "a file set aside as generated");
		auto excluded     = changed;
		excluded.Excluded = true;
		expect(one(excluded).Uninteresting == reason::excluded, "an Excluded file");
		auto gone          = core::update_file{ .Path = "old.cpp", .EarlierBase = std::string{ Base }, .EarlierHead = std::string{ Head }, .CurrentBase = std::string{ MergedBase }, .CurrentHead = std::string{ MergedBase } };
		gone.InPullRequest = false;
		expect(one(gone).Uninteresting == reason::left_pull_request, "a file no longer in the pull request");
		auto binary = core::update_file{ .Path = "img.png", .EarlierBase = std::string{ "\x89PNG\0a", 6U }, .EarlierHead = std::string{ "\x89PNG\0b", 6U }, .CurrentBase = std::string{ "\x89PNG\0a", 6U }, .CurrentHead = std::string{ "\x89PNG\0c", 6U } };
		expect(!one(binary).Uninteresting, "a binary file whose bytes moved is interesting");
		auto unreadable       = changed;
		unreadable.Unreadable = true;
		expect(!one(unreadable).Uninteresting, "a file whose side could not be read is interesting");
	}

	/// AC04. An unreadable returning point and 301 files.
	void uncomputable_updates_are_all_interesting()
	{
		auto observation = core::update_observation{ .EarlierReadable = false, .ChangedFiles = 1U };
		observation.Files.push_back({ .Path = "src/a.cpp", .EarlierBase = std::string{ Base }, .EarlierHead = std::string{ Head }, .CurrentBase = std::string{ MergedBase }, .CurrentHead = std::string{ MergedHead } });
		const auto unreadable = classify(observation);
		expect(unreadable.Verdict == core::update_verdict::earlier_unreadable && !unreadable.Files.front().Uninteresting && !unreadable.uninteresting(), "the returning point cannot be read: everything is interesting");

		auto many = core::update_observation{ .EarlierReadable = true, .ChangedFiles = core::maximum_update_files + 1U };
		many.Files.push_back({ .Path = "src/a.cpp", .EarlierBase = std::string{ Base }, .EarlierHead = std::string{ Head }, .CurrentBase = std::string{ MergedBase }, .CurrentHead = std::string{ MergedHead } });
		const auto large = classify(many);
		expect(large.Verdict == core::update_verdict::too_many_files && !large.Files.front().Uninteresting && large.Interesting == 301U && !large.uninteresting(), "301 files: everything is interesting");

		auto exactly = core::update_observation{ .EarlierReadable = true, .ChangedFiles = core::maximum_update_files };
		exactly.Files.push_back({ .Path = "src/a.cpp", .EarlierBase = std::string{ Base }, .EarlierHead = std::string{ Head }, .CurrentBase = std::string{ MergedBase }, .CurrentHead = std::string{ MergedHead } });
		expect(classify(exactly).uninteresting(), "300 files are still classified");
		expect(core::name(core::update_verdict::too_many_files) == "too_many_files", "verdict names");
	}

	auto material(const std::uint8_t aValue) -> core::file_material_id
	{
		auto bytes = std::array<std::uint8_t, 32>{ };
		bytes.fill(aValue);
		return core::file_material_id{ bytes };
	}

	/// AC05. The receipt's origin and Show as new.
	void an_uninteresting_receipt_carries_with_its_origin()
	{
		const auto file    = core::file_identity_of("src/a.cpp");
		const auto read    = core::file_receipt{ .File = file, .Material = material(1U), .Read = core::file_read_state::read, .Accepted = true };
		const auto moved   = core::file_material_observation{ .File = file, .Material = material(2U) };
		const auto carried = core::carry_babysat(read, moved, reason::same_shown_change);
		expect(carried.Disposition == core::receipt_carry_over::carried_uninteresting, "carried");
		expect(carried.Receipt.Material == material(2U) && carried.Receipt.Read == core::file_read_state::read && carried.Receipt.Accepted, "read state and Accepted kept on the new material");
		expect(carried.Receipt.Origin == reason::same_shown_change, "the origin names babysitting's reason");

		const auto reopened = core::carry_babysat(read, moved, std::nullopt);
		expect(reopened == core::carry_over(read, moved) && reopened.Receipt.Read == core::file_read_state::unread && !reopened.Receipt.Accepted && !reopened.Receipt.Origin,
			   "an interesting file is reopened as today");
		expect(core::carry_babysat(read, { .File = file, .Material = material(1U) }, reason::generated).Receipt == read, "unchanged material is retained as it was");

		const auto shown = core::apply(carried.Receipt, { .File = file, .Material = material(2U), .Kind = core::file_receipt_command_kind::show_as_new });
		expect(shown.Changed && shown.Receipt.Read == core::file_read_state::unread && !shown.Receipt.Accepted && !shown.Receipt.Origin, "Show as new returns it to unread and unaccepted");
		const auto presented = core::apply(carried.Receipt, { .File = file, .Material = material(2U), .Kind = core::file_receipt_command_kind::mark_seen });
		expect(!presented.Changed && presented.Receipt.Origin == reason::same_shown_change, "presenting a carried read file keeps its origin");
		const auto revoked = core::apply(carried.Receipt, { .File = file, .Material = material(2U), .Kind = core::file_receipt_command_kind::revoke_acceptance });
		expect(revoked.Changed && !revoked.Receipt.Origin, "a press makes the receipt mine");
		expect(core::name(core::file_receipt_command_kind::show_as_new) == "show_as_new" && core::name(reason::left_pull_request) == "left_pull_request"
				   && core::words(reason::same_shown_change) == "same change as you saw" && core::name(core::receipt_carry_over::carried_uninteresting) == "carried_uninteresting",
			   "names and words");
	}
} // namespace

auto main() -> int
{
	a_merge_of_the_base_keeps_the_shown_change();
	the_decision_is_deterministic();
	whitespace_follows_my_setting();
	generated_excluded_and_gone_files_are_uninteresting();
	uncomputable_updates_are_all_interesting();
	an_uninteresting_receipt_carries_with_its_origin();
	std::cout << "uninteresting-updates-tests:pass\n";
	return EXIT_SUCCESS;
}
