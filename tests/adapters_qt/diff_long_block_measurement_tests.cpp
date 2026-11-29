#include "diff_publication_fixture.hpp"
#include "product_diff.hpp"

#include "bpr/core/diff_compute.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/measured_alignment_axis.hpp"

#include <QAbstractTextDocumentLayout>
#include <QApplication>
#include <QElapsedTimer>
#include <QFont>
#include <QFontDatabase>
#include <QPlainTextEdit>
#include <QScrollBar>
#include <QString>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QTextLayout>
#include <QTimer>
#include <QtGlobal>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;

	auto expect(const bool aCondition, const std::string_view aMessage) -> void
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	template <typename Identity>
	[[nodiscard]] constexpr auto opaque(const std::uint8_t aSeed) -> Identity
	{
		auto bytes    = std::array<std::uint8_t, 32U>{ };
		bytes.front() = aSeed;
		bytes.back()  = static_cast<std::uint8_t>(aSeed ^ 0xA5U);
		return Identity{ bytes };
	}

	[[nodiscard]] constexpr auto blob(const std::uint8_t aSeed) -> core::git_blob_oid
	{
		auto bytes = std::array<std::uint8_t, 32U>{ };
		for (std::size_t index = 0U; index < 20U; ++index) {
			bytes[index] = static_cast<std::uint8_t>(aSeed + index);
		}
		return core::git_blob_oid{ core::git_hash_algorithm::sha1, bytes };
	}

	[[nodiscard]] auto key(const core::diff_options& aOptions, const std::uint8_t aSeed) -> core::file_comparison_key
	{
		const auto digest = core::options_digest(aOptions);
		expect(digest.has_value(), "fixture options normalize");
		const auto scope     = opaque<core::pull_request_authority_scope_id>(11U);
		const auto authority = core::pull_request_authority{
			.Profile         = core::host_profile_id{ 10U },
			.ProfileRevision = core::github_profile_revision{ 20U },
			.Host            = core::git_host_id{ 30U },
			.HostAuthority   = opaque<core::host_authority_fingerprint>(13U),
			.Account         = core::github_account_id{ 40U },
			.Viewer          = core::github_viewer_actor_id{ 50U },
			.Repository      = core::repository_id{ 101U },
			.Cache           = opaque<core::repository_cache_scope_id>(14U),
			.PullRequest     = core::pull_request_id{ 202U },
			.Number          = core::pull_request_number{ 17U },
			.Scope           = scope,
		};
		return {
			.Authority   = authority,
			.Repository  = authority.Repository,
			.PullRequest = authority.PullRequest,
			.LeftAnchor  = {
				.Authority   = scope,
				.Incarnation = opaque<core::epoch_catalog_incarnation_id>(12U),
				.Kind        = core::comparison_anchor_kind::epoch_base,
				.Epoch       = core::epoch_ordinal{ static_cast<std::int64_t>(1U + aSeed) },
			},
			.RightAnchor = {
				.Authority   = scope,
				.Incarnation = opaque<core::epoch_catalog_incarnation_id>(12U),
				.Kind        = core::comparison_anchor_kind::epoch_head,
				.Epoch       = core::epoch_ordinal{ static_cast<std::int64_t>(2U + aSeed) },
			},
			.LeftBlob  = blob(static_cast<std::uint8_t>(21U + aSeed)),
			.RightBlob = blob(static_cast<std::uint8_t>(51U + aSeed)),
			.File      = opaque<core::file_identity>(static_cast<std::uint8_t>(31U + aSeed)),
			.Options   = *digest,
			.Algorithm = core::supported_diff_algorithm_revision,
		};
	}

	[[nodiscard]] auto computed(const std::string_view aLeft, const std::string_view aRight, const std::uint8_t aSeed) -> core::computed_file_diff
	{
		const auto options = core::diff_options{ };
		auto       left    = std::vector<std::uint8_t>{ aLeft.begin(), aLeft.end() };
		auto       right   = std::vector<std::uint8_t>{ aRight.begin(), aRight.end() };
		const auto outcome = bpr::tests::product_file_diff({
			.Key        = key(options, aSeed),
			.Options    = options,
			.LeftBytes  = std::span<const std::uint8_t>{ left },
			.RightBytes = std::span<const std::uint8_t>{ right },
		});
		expect(outcome.Reason == core::diff_reason_code::none && outcome.Result.has_value(), "fixture diff computes");
		return *outcome.Result;
	}

	[[nodiscard]] auto context(const core::computed_file_diff& aDiff, const std::uint64_t aRequest) -> core::diff_request_context
	{
		return {
			.Request            = core::request_id{ aRequest },
			.ApplicationSession = core::application_session_id{ 1U },
			.Key                = aDiff.Alignment.Key,
			.Generation         = core::request_generation{ aRequest },
		};
	}

	/// One minified-looking line, the shape a bundled or generated file has.
	[[nodiscard]] auto long_line(const std::size_t aCharacters) -> std::string
	{
		auto line = std::string{ };
		line.reserve(aCharacters + 32U);
		for (std::size_t item = 0U; line.size() < aCharacters; ++item) {
			line += "value_" + std::to_string(item % 9'973U) + ":[" + std::to_string(item) + "],";
		}
		line.resize(aCharacters);
		return line;
	}

	/// Short lines around one long line, with a changed line on each side of it.
	[[nodiscard]] auto comparison_text(const std::string& aLongLine) -> std::pair<std::string, std::string>
	{
		auto left  = std::string{ };
		auto right = std::string{ };
		for (std::size_t line = 0U; line < 400U; ++line) {
			if (line == 200U) {
				left += aLongLine + '\n';
				right += aLongLine + '\n';
				continue;
			}
			const auto suffix = std::to_string(line) + '\n';
			left += (line % 50U == 0U ? "earlier-change-" : "stable-context-") + suffix;
			right += (line % 50U == 0U ? "later-change-" : "stable-context-") + suffix;
		}
		return { std::move(left), std::move(right) };
	}

	/// Lays the line out whole, as one native block measurement would.
	[[nodiscard]] auto whole_layout_ms(const QPlainTextEdit& aPane, const QString& aText) -> double
	{
		auto layout = QTextLayout{ aText, aPane.document()->defaultFont(), aPane.viewport() };
		layout.setTextOption(aPane.document()->defaultTextOption());
		auto timer = QElapsedTimer{ };
		timer.start();
		layout.beginLayout();
		for (auto line = layout.createLine(); line.isValid(); line = layout.createLine()) {
			line.setLineWidth(1.0e9);
		}
		layout.endLayout();
		return static_cast<double>(timer.nsecsElapsed()) / 1.0e6;
	}

	struct pulse_gaps
	{
		double LongestMs = 0.0;
		int    Pulses    = 0;
	};

	/// Publishes and settles while a 1 ms timer records the longest gap
	/// between its callbacks: the longest the GUI thread was held.
	[[nodiscard]] auto settle_with_pulse(qt::diff_workbench& aWorkbench, const std::shared_ptr<const core::computed_file_diff>& aDiff, const std::uint64_t aRequest) -> pulse_gaps
	{
		auto gaps  = pulse_gaps{ };
		auto clock = QElapsedTimer{ };
		auto pulse = QTimer{ };
		pulse.setInterval(1);
		QObject::connect(&pulse, &QTimer::timeout, &aWorkbench, [&] {
			gaps.LongestMs = std::max(gaps.LongestMs, static_cast<double>(clock.nsecsElapsed()) / 1.0e6);
			++gaps.Pulses;
			clock.restart();
		});
		const auto selected = context(*aDiff, aRequest);
		aWorkbench.set_loading(selected);
		aWorkbench.publish(bpr::qt::test::prepare_publication({ .Context = selected, .Result = aDiff }));
		clock.start();
		pulse.start();
		auto deadline = QElapsedTimer{ };
		deadline.start();
		do {
			QApplication::processEvents();
		} while ((aWorkbench.geometry_pending() || aWorkbench.current_result() != aDiff) && deadline.elapsed() < 60'000);
		pulse.stop();
		expect(!aWorkbench.geometry_pending() && aWorkbench.current_result() == aDiff, "measurement settles");
		return gaps;
	}

	/// The pane's own answer, block by block, from an identical pane whose
	/// native layouts leave the measured pane's untouched.
	[[nodiscard]] auto native_boundaries(QPlainTextEdit& aOracle) -> std::vector<qreal>
	{
		auto* const document = aOracle.document();
		auto        result   = std::vector<qreal>{ document->documentMargin() };
		for (auto block = document->begin(); block.isValid(); block = block.next()) {
			result.push_back(result.back() + document->documentLayout()->blockBoundingRect(block).height());
		}
		return result;
	}

	/// Formats that change the font across piece boundaries.
	[[nodiscard]] auto crossing_formats(const qsizetype aLength) -> QList<QTextLayout::FormatRange>
	{
		auto bold = QTextCharFormat{ };
		bold.setFontWeight(QFont::Bold);
		auto large = QTextCharFormat{ };
		large.setFontPointSize(QFont{ }.pointSizeF() * 1.75);
		auto italic = QTextCharFormat{ };
		italic.setFontItalic(true);
		auto ranges = QList<QTextLayout::FormatRange>{ };
		for (qsizetype start = 0; start + 64 < aLength; start += 997) {
			ranges.push_back({ .start = static_cast<int>(start), .length = 64, .format = start % 2 == 0 ? bold : italic });
		}
		// One taller run in a later piece, astride the first boundary's
		// neighbourhood, so the tallest metrics are not the first piece's.
		ranges.push_back({ .start = static_cast<int>(aLength * 3 / 5), .length = 40, .format = large });
		return ranges;
	}

	struct exactness_case
	{
		std::string Name;
		QString     Text;
		QFont       Font;
		bool        Formatted = false;
	};

	void apply_formats(QPlainTextEdit& aPane)
	{
		for (auto block = aPane.document()->begin(); block.isValid(); block = block.next()) {
			if (block.length() > 1'000) {
				block.layout()->setFormats(crossing_formats(block.length() - 1));
			}
		}
	}

	/// AC3: a pane measured in pieces has the pane's own heights, exactly.
	void check_exact_heights(const exactness_case& aCase)
	{
		auto pane   = QPlainTextEdit{ };
		auto oracle = QPlainTextEdit{ };
		// Shown first and then filled, as the workbench fills its panes.
		const auto setUp = [&](QPlainTextEdit& aPane) {
			aPane.setLineWrapMode(QPlainTextEdit::NoWrap);
			aPane.setFont(aCase.Font);
			aPane.resize(640, 360);
			aPane.show();
			QApplication::processEvents();
			aPane.setPlainText(aCase.Text);
			if (aCase.Formatted) {
				apply_formats(aPane);
			}
		};
		setUp(pane);
		setUp(oracle);
		QApplication::processEvents();
		const auto lines    = static_cast<std::uint32_t>(pane.document()->blockCount());
		const auto expected = native_boundaries(oracle);
		auto       heights  = qt::pane_block_heights{ };
		auto       result   = std::optional<qt::pane_line_measurements>{ };
		auto       pieces   = std::uint32_t{ 0U };
		for (auto attempt = 0; attempt < 4 && !result; ++attempt) {
			auto measurement = qt::plain_text_pane_measurement{ pane, lines, heights };
			auto progress    = measurement.advance(0U);
			while (progress == qt::pane_measurement_progress::pending) {
				progress = measurement.advance(1U);
			}
			pieces = std::max(pieces, measurement.measured_pieces());
			if (progress == qt::pane_measurement_progress::complete && measurement.result() != nullptr) {
				result = *measurement.result();
			}
			QApplication::processEvents();
		}
		expect(result.has_value(), aCase.Name + ": the piecewise measurement completes");
		expect(pieces > 1U, aCase.Name + ": the long blocks were measured in pieces");
		expect(result->Boundaries == expected, aCase.Name + ": every boundary equals the pane's own native answer");
		if (aCase.Formatted) {
			// The taller run is in a later piece, so only combining every
			// piece finds the line's height.
			expect(expected[81] - expected[80] > expected[1] - expected[0], aCase.Name + ": the long block is taller than a plain row");
		}
		std::cout << "exact " << aCase.Name << " lines=" << lines << " pieces=" << pieces << '\n';
	}

	[[nodiscard]] auto repeated(const QString& aUnit, const qsizetype aLength) -> QString
	{
		auto text = QString{ };
		while (text.size() < aLength) {
			text += aUnit;
		}
		return text;
	}

	void check_exactness()
	{
		const auto ascii  = QString::fromStdString(long_line(40'000U));
		const auto mixed  = repeated(QStringLiteral("alpha \u65E5\u672C\u8A9E beta \u0395\u03BB\u03BB\u03B7\u03BD\u03B9\u03BA\u03AC gamma \u0627\u0644\u0639\u0631\u0628\u064A\u0629 delta \U0001F600\U0001F44D\U0001F3FD e\u0301psilon\tzeta "), 40'000);
		const auto spaced = QStringLiteral("    ") + repeated(QStringLiteral("word\tother  "), 30'000) + QStringLiteral("tail   ");
		// The long blocks sit off the first and the last screen, which a
		// pane lays out natively to paint and to size its vertical range.
		const auto around = [](const QString& aLong) {
			auto padding = QString{ };
			for (auto line = 0; line < 80; ++line) {
				padding += QStringLiteral("short line %1\n").arg(line);
			}
			return padding + aLong + QStringLiteral("\nbetween\n") + aLong.left(20'000) + QStringLiteral("\n") + padding + QStringLiteral("last line");
		};
		const auto fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);
		auto       large = QFont{ };
		large.setPointSizeF(large.pointSizeF() * 1.5);
		check_exact_heights({ .Name = "ascii-fixed", .Text = around(ascii), .Font = fixed });
		check_exact_heights({ .Name = "ascii-default", .Text = around(ascii), .Font = QFont{ } });
		check_exact_heights({ .Name = "mixed-scripts", .Text = around(mixed), .Font = fixed });
		check_exact_heights({ .Name = "mixed-scripts-large", .Text = around(mixed), .Font = large });
		check_exact_heights({ .Name = "spaces-and-tabs", .Text = around(spaced), .Font = fixed });
		check_exact_heights({ .Name = "formatted", .Text = around(ascii), .Font = fixed, .Formatted = true });
		check_exact_heights({ .Name = "formatted-mixed", .Text = around(mixed), .Font = QFont{ }, .Formatted = true });
	}
} // namespace

auto main(int aArgc, char** aArgv) -> int
{
	auto application = QApplication{ aArgc, aArgv };
	check_exactness();

	// AC2: long enough that laying it out whole takes several times the
	// 100 ms input target.
	auto characters = std::size_t{ 2'000'000U };
	if (const auto value = qEnvironmentVariable("BPR_LONG_BLOCK_CHARACTERS"); !value.isEmpty()) {
		characters = static_cast<std::size_t>(value.toULongLong());
	}
	const auto line              = long_line(characters);
	const auto [leftText, right] = comparison_text(line);
	const auto diff              = std::make_shared<const core::computed_file_diff>(computed(leftText, right, 7U));

	auto workbench = qt::diff_workbench{ };
	workbench.resize(1'200, 760);
	workbench.show();
	for (auto count = 0; count < 4; ++count) {
		QApplication::processEvents();
	}
	const auto wholeMs     = whole_layout_ms(*workbench.left_pane(), QString::fromStdString(line));
	const auto gaps        = settle_with_pulse(workbench, diff, 90U);
	const auto stats       = workbench.statistics();
	const auto turnMs      = static_cast<double>(stats.LongestMeasurementBatchNanoseconds) / 1.0e6;
	const auto longBlock   = workbench.left_pane()->document()->findBlockByNumber(200);
	const auto rangeBefore = workbench.left_pane()->horizontalScrollBar()->maximum();
	std::cout << "long-block characters=" << characters << " whole_layout_ms=" << wholeMs
			  << " longest_gui_gap_ms=" << gaps.LongestMs << " pulses=" << gaps.Pulses
			  << " measurement_batches=" << stats.MeasurementBatches << " restarts=" << stats.MeasurementRestarts
			  << " geometry_rebuilds=" << stats.GeometryRebuilds << " pieces=" << stats.MeasurementBlockPieces
			  << " longest_measurement_turn_ms=" << turnMs << " horizontal_range=" << rangeBefore << '\n';
	expect(longBlock.text().size() == static_cast<qsizetype>(characters), "the long block is displayed whole");
	expect(stats.GeometryRebuilds == 1U && stats.MeasurementBlockPieces > 2U, "the long block was measured in pieces");
	expect(longBlock.layout()->lineCount() == 0, "measurement did not lay the unshown long block out natively");
#if defined(NDEBUG)
	// Debug timings are nongating; an optimized build holds the target.
	expect(wholeMs > 100.0, "the long block takes longer than the input target to lay out whole");
	expect(turnMs < 100.0, "no geometry-measurement turn runs past the 100 ms input target");
#endif

	// The pane's own layout of the long block, once it is shown, gives the
	// pane its horizontal range, and the heights it already has stand.
	auto shown = QElapsedTimer{ };
	shown.start();
	expect(workbench.reveal_conversation_line(core::diff_side::left, 201U), "the long line can be revealed");
	auto deadline = QElapsedTimer{ };
	deadline.start();
	do {
		QApplication::processEvents();
	} while ((workbench.geometry_pending() || longBlock.layout()->lineCount() == 0) && deadline.elapsed() < 60'000);
	const auto rangeAfter = workbench.left_pane()->horizontalScrollBar()->maximum();
	std::cout << "long-block shown_ms=" << static_cast<double>(shown.nsecsElapsed()) / 1.0e6 << " horizontal_range=" << rangeAfter
			  << " geometry_rebuilds=" << workbench.statistics().GeometryRebuilds << '\n';
	expect(!workbench.geometry_pending() && longBlock.layout()->lineCount() > 0 && rangeAfter > rangeBefore,
		   "painting the long line gives the pane its horizontal range");
	std::cout << "diff-long-block-measurement:pass\n";
	return EXIT_SUCCESS;
}
