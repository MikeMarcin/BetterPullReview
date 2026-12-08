#include "../support/diagnostic_files.hpp"
#include "private_data_root.hpp"
#include "public_path_poll.hpp"

#include "../support/sparse_file.hpp"

#include "../../src/app/src/github_application_fixture_access.hpp"
#include "bpr/adapters/sqlite/agent_setup_store.hpp"
#include "bpr/adapters/sqlite/storage_root.hpp"
#include "bpr/adapters/sqlite/workbench_settings_store.hpp"
#include "bpr/core/profile_data_reset.hpp"
#include "bpr/qt/agent_setup_settings.hpp"
#include "bpr/qt/agent_setup_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/destructive_question.hpp"
#include "bpr/qt/profile_data_reset_views.hpp"

#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/dif_runtime.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/github_conversation_model.hpp"
#include "bpr/qt/private_review_panel.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/review_draft_editor.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/side_chat_panel.hpp"
#include "bpr/qt/tour_agent_panel.hpp"
#include "bpr/qt/tour_side_chat.hpp"
#include "bpr/qt/workbench_drawer.hpp"
#include <QMenu>
#include <QToolButton>

#include <QAction>
#include <QApplication>
#include <QByteArray>
#include <QCheckBox>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QItemSelectionModel>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QSpinBox>
#include <QSplitter>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QThread>
#include <QToolButton>
#include <QTreeView>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;

	using e2e::default_agent_budget;
	using e2e::extended_agent_budget;
	using e2e::wait_terms;

	[[nodiscard]] auto native_fixture_field(const std::string& aAnswer, const std::string_view aName) -> std::string
	{
		const auto at = aAnswer.find(aName);
		if (at == std::string::npos) {
			return { };
		}
		const auto start = at + aName.size();
		return aAnswer.substr(start, aAnswer.find_first_of(" \n", start) - start);
	}

	[[nodiscard]] auto verify_native_fixture_identity(const std::string& aAnswer, const QString& aKey,
													  const bool aReopened, const std::filesystem::path& aParent) -> bool
	{
		const auto handle = native_fixture_field(aAnswer, "backend=");
		const auto memory = native_fixture_field(aAnswer, "memory=");
		if (!handle.starts_with("native-fixture-") || !memory.starts_with("tool-observation-7f13-")) {
			return false;
		}
		auto file     = QFile{ QString::fromStdU16String((aParent / "native-backend-expectations.json").u16string()) };
		auto expected = QJsonObject{ };
		if (file.exists()) {
			if (!file.open(QIODevice::ReadOnly)) {
				return false;
			}
			const auto document = QJsonDocument::fromJson(file.readAll());
			if (!document.isObject()) {
				return false;
			}
			expected = document.object();
			file.close();
		}
		const auto identity = QString::fromStdString(handle + " " + memory);
		if (expected.contains(aKey)) {
			return expected.value(aKey).toString() == identity;
		}
		if (aReopened) {
			return false;
		}
		for (auto entry = expected.begin(); entry != expected.end(); ++entry) {
			if (entry.value().toString().startsWith(QString::fromStdString(handle + " "))) {
				return false;
			}
		}
		expected.insert(aKey, identity);
		return file.open(QIODevice::WriteOnly | QIODevice::Truncate)
			&& file.write(QJsonDocument{ expected }.toJson()) > 0;
	}

	using fixture_cache_inventory = std::map<std::filesystem::path,
											 std::tuple<std::filesystem::file_type, std::filesystem::perms, std::uintmax_t, QByteArray>>;

	/// [[BPR-1940]]. Only this course's small, owned cache; no links or bodies
	/// enter the report. The snapshot surrounds the real Stop/retry gesture.
	auto snapshot_fixture_cache(const std::filesystem::path& aRoot) -> std::optional<fixture_cache_inventory>
	{
		auto error = std::error_code{ };
		if (!std::filesystem::is_directory(std::filesystem::symlink_status(aRoot, error)) || error) {
			return std::nullopt;
		}
		auto seen  = fixture_cache_inventory{ };
		auto total = std::uintmax_t{ 0U };
		for (auto entry = std::filesystem::recursive_directory_iterator{ aRoot, std::filesystem::directory_options::none, error };
			 !error && entry != std::filesystem::recursive_directory_iterator{ }; entry.increment(error)) {
			const auto path   = entry->path();
			const auto status = std::filesystem::symlink_status(path, error);
			if (error || std::filesystem::is_symlink(status) || seen.size() >= 256U) {
				return std::nullopt;
			}
			auto bytes  = std::uintmax_t{ 0U };
			auto digest = QByteArray{ };
			if (std::filesystem::is_regular_file(status)) {
				bytes = std::filesystem::file_size(path, error);
				if (error || bytes > 1024U * 1024U || total + bytes > 8U * 1024U * 1024U) {
					return std::nullopt;
				}
				total += bytes;
				auto input = QFile{ QString::fromStdU16String(path.u16string()) };
				if (!input.open(QIODevice::ReadOnly)) {
					return std::nullopt;
				}
				const auto content = input.read(1024 * 1024 + 1);
				if (input.error() != QFileDevice::NoError || static_cast<std::uintmax_t>(content.size()) != bytes
					|| std::filesystem::symlink_status(path, error) != status || error) {
					return std::nullopt;
				}
				digest = QCryptographicHash::hash(content, QCryptographicHash::Sha256);
			} else if (!std::filesystem::is_directory(status)) {
				return std::nullopt;
			}
			seen.emplace(path.lexically_relative(aRoot), std::tuple{ status.type(), status.permissions(), bytes, std::move(digest) });
		}
		return error ? std::nullopt : std::optional{ std::move(seen) };
	}
	inline constexpr std::string_view workspace_failure_marker
		= ".bpr-fail-workspace-pack";
	inline constexpr std::string_view redacted_git_diagnostic
		= "fatal: could not materialize /tmp/bpr-agent-workspace from "
		  "<redacted-url>\n";

	// The course's own budgets, unchanged, including the six sites that have
	// always asked for the longer one. This used to be a second copy of the queue
	// course's loop, differing only in whether the budget was a parameter
	// (BPR-0381).
	template <typename Predicate>
	[[nodiscard]] auto wait_until_reporting(
		wait_terms&                     aTerms,
		Predicate                       aPredicate,
		const std::chrono::milliseconds aBudget = default_agent_budget) -> bool
	{
		return e2e::wait_until(aTerms, aPredicate, aBudget);
	}

	template <typename Predicate>
	[[nodiscard]] auto wait_until(
		Predicate                       aPredicate,
		const std::chrono::milliseconds aBudget = default_agent_budget) -> bool
	{
		return e2e::wait_until_plain(aPredicate, aBudget);
	}

	[[nodiscard]] auto shutdown(app::github_application& aApplication) -> bool
	{
		aApplication.begin_shutdown();
		return wait_until([&aApplication] {
			return aApplication.status().ShutdownComplete;
		});
	}

	/// \brief Reports a failed condition without shutting anything down.
	///
	/// \details Separate from `fail` because the cleanup-retry shutdown wait is
	/// reached after `begin_shutdown` has already been called, where `fail`'s own
	/// shutdown wait would be a second one. That site used to return
	/// `EXIT_FAILURE` having printed nothing at all (BPR-0381).
	void report(const std::string_view aReason, const std::string_view aState = { })
	{
		std::cerr << "agent-invocation-composition-failed:" << aReason;
		if (!aState.empty()) {
			std::cerr << ' ' << aState;
		}
		std::cerr << '\n';
	}

	auto fail(
		app::github_application& aApplication,
		const std::string_view   aReason,
		const std::string_view   aState = { }) -> int
	{
		report(aReason, aState);
		static_cast<void>(shutdown(aApplication));
		return EXIT_FAILURE;
	}

	/// \brief Names a typed startup refusal for the failure report.
	///
	/// \details [[BPR-0808]]. The startup wait settles on any terminal, so a
	/// refusal left its report empty and `application-startup-failed:` named
	/// nothing. The switch has no default, so a new failure fails the build here
	/// instead of printing an empty reason again.
	[[nodiscard]] auto startup_failure_name(const app::github_application_startup_failure aFailure) noexcept -> std::string_view
	{
		using enum app::github_application_startup_failure;
		switch (aFailure) {
		case owner_busy:
			return "owner_busy";
		case activation_queued:
			return "activation_queued";
		case activation_refused:
			return "activation_refused";
		case activation_indeterminate:
			return "activation_indeterminate";
		case invalid_profile:
			return "invalid_profile";
		case registry:
			return "registry";
		case root:
			return "root";
		case unavailable:
			return "unavailable";
		case cancelled:
			return "cancelled";
		case update_lifetime:
			return "update_lifetime";
		}
		return "unnamed";
	}

	[[nodiscard]] auto line_value(
		const std::string_view aText,
		const std::string_view aPrefix) -> std::optional<std::string>
	{
		const auto begin = aText.find(aPrefix);
		if (begin == std::string_view::npos) {
			return std::nullopt;
		}
		const auto valueBegin = begin + aPrefix.size();
		const auto end        = aText.find('\n', valueBegin);
		return std::string{ aText.substr(
			valueBegin,
			end == std::string_view::npos ? aText.size() - valueBegin
										  : end - valueBegin) };
	}

	using context_fields = std::map<std::string, std::string>;

	[[nodiscard]] auto decode_hex(const std::string_view aValue)
		-> std::optional<std::string>
	{
		if (aValue.size() % 2U != 0U) {
			return std::nullopt;
		}
		const auto nibble = [](const char aDigit) -> std::optional<std::uint8_t> {
			if (aDigit >= '0' && aDigit <= '9') {
				return static_cast<std::uint8_t>(aDigit - '0');
			}
			if (aDigit >= 'a' && aDigit <= 'f') {
				return static_cast<std::uint8_t>(aDigit - 'a' + 10);
			}
			return std::nullopt;
		};
		auto decoded = std::string{ };
		decoded.reserve(aValue.size() / 2U);
		for (auto index = std::size_t{ 0U }; index < aValue.size(); index += 2U) {
			const auto high = nibble(aValue[index]);
			const auto low  = nibble(aValue[index + 1U]);
			if (!high.has_value() || !low.has_value()) {
				return std::nullopt;
			}
			decoded.push_back(static_cast<char>((static_cast<unsigned>(*high) << 4U) | *low));
		}
		return decoded;
	}

	[[nodiscard]] auto unescape_field(const std::string_view aValue)
		-> std::optional<std::string>
	{
		auto decoded = std::string{ };
		decoded.reserve(aValue.size());
		for (auto index = std::size_t{ 0U }; index < aValue.size(); ++index) {
			if (aValue[index] != '\\') {
				decoded.push_back(aValue[index]);
				continue;
			}
			if (++index == aValue.size()) {
				return std::nullopt;
			}
			switch (aValue[index]) {
			case 'n':
				decoded.push_back('\n');
				break;
			case 'r':
				decoded.push_back('\r');
				break;
			case 't':
				decoded.push_back('\t');
				break;
			case '\\':
				decoded.push_back('\\');
				break;
			default:
				return std::nullopt;
			}
		}
		return decoded;
	}

	[[nodiscard]] auto parse_context_fields(const std::string_view aPayload)
		-> std::optional<context_fields>
	{
		if (aPayload.empty() || aPayload.back() != '\n') {
			return std::nullopt;
		}
		auto fields = context_fields{ };
		auto begin  = std::size_t{ 0U };
		while (begin < aPayload.size()) {
			const auto end = aPayload.find('\n', begin);
			if (end == std::string_view::npos || end == begin) {
				return std::nullopt;
			}
			const auto line = aPayload.substr(begin, end - begin);
			const auto tab  = line.find('\t');
			if (tab == std::string_view::npos || tab == 0U) {
				return std::nullopt;
			}
			auto value = unescape_field(line.substr(tab + 1U));
			if (
				!value.has_value()
				|| !fields.emplace(std::string{ line.substr(0U, tab) }, std::move(*value))
						.second) {
				return std::nullopt;
			}
			begin = end + 1U;
		}
		return fields;
	}

	template <typename Identity>
	[[nodiscard]] auto identity_hex(const Identity& aIdentity) -> std::string
	{
		constexpr std::string_view digits = "0123456789abcdef";
		auto                       result = std::string{ };
		result.reserve(aIdentity.bytes().size() * 2U);
		for (const auto byte : aIdentity.bytes()) {
			result.push_back(digits[byte >> 4U]);
			result.push_back(digits[byte & 0x0FU]);
		}
		return result;
	}

	template <typename Value>
	void put_number(
		context_fields& aFields, const std::string& aName, const Value aValue)
	{
		aFields.emplace(aName, std::to_string(aValue));
	}

	template <typename Identity>
	void put_optional_identity(
		context_fields&                aFields,
		const std::string&             aPrefix,
		const std::optional<Identity>& aIdentity)
	{
		put_number(aFields, aPrefix + ".present", aIdentity.has_value() ? 1 : 0);
		if (aIdentity.has_value()) {
			aFields.emplace(aPrefix + ".value", identity_hex(*aIdentity));
		}
	}

	void put_source_line(
		context_fields&              aFields,
		const std::string&           aPrefix,
		const core::source_line_ref& aLine)
	{
		aFields.emplace(aPrefix + ".comparison", identity_hex(aLine.Comparison));
		put_number(
			aFields,
			aPrefix + ".side",
			static_cast<std::uint8_t>(aLine.Side));
		put_number(aFields, aPrefix + ".line", aLine.Line);
	}

	/// \brief The private run the positive course asks for from Private history.
	///
	/// \details [[BPR-1245]]. Since RFC-BPR-0023 (BPR-0587) an agent reads
	/// private text only as exact immutable sources a reviewer selected, so the
	/// course expects its one selected revision and question, and no note or
	/// draft, however many the review holds.
	struct private_run_expectation
	{
		std::string                    Question;
		core::private_source_selection Source;
		std::string                    Body;
	};

	[[nodiscard]] auto expected_context_fields(
		const app::detail::agent_invocation_context_evidence& aEvidence,
		const private_run_expectation&                        aRun)
		-> context_fields
	{
		auto fields = context_fields{ };
		put_number(fields, "schema", core::agent_supplement_schema_version);
		// [[BPR-2181]]. The turn runs on the session's runtime, under its own
		// application session rather than the window's.
		put_number(
			fields, "application_session", aEvidence.RunSession.value());
		put_number(fields, "session", aEvidence.NextSession.value());
		put_number(
			fields, "profile", core::external_terminal_profile_id.value());
		put_number(fields, "host", aEvidence.Binding.Host.value());
		put_number(fields, "repository", aEvidence.Binding.Repository.value());
		put_number(fields, "pull_request", aEvidence.Binding.PullRequest.value());
		fields.emplace("pull_request_url", aEvidence.PullRequestUrl);
		// BPR-0517: the supplement carries the side-chat message in one position
		// after the pull request URL. [[BPR-1245]]: a private run carries the
		// reviewer's question there.
		fields.emplace("chat_message", aRun.Question);
		// BPR-0533: and the workshop operation in the one position after it.
		// A private question is not a workshop request, so the field is
		// present and empty.
		fields.emplace("workshop_operation", std::string{ });
		fields.emplace("base", std::string{ core::canonical_hex(aEvidence.Binding.BaseOid).view() });
		fields.emplace("head", std::string{ core::canonical_hex(aEvidence.Binding.HeadOid).view() });
		put_number(fields, "left_epoch", aEvidence.Binding.LeftEpoch.value());
		put_number(fields, "right_epoch", aEvidence.Binding.RightEpoch.value());
		put_number(
			fields,
			"previous_upload.present",
			aEvidence.PreviousUpload.has_value() ? 1 : 0);
		if (aEvidence.PreviousUpload.has_value()) {
			fields.emplace(
				"previous_upload.value",
				std::string{ core::canonical_hex(*aEvidence.PreviousUpload).view() });
		}
		put_number(
			fields,
			"last_reviewed_head.present",
			aEvidence.Private.LastReviewedHead.has_value() ? 1 : 0);
		if (aEvidence.Private.LastReviewedHead.has_value()) {
			fields.emplace(
				"last_reviewed_head.value",
				std::string{ core::canonical_hex(
								 *aEvidence.Private.LastReviewedHead)
								 .view() });
		}

		put_number(fields, "file.count", aEvidence.Files.size());
		for (auto index = std::size_t{ 0U }; index < aEvidence.Files.size(); ++index) {
			const auto& file   = aEvidence.Files[index];
			const auto  prefix = "file." + std::to_string(index);
			fields.emplace(prefix + ".identity", identity_hex(file.Receipt.File));
			fields.emplace(prefix + ".material", identity_hex(file.Receipt.Material));
			fields.emplace(prefix + ".path", file.Path);
			put_number(
				fields,
				prefix + ".read",
				static_cast<std::uint8_t>(file.Receipt.Read));
			put_number(
				fields,
				prefix + ".changed_since_review",
				file.ChangedSinceReview ? 1 : 0);
			put_number(fields, prefix + ".accepted", file.Receipt.Accepted ? 1 : 0);
			put_number(fields, prefix + ".excluded", file.Receipt.Excluded ? 1 : 0);
		}

		put_number(fields, "defect.count", aEvidence.Private.Defects.size());
		for (
			auto index = std::size_t{ 0U };
			index < aEvidence.Private.Defects.size();
			++index) {
			const auto& defect = aEvidence.Private.Defects[index];
			const auto  prefix = "defect." + std::to_string(index);
			fields.emplace(prefix + ".file", identity_hex(defect.File));
			put_number(fields, prefix + ".conversation", defect.Conversation.value());
			put_number(fields, prefix + ".id", defect.History.Defect.Id.value());
			put_source_line(fields, prefix + ".anchor", defect.History.Defect.Anchor);
			put_source_line(
				fields, prefix + ".original_anchor", defect.History.OriginalAnchor);
			put_number(
				fields,
				prefix + ".severity",
				static_cast<std::uint8_t>(defect.History.Defect.Severity));
			put_number(
				fields,
				prefix + ".category",
				static_cast<std::uint8_t>(defect.History.Defect.Category));
			put_number(
				fields,
				prefix + ".lifecycle",
				static_cast<std::uint8_t>(defect.History.Defect.State));
			put_number(
				fields,
				prefix + ".availability",
				static_cast<std::uint8_t>(defect.History.Availability));
		}

		put_number(
			fields, "selection.present", aEvidence.Selection.has_value() ? 1 : 0);
		if (aEvidence.Selection.has_value()) {
			const auto& selection = *aEvidence.Selection;
			fields.emplace("selection.file", identity_hex(selection.File));
			fields.emplace(
				"selection.comparison",
				identity_hex(selection.Selection.Comparison));
			put_number(
				fields,
				"selection.kind",
				static_cast<std::uint8_t>(selection.Selection.Kind));
			put_source_line(
				fields, "selection.preferred", selection.Selection.PreferredLine);
			put_optional_identity(
				fields, "selection.segment", selection.Selection.Segment);
			put_optional_identity(
				fields, "selection.group", selection.Selection.Group);
			put_number(
				fields,
				"selection.mapping_confidence",
				static_cast<std::uint8_t>(selection.Confidence));
			put_number(
				fields,
				"selection.source_text.present",
				selection.SelectedSourceText.has_value() ? 1 : 0);
			if (selection.SelectedSourceText.has_value()) {
				fields.emplace(
					"selection.source_text.value", *selection.SelectedSourceText);
			}
			put_number(fields, "selection.segment.count", selection.Segments.size());
			for (
				auto index = std::size_t{ 0U };
				index < selection.Segments.size();
				++index) {
				const auto& segment = selection.Segments[index];
				const auto  prefix  = "selection.segment." + std::to_string(index);
				fields.emplace(prefix + ".id", identity_hex(segment.Id));
				put_number(
					fields,
					prefix + ".kind",
					static_cast<std::uint8_t>(segment.Kind));
				put_number(fields, prefix + ".left.begin", segment.Left.Begin);
				put_number(fields, prefix + ".left.end", segment.Left.End);
				put_number(fields, prefix + ".right.begin", segment.Right.Begin);
				put_number(fields, prefix + ".right.end", segment.Right.End);
				put_optional_identity(fields, prefix + ".group", segment.Group);
			}
			put_number(fields, "selection.group.count", selection.Groups.size());
			for (
				auto index = std::size_t{ 0U };
				index < selection.Groups.size();
				++index) {
				const auto& group  = selection.Groups[index];
				const auto  prefix = "selection.group." + std::to_string(index);
				fields.emplace(prefix + ".id", identity_hex(group.Id));
				put_number(fields, prefix + ".members.begin", group.Members.Begin);
				put_number(fields, prefix + ".members.end", group.Members.End);
				put_number(fields, prefix + ".left.begin", group.Left.Begin);
				put_number(fields, prefix + ".left.end", group.Left.End);
				put_number(fields, prefix + ".right.begin", group.Right.Begin);
				put_number(fields, prefix + ".right.end", group.Right.End);
				put_number(fields, prefix + ".first.left", group.First.Left);
				put_number(fields, prefix + ".first.right", group.First.Right);
				put_number(fields, prefix + ".last.left", group.Last.Left);
				put_number(fields, prefix + ".last.right", group.Last.Right);
				put_number(
					fields,
					prefix + ".kind",
					static_cast<std::uint8_t>(group.Kind));
				put_number(fields, prefix + ".added", group.AddedLines);
				put_number(fields, prefix + ".deleted", group.DeletedLines);
				put_number(
					fields, prefix + ".replaced_left", group.ReplacedLeftLines);
				put_number(
					fields, prefix + ".replaced_right", group.ReplacedRightLines);
			}
		}
		put_number(fields, "note.count", 0);
		put_number(fields, "draft.count", 0);
		const auto* const turn = std::get_if<core::private_turn_source>(&aRun.Source.Source.Key);
		if (turn == nullptr) {
			return { };
		}
		put_number(fields, "private.count", 1);
		put_number(fields, "private.0.kind", aRun.Source.Source.Key.index());
		put_number(fields, "private.0.thread", turn->Thread.value());
		put_number(fields, "private.0.turn", turn->Turn.value());
		put_number(fields, "private.0.revision", turn->Revision.value());
		fields.emplace("private.0.digest", identity_hex(aRun.Source.Source.Digest));
		fields.emplace("private.0.body", aRun.Body);
		return fields;
	}

	[[nodiscard]] auto contains_forbidden_context(
		const context_fields& aFields) -> bool
	{
		constexpr auto forbidden = std::array{
			std::string_view{ "BPR_UNSELECTED_NOTE_0250" },
			std::string_view{ "BPR_UNSELECTED_DRAFT_0247" },
			std::string_view{ "BPR_CREDENTIAL_CANARY_0247" },
			std::string_view{ "viewport" },
			std::string_view{ "coordinate" },
			std::string_view{ "qt_index" },
			std::string_view{ "gutter_pixel" },
			std::string_view{ "scroll_coordinate" },
		};
		return std::ranges::any_of(aFields, [&forbidden](const auto& aField) {
			return std::ranges::any_of(forbidden, [&aField](const auto aCanary) {
				return aField.first.contains(aCanary)
					|| aField.second.contains(aCanary);
			});
		});
	}

	/// \brief A stopped canary keeps BPR-1827's summary, never its raw output.
	[[nodiscard]] auto is_cancellation_diagnostic_log(const QString& aText) -> bool
	{
		static const auto summary = QRegularExpression{
			QStringLiteral(R"(\A(?:Exit code: -?[0-9]{1,10}\n\n)?It wrote [1-9][0-9]{0,19} bytes of output and 0 bytes of errors\.\z)")
		};
		return summary.match(aText).hasMatch();
	}

	[[nodiscard]] auto cancellation_diagnostic_controls_pass() -> bool
	{
		const auto accepted = std::array{
			QStringLiteral("It wrote 123 bytes of output and 0 bytes of errors."),
			QStringLiteral("Exit code: -15\n\nIt wrote 123 bytes of output and 0 bytes of errors."),
		};
		const auto refused = std::array{
			QString{ },
			QStringLiteral("canary-complete"),
			QStringLiteral("It wrote 0 bytes of output and 0 bytes of errors."),
			QStringLiteral("It wrote 123 bytes of output and 1 bytes of errors."),
			QStringLiteral("It wrote 123 bytes of output and 0 bytes of errors.\nBPR_CREDENTIAL_CANARY_0250"),
			QStringLiteral("BPR_SELECTED_NOTE_0250\nIt wrote 123 bytes of output and 0 bytes of errors."),
			QStringLiteral("It wrote 123456789012345678901 bytes of output and 0 bytes of errors."),
		};
		return std::ranges::all_of(accepted, is_cancellation_diagnostic_log)
			&& std::ranges::none_of(refused, is_cancellation_diagnostic_log);
	}

	[[nodiscard]] auto exact_agent_process_launcher_path(
		const app::detail::agent_invocation_composition_evidence& aEvidence,
		const bool                                                aStartGestureObserved) noexcept -> bool
	{
		return aEvidence.AgentProcessLauncherComposed
			&& aEvidence.HostComposed && aStartGestureObserved
			&& aEvidence.AgentProcessLauncherInvocations == 1U
			&& aEvidence.Statistics.ProcessStarts == 1U;
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	QApplication qtApplication{ argc, argv };
	QApplication::setQuitOnLastWindowClosed(false);
	if (argc < 2) {
		return EXIT_FAILURE;
	}
	const auto course              = std::string_view{ argv[1] };
	const auto replayCourse        = course == "transcript-replay" || course == "transcript-replay-reopen";
	const auto tourCourse          = course == "tour-native" || course == "tour-native-reopen";
	const auto pinnedCourse        = course == "native-pinned";
	const auto nativeCourse        = course == "native-session" || course == "native-session-reopen" || tourCourse || replayCourse || pinnedCourse;
	const auto setupWrapper        = course == "setup-wrapper";
	const auto workspaceDiagnostic = course == "workspace-diagnostic" || setupWrapper;
	const auto crashMaterializing  = course == "crash-materializing-init" || course == "crash-materializing-checkout" || course == "cancel-materializing-checkout";
	if (
		(workspaceDiagnostic && argc != 4)
		|| (crashMaterializing && argc != 5)
		|| (!workspaceDiagnostic && !crashMaterializing && argc != 3 && argc != 4)) {
		return EXIT_FAILURE;
	}
	if (course != "positive" && course != "positive-seed"
		&& course != "crash-running" && course != "crash-reinvoke"
		&& course != "startup-recover" && course != "startup-repair"
		&& course != "startup-owner-busy" && course != "positive-reopen" && course != "construction-cut"
		&& course != "launcher-construction-cut"
		&& course != "gesture-cut" && course != "cancellation"
		&& course != "staleness" && course != "cleanup-retry"
		&& !workspaceDiagnostic && !crashMaterializing && !nativeCourse) {
		return EXIT_FAILURE;
	}
	if (course == "cancellation" && !cancellation_diagnostic_controls_pass()) {
		std::cerr << "agent-invocation-composition-failed:cancelled-output-controls\n";
		return EXIT_FAILURE;
	}
	constexpr std::string_view selectedNote
		= "BPR_SELECTED_NOTE_0250 verify exact retry exhaustion";
	constexpr std::string_view unselectedNoteCanary
		= "BPR_UNSELECTED_NOTE_0250 viewport coordinate qt_index "
		  "BPR_CREDENTIAL_CANARY_0250";
	constexpr std::string_view selectedDraft
		= "BPR_SELECTED_DRAFT_0250 would a bounded retry be safer?";
	// [[BPR-1245]]. The private-history revision the positive course selects,
	// and the question it asks about it.
	constexpr std::string_view selectedSource
		= "BPR_SELECTED_SOURCE_1245 retries stop after the third attempt";
	constexpr std::string_view privateQuestion
		= "BPR_PRIVATE_QUESTION_1245 is the retry bound reported?";
	auto expectedContext
		= std::optional<app::detail::agent_invocation_context_evidence>{ };
	auto       expectedRun  = std::optional<private_run_expectation>{ };
	const auto externalRoot = crashMaterializing || (argc == 4 && !workspaceDiagnostic);
	auto       data         = externalRoot ? nullptr : std::make_unique<QTemporaryDir>();
	if (data && !data->isValid()) {
		return EXIT_FAILURE;
	}
	// A root the driver passes in is the driver's to arrange; this course only
	// makes it private. Its own root is one owned level below its temporary
	// directory ([[BPR-1050]]), because the agent workspace neighbourhood beside
	// the root refuses a parent another principal can write.
	const auto privateRoot = [&]() -> std::optional<std::filesystem::path> {
		if (data) {
			return e2e::private_data_root(*data);
		}
		auto            root = std::filesystem::path{ argv[crashMaterializing ? 4 : 3] };
		std::error_code rootError;
		std::filesystem::create_directories(root, rootError);
		if (rootError || !adapters::sqlite::make_storage_root_owner_private(root)) {
			return std::nullopt;
		}
		return root;
	}();
	if (!privateRoot) {
		std::cerr << "agent-invocation-composition-failure:private-test-root\n";
		return EXIT_FAILURE;
	}
	const auto& dataRoot = *privateRoot;
	// The application's own sanitized log, relayed after a failure that the
	// window can only summarize ("could not be made", workspace_unavailable).
	const auto relayLog = [&dataRoot](const char* aCourse) {
		auto records = std::istringstream{ bpr::tests::read_diagnostic_logs(dataRoot) };
		for (std::string record; std::getline(records, record);) {
			if (record.find("\"severity\":\"info\"") == std::string::npos) {
				std::cerr << aCourse << "-diagnostic:" << record << '\n';
			}
		}
	};

	auto diagnosticGitRoot = workspaceDiagnostic ? std::make_unique<QTemporaryDir>() : nullptr;
	if (diagnosticGitRoot && !diagnosticGitRoot->isValid()) {
		return EXIT_FAILURE;
	}
	auto diagnosticGit = std::optional<std::filesystem::path>{ };
	if (workspaceDiagnostic || crashMaterializing) {
		const auto source = std::filesystem::path{ argv[3] };
		// The staging directory carries a non-ASCII component so the ordinary
		// run of this course exercises the exec-path reply encoding: the
		// native-code-page and UTF-8 encodings of this name differ on Windows,
		// so the course fails there if either handshake side regresses to the
		// code page (BPR-0476). The root arrives from Qt as UTF-16; the narrow
		// toStdString() round-trip would mis-decode the component on Windows
		// before the wrapper ever ran.
		const auto      stagedRoot = crashMaterializing ? dataRoot / "git-wrapper" : std::filesystem::path{ diagnosticGitRoot->path().toStdU16String() } / std::filesystem::path{ u8"wräpper" };
		std::error_code stageError;
		std::filesystem::create_directories(stagedRoot, stageError);
		if (stageError) {
			return EXIT_FAILURE;
		}
		auto            target = stagedRoot / source.filename();
		std::error_code copyError;
		std::filesystem::copy_file(
			source,
			target,
			std::filesystem::copy_options::overwrite_existing,
			copyError);
		if (copyError) {
			return EXIT_FAILURE;
		}
		std::filesystem::permissions(
			target,
			std::filesystem::status(source).permissions(),
			std::filesystem::perm_options::replace,
			copyError);
		if (copyError) {
			return EXIT_FAILURE;
		}
		diagnosticGit = std::filesystem::canonical(target, copyError);
		if (copyError) {
			return EXIT_FAILURE;
		}
	}
	auto externalExecutable = std::filesystem::path{ argv[2] };
	if (
		course == "cancellation" || course == "staleness"
		|| course == "cleanup-retry" || course == "crash-running" || setupWrapper) {
		const auto mode = setupWrapper ? "setup-corporate-wrapper" : course == "crash-running" ? "crash-descendant-wait"
			: course == "cancellation"                                                         ? "descendant-wait"
			: course == "staleness"                                                            ? "stale-wait"
																							   : "cleanup-retry-wait";
		// The copy keeps the source's extension: the canary re-spawns itself
		// through the CRT on Windows, which appends ".exe" to an
		// extensionless name and then cannot find the file this copy
		// actually created (BPR-0240).
		externalExecutable = dataRoot
			/ ("better_pull_review_agent_canary-" + std::string{ mode }
			   + std::filesystem::path{ argv[2] }.extension().string());
		std::error_code copyError;
		std::filesystem::copy_file(
			argv[2],
			externalExecutable,
			std::filesystem::copy_options::overwrite_existing,
			copyError);
		if (copyError) {
			return EXIT_FAILURE;
		}
		std::filesystem::permissions(
			externalExecutable,
			std::filesystem::status(argv[2]).permissions(),
			std::filesystem::perm_options::replace,
			copyError);
		if (copyError) {
			return EXIT_FAILURE;
		}
	}
	if (course == "native-session" || course == "tour-native" || course == "transcript-replay" || pinnedCourse) {
		auto preferences        = application::agent_setup_preferences{ };
		preferences.AgentsMoved = true;
		for (const auto protocol : { core::agent_protocol::claude_stream_json, core::agent_protocol::codex_app_server }) {
			auto entry      = core::agent_entry{ };
			entry.Id        = static_cast<std::uint32_t>(preferences.Agents.size() + 1U);
			entry.Name      = "Native fixture " + std::to_string(entry.Id);
			entry.Protocol  = protocol;
			entry.Program   = externalExecutable.string();
			entry.Arguments = { "--native-session-fixture", "--native-memory-root", (dataRoot.parent_path() / "native-backend-memory").string() };
			entry.Identity  = std::string(32U, static_cast<char>('a' + entry.Id));
			preferences.Agents.push_back(std::move(entry));
		}
		if (course == "transcript-replay") {
			auto custom      = core::agent_entry{ };
			custom.Id        = 3U;
			custom.Name      = "Nonresuming custom fixture";
			custom.Protocol  = core::agent_protocol::external_terminal;
			custom.Program   = externalExecutable.string();
			custom.Arguments = { "--nonresuming-replay-fixture" };
			custom.Identity  = std::string(32U, 'z');
			preferences.Agents.push_back(std::move(custom));
		}
		preferences.PreferredAgent = 1U;
		if (!adapters::sqlite::make_agent_setup_store(dataRoot)->store(preferences)) {
			return EXIT_FAILURE;
		}
	}

	if (course == "transcript-replay") {
		const auto key = application::agent_conversation_key{ "github.com", "octo-org", "review-repository", 17U, 1U };
		if (!adapters::sqlite::make_agent_conversation_store(dataRoot)->store(key, { { "legacy replay canary question", "legacy replay canary answer", "Answered" } })) {
			return EXIT_FAILURE;
		}
	}
	if (setupWrapper) {
		auto preferences        = application::agent_setup_preferences{ };
		preferences.Chosen      = core::setup_agent::claude_code;
		preferences.AgentsMoved = true;
		auto entry              = core::preset_agent_entry(core::setup_agent::claude_code, core::codex_protocol_choice::app_server, { });
		entry.Id                = 1U;
		entry.Program           = externalExecutable.string();
		entry.Arguments         = { "--no-extra-output" };
		preferences.Agents.push_back(std::move(entry));
		preferences.PreferredAgent = 0U;
		auto store                 = adapters::sqlite::make_agent_setup_store(dataRoot);
		if (!store || !store->store(preferences)) {
			return EXIT_FAILURE;
		}
		const auto clones = dataRoot / "clones";
		const auto git    = clones / "review-repository" / ".git";
		std::filesystem::create_directories(git / "objects" / "info");
		std::filesystem::create_directories(git / "refs" / "heads");
		{
			auto config = std::ofstream{ git / "config" };
			config << "[core]\nrepositoryformatversion = 0\nbare = false\n[remote \"origin\"]\nurl = https://github.com/octo-org/review-repository.git\n";
			auto head = std::ofstream{ git / "HEAD" };
			head << "ref: refs/heads/main\n";
		}
		if (!adapters::sqlite::make_clone_link_store(dataRoot)->store_clone_folders(std::vector<std::string>{ clones.string() })) {
			return EXIT_FAILURE;
		}
		auto legacy                 = adapters::sqlite::make_workbench_defaults_store({ .StorageRoot = dataRoot });
		auto previous               = application::workbench_profile_preferences{ };
		previous.ClaudeWrapper      = externalExecutable.string();
		previous.ClaudeModel        = "fixture-model";
		previous.Behaviour.MarkRead = application::review_mark_read_behaviour::when_fully_seen;
		if (!legacy || !(*legacy)->store_preferences(previous, { })) {
			return EXIT_FAILURE;
		}
	}
	std::unique_ptr<app::github_application> application;
	auto                                     startupFailure  = std::optional<app::github_application_startup_failure>{ };
	auto                                     startupTerminal = false;
	auto                                     startup         = app::detail::github_application_fixture_access::start(
		app::detail::github_public_path_fixture::github_com,
		{
			.ApplicationDataRoot = dataRoot,
			.EpochPhase          = course == "tour-native-reopen" ? app::detail::github_epoch_fixture_phase::seed : app::detail::github_epoch_fixture_phase::single,
			.DisableAgentProcessLauncherComposition
			= course == "launcher-construction-cut",
			.DisableAgentHostComposition = course == "construction-cut",
			.DisableAgentGestureWire     = course == "gesture-cut",
			.ExternalAgentExecutable     = externalExecutable,
			.GitExecutable               = diagnosticGit,
			// RFC-BPR-0133. Tour writing is the author's: in the tour
			// courses the account opened the pull request.
			.ViewerAuthors = tourCourse,
		},
		[&](auto aResult) {
			startupTerminal = true;
			if (aResult) {
				application = std::move(*aResult);
			} else {
				startupFailure = aResult.error();
			}
		});
	auto       startupTerms   = wait_terms{ };
	const auto startupSettled = wait_until_reporting(startupTerms, [&](wait_terms& aTerms) {
		return aTerms.require("startup-terminal", startupTerminal && startup && startup->is_quiescent());
	});
	// [[BPR-0808]]. A second ordinary application on a live owner's root is
	// refused at profile admission, before any service or window exists, so it
	// can neither launch nor reclaim what the owner holds.
	if (course == "startup-owner-busy") {
		if (!startupSettled || application || startupFailure != app::github_application_startup_failure::owner_busy) {
			startupTerms.note_name("failure", startupFailure ? startup_failure_name(*startupFailure) : "none");
			startupTerms.note("application", application != nullptr);
			std::cerr << "application-startup-not-refused:" << startupTerms.render() << '\n';
			if (application) {
				static_cast<void>(shutdown(*application));
			}
			return EXIT_FAILURE;
		}
		std::cout << "agent-invocation-" << course << ":pass\n";
		return EXIT_SUCCESS;
	}
	if (!startupSettled || !application) {
		startupTerms.note_name("failure", startupFailure ? startup_failure_name(*startupFailure) : "none");
		std::cerr << "application-startup-failed:" << startupTerms.render() << '\n';
		return EXIT_FAILURE;
	}
	application->show();
	auto&           window              = application->window();
	qt::dif_widget* workspaceFailureDif = nullptr;
	if (course == "startup-recover" || course == "startup-repair") {
		if (course == "startup-repair") {
			auto repair = wait_terms{ };
			if (!wait_until_reporting(repair, [&window](wait_terms& aTerms) {
					// [[BPR-0817]]. Also said in the window's status bar, whatever the
					// window shows. application_profile_management_public_path proves it
					// at Home, where the agent panel is not showing.
					// [[BPR-1857]]. The substituted workspace fails its exact
					// cleanup, and both surfaces say so, naming the record.
					return aTerms.require("repair-visible", window.agent_panel()->status_text().contains("Disposable agent workspaces are unavailable"))
						&& aTerms.require("repair-names-check", window.agent_panel()->status_text().contains("could not be cleaned up exactly"))
						&& aTerms.require("repair-names-record", window.agent_panel()->status_text().contains(".jsonl"))
						&& aTerms.require("status-says-it", window.status_text().contains("Disposable agent workspaces are unavailable"));
				})) {
				return fail(*application, "startup-repair-visible", repair.render());
			}
		}
		const auto stopped  = shutdown(*application);
		const auto evidence = app::detail::github_application_fixture_access::agent_invocation_evidence(*application);
		const auto closed   = application->status();
		// [[BPR-0817]]. The refusal is reported as a refusal, and it is not a cleanup
		// failure of the quit: RFC-BPR-0033's owner-delegated amendment keeps an
		// otherwise orderly quit at exit 0.
		if (!stopped || evidence.AgentProcessLauncherInvocations != 0U
			|| closed.AgentWorkspaceRecoveryRefused != (course == "startup-repair")
			|| closed.AgentWorkspaceCleanupFailed || closed.ShutdownCleanupFailed) {
			report("startup-recovery-terminal",
				   std::string{ "stopped=" } + (stopped ? "1" : "0")
					   + " launches=" + std::to_string(evidence.AgentProcessLauncherInvocations)
					   + " refused=" + (closed.AgentWorkspaceRecoveryRefused ? "1" : "0")
					   + " workspace-cleanup-failed=" + (closed.AgentWorkspaceCleanupFailed ? "1" : "0")
					   + " shutdown-cleanup-failed=" + (closed.ShutdownCleanupFailed ? "1" : "0"));
			return EXIT_FAILURE;
		}
		std::cout << "agent-invocation-" << course << ":pass\n";
		return EXIT_SUCCESS;
	}

	window.github_connect_action()->trigger();
	auto connected = wait_terms{ };
	if (!wait_until_reporting(connected, [&window](wait_terms& aTerms) {
			aTerms.note_identifier("status", window.github_status_text());
			return aTerms.require(
					   "status-is-connected",
					   window.github_status_text() == "GitHub account connected.")
				&& aTerms.require(
					"open-enabled", window.github_open_action()->isEnabled());
		})) {
		return fail(*application, "connect", connected.render());
	}
	// [[BPR-0771]]. A pull request is named in the Home bar; the locator is retired.
	window.home_open_bar()->setText(QStringLiteral("octo-org/review-repository#17"));
	window.home_open_action()->trigger();

	auto* const panel = window.agent_panel();
	if (course == "construction-cut" || course == "launcher-construction-cut") {
		auto opened = wait_terms{ };
		if (!wait_until_reporting(opened, [&window](wait_terms& aTerms) {
				return aTerms.require(
					"files-listed",
					window.files_drawer()->contents_view()->model()->rowCount() != 0);
			})) {
			return fail(*application, "construction-cut-open", opened.render());
		}
		panel->offer_profiles(core::built_in_agent_profiles());
		panel->disclose_scope(QStringLiteral("construction cut test"));
		panel->profile_selector()->setCurrentIndex(3);
		panel->start_button()->click();
		QApplication::processEvents();
		const auto evidence = app::detail::github_application_fixture_access::
			agent_invocation_evidence(*application);
		const auto startGestureObserved
			= panel->statistics().StartIntents == 1U;
		const auto launcherPathExact = exact_agent_process_launcher_path(
			evidence, startGestureObserved);
		const auto sharedCutEvidence = !launcherPathExact
			&& startGestureObserved
			&& evidence.AgentProcessLauncherInvocations == 0U
			&& !evidence.HostComposed
			&& evidence.Statistics
				== application::agent_invocation_host_statistics{ };
		const auto passed = course == "launcher-construction-cut"
			? sharedCutEvidence && !evidence.AgentProcessLauncherComposed
			: sharedCutEvidence && evidence.AgentProcessLauncherComposed;
		if (!shutdown(*application) || !passed) {
			return EXIT_FAILURE;
		}
		std::cout << "agent-invocation-" << course << ":pass\n";
		return EXIT_SUCCESS;
	}

	if (nativeCourse) {
		window.choose_modality(qt::review_modality::review);
		if (!window.ai_tools_action()->isChecked()) {
			window.ai_tools_action()->trigger();
		}
		window.tray_tabs()->setCurrentIndex(2);
		if (!wait_until([&] { return window.files_drawer()->contents_view()->model()->rowCount() > 0 && panel->profile_selector()->count() >= 2; })) {
			return fail(*application, "native-open",
						"files=" + std::to_string(window.files_drawer()->contents_view()->model()->rowCount()) + " agents=" + std::to_string(panel->profile_selector()->count()));
		}
		auto* const files = window.files_drawer()->contents_view();
		files->selectionModel()->setCurrentIndex(files->model()->index(0, 0), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
		if (!wait_until([&] { return window.comparison_surface()->current_result() != nullptr; }, extended_agent_budget)
			|| !window.comparison_surface()->navigate_change(core::change_navigation_direction::next, core::change_navigation_policy::stop)
			|| !wait_until([&] { return window.comparison_surface()->selection().has_value(); })) {
			return fail(*application, "native-semantic-selection");
		}
		auto* const setup = window.agent_setup();
		if (!wait_until([&] { return setup->findChild<QPushButton*>(QStringLiteral("agentSetupCheck")) != nullptr; })) {
			return fail(*application, "native-setup-check", setup->step_text().toStdString());
		}
		setup->findChild<QPushButton*>(QStringLiteral("agentSetupCheck"))->click();
		if (!wait_until([&] { return !setup->needed() && window.agent_tab()->state() != qt::agent_tab_state::setting_up; }, extended_agent_budget)) {
			const auto code = fail(*application, "native-setup-ready", setup->step_text().toStdString());
			application.reset();
			relayLog("native-setup");
			return code;
		}
		// Owner, 2026-11-24: "There doesn't appear to be an option anywhere to
		// continue like it suggests". A native conversation pinned to an
		// earlier head, which the chat does not show as moved, refuses the
		// question; the stopped card offers what the refusal names, and each
		// choice sends the kept message.
		// RFC-BPR-0096, owner continue-at-latest amendment, 2026-11-24: "i
		// want it to work like a normal claude code session where ... I git
		// pull in another terminal in the same repo and continue chatting". A
		// conversation whose checkout is retained moves it to the head under
		// review on send, and the agent is told; work in the way is offered
		// Rebase, Keep my changes on a branch and move, Ask the agent to
		// reconcile, Continue at the old head and New session. "a
		// session in the same PR? yes single checkout": the pull request's
		// other conversations on the checkout move with it, and "The other
		// sessions, we dont wake them up and send them messages".
		if (pinnedCourse) {
			// A failure relays the application's own log, read once it has
			// closed.
			const auto failLogged = [&](const char* aReason, const std::string& aState = { }) {
				const auto code = fail(*application, aReason, aState);
				application.reset();
				relayLog(aReason);
				return code;
			};
			auto*      tab       = window.agent_tab();
			auto*      mode      = tab->session_notice();
			const auto first     = core::entry_profile_id(core::agent_protocol::claude_stream_json, 1U);
			const auto second    = core::entry_profile_id(core::agent_protocol::codex_app_server, 2U);
			const auto evidence  = [&] { return app::detail::github_application_fixture_access::agent_invocation_evidence(*application); };
			const auto historyIn = [&] { return mode != nullptr && !tab->ask_button()->property("conversationLoading").toBool(); };
			const auto choose    = [&](const core::agent_profile_id aProfile) {
				return tab->choose_agent(aProfile.value()) && wait_until([&] { return historyIn() && panel->selected_profile() == std::optional{ aProfile }; });
			};
			const auto latestIs = [&](const core::agent_turn_outcome aOutcome) {
				const auto count = tab->turn_count();
				return count > 0U && tab->turn_outcome(count - 1U) == aOutcome;
			};
			const auto latestAnswer = [&] {
				const auto count = tab->turn_count();
				return count > 0U ? tab->turn_answer(count - 1U) : QString{ };
			};
			const auto latestNotice = [&] {
				const auto  count  = tab->turn_count();
				auto* const notice = count > 0U ? tab->turn_move_notice(count - 1U) : nullptr;
				return notice != nullptr && !notice->isHidden() ? notice->text() : QString{ };
			};
			// What a step ends with: one more turn, answered or refused, and
			// nothing running.
			const auto settleAfter = [&](const std::function<void()>& aAct) {
				const auto turns = tab->turn_count();
				aAct();
				return wait_until([&] { return evidence().Quiescent && tab->turn_count() > turns && tab->state() != qt::agent_tab_state::working; }, extended_agent_budget);
			};
			const auto send = [&](const QString& aQuestion) {
				window.agent_tab()->question_editor()->setPlainText(aQuestion);
				if (!wait_until([&] { return tab->ask_button()->isEnabled(); })) {
					return false;
				}
				return settleAfter([&] { tab->ask_button()->click(); });
			};
			const auto click = [&](QPushButton* aButton) { return aButton != nullptr && aButton->isVisible() && settleAfter([&] { aButton->click(); }); };
			// Reading each agent's history again, as a reopened window would.
			const auto reread     = [&] { return choose(second) && choose(first); };
			const auto selectedId = [&] {
				auto id = std::string{ };
				QMetaObject::invokeMethod(tab->history_button()->menu(), "aboutToShow");
				static_cast<void>(wait_until([&] { id = tab->session_menu()->selected(); return !id.empty() && historyIn(); }));
				return id;
			};
			const auto open = [&](const std::string& aId) {
				QMetaObject::invokeMethod(tab->history_button()->menu(), "aboutToShow");
				if (!wait_until([&] { const auto ids = tab->session_menu()->ids(); return historyIn() && std::ranges::find(ids, aId) != ids.end(); })) {
					return false;
				}
				tab->session_menu()->open(aId);
				return wait_until([&] { return historyIn() && tab->session_menu()->selected() == aId && tab->state() != qt::agent_tab_state::working; });
			};
			// The pull request checkouts the fixture agent has run in, by the
			// state file it keeps at their roots.
			const auto checkouts = [&] {
				auto found = std::set<std::filesystem::path>{ };
				auto error = std::error_code{ };
				for (auto item = std::filesystem::recursive_directory_iterator{ evidence().WorkspaceRoot, error }; !error && item != std::filesystem::recursive_directory_iterator{ }; item.increment(error)) {
					if (item->path().filename() == ".git") {
						item.disable_recursion_pending();
					} else if (item->path().filename() == ".bpr-native-fixture-state") {
						found.insert(item->path().parent_path());
					}
				}
				return found;
			};
			const auto madeSince = [&](const std::set<std::filesystem::path>& aBefore) {
				for (const auto& found : checkouts()) {
					if (!aBefore.contains(found)) {
						return found;
					}
				}
				return std::filesystem::path{ };
			};
			const auto writeFile = [](const std::filesystem::path& aPath, const std::string& aText, const bool aAppend) {
				auto output = std::ofstream{ aPath, aAppend ? std::ios::app : std::ios::trunc };
				output << aText;
				return static_cast<bool>(output);
			};
			const auto status = [&] {
				return " state=" + std::to_string(static_cast<int>(tab->state())) + " banner=" + tab->banner_text().toStdString() + " answer=" + latestAnswer().left(400).toStdString()
					+ " notice=" + latestNotice().toStdString() + " stop=" + panel->stop_reason_text().toStdString() + " output=" + panel->output_text().left(800).toStdString() + " status=" + panel->status_text().toStdString();
			};
			const auto starts = [&] { return evidence().Statistics.ProcessStarts; };
			// Owner, attended review 2026-11-25, of the card of a session that
			// read an earlier head: "surely we can find a way to fit both
			// options on one line at the narrowest drawer. Also it being at
			// the top of the transcript is weird since we auto scroll to the
			// bottom." In the real window with the drawer dragged to its
			// narrowest, 280 px: the card stands on the question field, under
			// the thread and outside it, whole in view wherever the thread is
			// scrolled, and its two choices share one line. Every way it does
			// not, in words; the window is saved as \p aRender.
			const auto cardOnTheField = [&](const char* const aRender) {
				auto        found    = std::string{ };
				auto* const splitter = window.central_splitter();
				auto* const drawer   = window.conversations_drawer();
				const auto  index    = splitter->indexOf(drawer);
				const auto  drag     = [&](const int aWidth) {
					for (auto round = 0; round < 3 && drawer->width() != aWidth; ++round) {
						splitter->move_handle(index, splitter->handle(index)->x() + drawer->width() - aWidth);
						for (auto pass = 0; pass < 4; ++pass) {
							QCoreApplication::processEvents();
						}
					}
					return drawer->width();
				};
				const auto  chosen = drawer->width();
				const auto  got    = drag(280);
				auto* const card   = tab->banner();
				auto* const stay   = tab->banner_first_button();
				auto* const fresh  = tab->banner_second_button();
				auto* const thread = tab->findChild<QScrollArea*>(QStringLiteral("agentConversationScroll"));
				const auto  in     = [&](const QWidget& aPart) { return QRect{ aPart.mapTo(tab, QPoint{ 0, 0 }), aPart.size() }; };
				const auto  box    = [](const QRect& aRect) {
					return std::to_string(aRect.left()) + "," + std::to_string(aRect.top()) + " " + std::to_string(aRect.width()) + "x" + std::to_string(aRect.height());
				};
				if (got != 280) {
					found += " drawer=" + std::to_string(got);
				}
				if (thread == nullptr || !card->isVisible() || !stay->isVisibleTo(card) || !fresh->isVisibleTo(card)) {
					return found + " the card and its two choices are not shown";
				}
				const auto place = in(*card);
				const auto field = in(*window.agent_tab()->question_editor());
				if (!tab->banner_docked() || thread->isAncestorOf(card) || in(*thread).bottom() >= place.top() || place.bottom() >= field.top()) {
					found += " not-on-the-field: thread " + box(in(*thread)) + " card " + box(place) + " field " + box(field);
				}
				for (const auto value : { thread->verticalScrollBar()->minimum(), thread->verticalScrollBar()->maximum() }) {
					thread->verticalScrollBar()->setValue(value);
					QCoreApplication::processEvents();
					if (in(*card) != place || !tab->rect().contains(place) || card->visibleRegion().boundingRect() != card->rect()) {
						found += " not-whole-in-view with the thread at " + std::to_string(value) + ": " + box(in(*card)) + " in " + box(tab->rect());
					}
				}
				const auto one = in(*stay);
				const auto two = in(*fresh);
				if (one.top() != two.top() || one.height() != two.height() || one.right() >= two.left() || two.right() > place.right() || stay->hasHeightForWidth() || fresh->hasHeightForWidth()
					|| one.height() != stay->sizeHint().height()) {
					found += " not-one-line: \"" + stay->text().toStdString() + "\" " + box(one) + " \"" + fresh->text().toStdString() + "\" " + box(two) + " in " + box(place);
				}
#if defined(Q_OS_MACOS) || defined(Q_OS_WIN)
				// In these platforms' typefaces both choices keep their whole
				// words; the shorter ones are for a wider typeface.
				if (stay->shortened() || fresh->shortened()) {
					found += " shortened: \"" + stay->text().toStdString() + "\" is " + std::to_string(stay->width()) + " of " + std::to_string(stay->sizeHint().width());
				}
#endif
				if (!window.grab().save(QString::fromStdU16String((dataRoot.parent_path() / aRender).u16string()))) {
					found += " render";
				}
				static_cast<void>(drag(chosen));
				return found;
			};

			// At the first head: the first agent's conversation, a second
			// agent's conversation on the same pull request checkout, and three
			// transcript replays of the first.
			if (!choose(first)) {
				return failLogged("pinned-agent-choice");
			}
			const auto earlierHead = window.side_chat()->head_oid_text().left(7);
			if (earlierHead.size() != 7 || !send(QStringLiteral("native source question")) || !latestIs(core::agent_turn_outcome::answered)) {
				return failLogged("pinned-seed", panel->status_text().toStdString());
			}
			const auto seeded   = selectedId();
			const auto shared   = checkouts();
			const auto checkout = shared.size() == 1U ? *shared.begin() : std::filesystem::path{ };
			if (seeded.empty() || checkout.empty()) {
				return failLogged("pinned-seed-checkout", std::to_string(shared.size()));
			}
			if (!choose(second) || !send(QStringLiteral("native source question")) || !latestIs(core::agent_turn_outcome::answered) || checkouts() != shared) {
				return failLogged("pinned-second-on-one-checkout", panel->status_text().toStdString() + " checkouts=" + std::to_string(checkouts().size()));
			}
			const auto sharing = selectedId();
			// And one that was started and never used, for the second agent.
			if (!wait_until([&] { return tab->new_session_action()->isEnabled(); })) {
				return failLogged("pinned-second-agent");
			}
			tab->new_session_action()->trigger();
			if (!wait_until([&] { return historyIn() && tab->ask_button()->isEnabled() && tab->turn_count() == 0U; }) || !choose(first) || !open(seeded)) {
				return failLogged("pinned-unused-conversation");
			}
			// Conversations that remember but have no runtime session or
			// checkout: transcript replays.
			auto replays = std::vector<std::string>{ };
			for (auto made = 0; made < 3; ++made) {
				const auto before = selectedId();
				auto*      replay = tab->findChild<QAction*>(QStringLiteral("agentCarryOver"));
				if (replay == nullptr) {
					return failLogged("pinned-replay-offer");
				}
				replay->trigger();
				auto id = std::string{ };
				if (!wait_until([&] { id = selectedId(); return id != before && mode->text().startsWith(QStringLiteral("Carried over from a saved transcript.")) && tab->ask_button()->isEnabled(); })) {
					return failLogged("pinned-replay-choice");
				}
				replays.push_back(id);
			}
			// The last replay is named, so the tab's title says whose
			// transcript it shows.
			const auto replayName = QStringLiteral("Kept replay");
			tab->session_menu()->rename(replays.back(), replayName);
			if (!wait_until([&] { return historyIn() && tab->session_title()->text() == replayName; }) || tab->turn_count() == 0U) {
				return failLogged("pinned-replay-named", tab->session_title()->text().toStdString() + " turns=" + std::to_string(tab->turn_count()));
			}

			// [[BPR-1254]]. Moving the head reopens the review ledger; a turn
			// asks for its private context once it has settled.
			if (!app::detail::github_application_fixture_access::reaccept_fixture_revision(*application, true)
				|| !wait_until([&] {
					   return evidence().Quiescent && app::detail::github_application_fixture_access::review_ledger_settled(*application)
						   && app::detail::github_application_fixture_access::review_ledger_available(*application) == std::optional{ true };
				   },
							   extended_agent_budget)) {
				return failLogged("pinned-head-moved");
			}
			// The comparison a moved head brings is settled when the accepted
			// pair and the window's agree and stay put for a second; a turn
			// sent before that is superseded when the pair changes under it.
			{
				auto last   = std::optional<core::comparison_pair>{ };
				auto stable = QElapsedTimer{ };
				if (!wait_until([&] {
						const auto pairs = app::detail::github_application_fixture_access::tab_comparison_evidence(*application);
						if (!pairs.Accepted || pairs.Accepted != pairs.Window || pairs.Accepted != last) {
							last = pairs.Accepted;
							stable.start();
							return false;
						}
						return stable.elapsed() >= 1000;
					},
								extended_agent_budget)) {
					return failLogged("pinned-comparison-settled");
				}
			}
			// The choice comes before a question: a replay with no checkout of
			// its own is pinned to the earlier head, and the tab says so as
			// soon as its history loads.
			const auto offeredUpFront = [&](const std::string& aId) {
				return wait_until([&] {
					return reread() && open(aId) && tab->state() == qt::agent_tab_state::head_moved && window.side_chat()->head_oid_text().left(7) == earlierHead
						&& tab->banner_first_button()->isVisible() && tab->banner_first_button()->text() == QStringLiteral("Continue at ") + earlierHead
						&& tab->banner_second_button()->isVisible() && tab->banner_second_button()->text() == QStringLiteral("New session")
						&& tab->banner_second_button()->isEnabled();
				});
			};
			const auto beforeChoice = starts();
			if (!offeredUpFront(replays.back()) || starts() != beforeChoice) {
				return failLogged("pinned-offered-up-front", "state=" + std::to_string(static_cast<int>(tab->state())) + " head=" + window.side_chat()->head_oid_text().toStdString() + " starts=" + std::to_string(starts() - beforeChoice) + " selected=" + tab->session_menu()->selected() + " want=" + replays.back() + " first=" + tab->banner_first_button()->text().toStdString() + (tab->banner_first_button()->isVisible() ? "+" : "-") + " second=" + tab->banner_second_button()->text().toStdString() + (tab->banner_second_button()->isVisible() ? "+" : "-"));
			}
			if (!window.grab().save(QString::fromStdU16String((dataRoot.parent_path() / "native-pinned-up-front.png").u16string()))) {
				return failLogged("pinned-up-front-render");
			}
			if (const auto faults = cardOnTheField("native-pinned-up-front-280.png"); !faults.empty()) {
				return failLogged("pinned-up-front-card-on-the-field", faults);
			}
			// Owner, 2026-11-24, of a new session that changed nothing on the
			// screen: "you click it and it does nothing which feels broken".
			// New session on the replay's card is History's New
			// session: at once, and with nothing sent, the tab shows an empty
			// unnamed session at the head under review, ticked in History; the
			// replay stays there with its name and its turns.
			{
				const auto& replay      = replays.back();
				const auto  replayTurns = tab->turn_count();
				const auto  known       = tab->session_menu()->ids();
				const auto  newHead     = [&] { return window.side_chat()->head_oid_text().left(7); };
				const auto  said        = [&] {
					return " selected=" + tab->session_menu()->selected() + " replay=" + replay + " turns=" + std::to_string(tab->turn_count()) + " title=" + tab->session_title()->text().toStdString()
						+ " mode=" + mode->text().toStdString() + " head=" + newHead().toStdString() + " earlier=" + earlierHead.toStdString() + " state=" + std::to_string(static_cast<int>(tab->state()))
						+ " starts=" + std::to_string(starts() - beforeChoice) + " reason=" + tab->history_menu()->new_session_reason().toStdString();
				};
				if (replayTurns == 0U || tab->session_title()->text() != replayName || tab->session_menu()->selected() != replay || !tab->new_session_action()->isEnabled()) {
					return failLogged("pinned-replay-shown-before-new-session", said());
				}
				tab->banner_second_button()->click();
				const auto switched = wait_until([&] {
					const auto fresh = tab->session_menu()->selected();
					return historyIn() && tab->state() == qt::agent_tab_state::idle && !tab->banner()->isVisible() && !fresh.empty() && fresh != replay
						&& std::ranges::find(known, fresh) == known.end() && tab->turn_count() == 0U && tab->session_title()->text() != replayName
						&& !mode->text().startsWith(QStringLiteral("Carried over from a saved transcript.")) && newHead().size() == 7 && newHead() != earlierHead && tab->ask_button()->isEnabled();
				});
				if (!switched || starts() != beforeChoice) {
					return failLogged("pinned-new-session-shown-at-once", said());
				}
				// The new session is the open one in History, the replay is
				// kept as it was, and New session there is now greyed: this is it.
				QMetaObject::invokeMethod(tab->history_button()->menu(), "aboutToShow");
				const auto listed = wait_until([&] {
					const auto ids = tab->session_menu()->ids();
					return historyIn() && ids.size() == known.size() + 1U && std::ranges::find(ids, replay) != ids.end() && tab->session_menu()->turns(replay) == replayTurns
						&& tab->session_menu()->replay(replay) && tab->session_menu()->turns(tab->session_menu()->selected()) == 0U && !tab->new_session_action()->isEnabled()
						&& tab->history_menu()->new_session_reason() == QStringLiteral("This session is new: nothing has been asked in it.");
				});
				if (!listed || starts() != beforeChoice) {
					return failLogged("pinned-new-session-in-history", said() + " listed=" + std::to_string(tab->session_menu()->ids().size()) + " known=" + std::to_string(known.size()));
				}
				if (!window.grab().save(QString::fromStdU16String((dataRoot.parent_path() / "native-pinned-new-session.png").u16string()))) {
					return failLogged("pinned-new-session-render");
				}
				// The replay is still pinned where it read: opened again, its
				// card is offered again with its name and its transcript.
				if (!offeredUpFront(replay) || tab->session_title()->text() != replayName || tab->turn_count() != replayTurns || starts() != beforeChoice) {
					return failLogged("pinned-replay-kept", said());
				}
			}

			// The seeded conversation follows the head: no choice first. An
			// untracked file in its checkout is work in the way.
			if (!open(seeded) || tab->state() == qt::agent_tab_state::head_moved) {
				return failLogged("pinned-follows", status());
			}
			const auto currentHead = window.side_chat()->head_oid_text().left(7);
			if (currentHead.size() != 7 || currentHead == earlierHead || !writeFile(checkout / "course-edit.txt", "the reviewer's own notes\n", false)) {
				return failLogged("pinned-follows-head", currentHead.toStdString());
			}
			const auto moveNote = [&](const QString& aCheckout) {
				return QStringLiteral("move-note from=%1 to=%2 checkout=%3 before-question=yes").arg(earlierHead, currentHead, aCheckout);
			};
			const auto refusedWithAll = [&](const bool aRebase) {
				const auto reconciles = tab->banner_reconcile_buttons();
				return tab->state() == qt::agent_tab_state::stopped && panel->pinned_conversation().has_value() && reconciles[0]->isVisible() == aRebase && reconciles[1]->isVisible()
					&& reconciles[2]->isVisible() && tab->banner_first_button()->isVisible() && tab->banner_first_button()->text() == QStringLiteral("Continue at ") + earlierHead
					&& tab->banner_second_button()->isVisible() && tab->banner_second_button()->text() == QStringLiteral("New session")
					&& (!aRebase || reconciles[0]->text() == QStringLiteral("Rebase onto ") + currentHead);
			};
			// The refused turn, the thread's last, says why; the card under it
			// says only what waits on the choice.
			auto before = starts();
			if (!send(QStringLiteral("verify-move-note with edits")) || starts() != before || !refusedWithAll(true) || !latestAnswer().contains(QStringLiteral("uncommitted edits"))
				|| tab->banner_text() != QStringLiteral("Your message is kept and is sent when you choose.")) {
				return failLogged("pinned-edits-block", status());
			}
			if (const auto faults = cardOnTheField("native-pinned-reconcile-280.png"); !faults.empty()) {
				return failLogged("pinned-reconcile-card-on-the-field", faults);
			}
			// Continue at the earlier head: answered there, nothing moved, the
			// edit kept.
			if (!click(tab->banner_first_button()) || !latestIs(core::agent_turn_outcome::answered) || starts() != before + 1U
				|| !latestAnswer().contains(QStringLiteral("move-note=none")) || !std::filesystem::exists(checkout / "course-edit.txt")) {
				return failLogged("pinned-edits-continue", status());
			}
			// Read again, the move is offered again; New session asks at
			// the current head instead, and the next question follows there.
			if (!reread() || !open(seeded) || !send(QStringLiteral("verify-move-note with edits")) || !refusedWithAll(true)) {
				return failLogged("pinned-edits-block-again", status());
			}
			before = starts();
			// New session is History's New session and then the kept message:
			// an empty session at the current head, shown at once with
			// History's tick, and the refused question as its first turn, not
			// one more turn under the transcript it was refused in.
			const auto refusedIn    = tab->session_menu()->selected();
			const auto refusedTurns = tab->turn_count();
			tab->banner_second_button()->click();
			const auto movedOn = wait_until([&] { return evidence().Quiescent && tab->turn_count() == 1U && tab->state() != qt::agent_tab_state::working && tab->session_menu()->selected() != refusedIn; }, extended_agent_budget);
			if (!movedOn || refusedTurns < 2U || tab->turn_question(0U) != QStringLiteral("verify-move-note with edits") || tab->session_menu()->selected().empty() || tab->banner()->isVisible()) {
				return failLogged("pinned-new-session-shown-with-the-kept-message", status() + " turns=" + std::to_string(tab->turn_count()) + " were=" + std::to_string(refusedTurns));
			}
			if (!latestIs(core::agent_turn_outcome::answered) || starts() != before + 1U
				|| !latestAnswer().contains(QStringLiteral("move-note=none checkout=") + currentHead) || panel->pinned_conversation().has_value()
				|| !send(QStringLiteral("remember-tool-observation")) || !latestIs(core::agent_turn_outcome::answered) || panel->pinned_conversation().has_value()
				|| window.side_chat()->head_oid_text().left(7) != currentHead) {
				return failLogged("pinned-new-session", status());
			}
			// A rebase that conflicts is put back as it was, names the file,
			// and is not offered again.
			auto tracked = std::filesystem::path{ };
			for (auto item = std::filesystem::recursive_directory_iterator{ checkout }; item != std::filesystem::recursive_directory_iterator{ }; ++item) {
				if (item->path().filename() == ".git") {
					item.disable_recursion_pending();
				} else if (item->is_regular_file() && item->path().filename() != ".bpr-native-fixture-state" && item->path().filename() != "course-edit.txt") {
					tracked = item->path();
				}
			}
			const auto conflicting = std::string{ "\tstatic_assert(course_only, \"the reviewer's line\");\n" };
			if (tracked.empty() || !writeFile(tracked, conflicting, true) || !open(seeded) || !send(QStringLiteral("verify-move-note with a conflict")) || !refusedWithAll(true)) {
				return failLogged("pinned-conflict-block", status());
			}
			before                 = starts();
			const auto trackedName = QString::fromStdU16String(tracked.filename().u16string());
			const auto readTracked = [&] {
				auto input = std::ifstream{ tracked };
				return std::string{ std::istreambuf_iterator<char>{ input }, std::istreambuf_iterator<char>{ } };
			};
			if (!click(tab->banner_reconcile_buttons()[0]) || starts() != before || !refusedWithAll(false) || !latestAnswer().contains(trackedName)
				|| !latestAnswer().contains(QStringLiteral("conflicts")) || !readTracked().ends_with(conflicting) || !std::filesystem::exists(checkout / "course-edit.txt")) {
				return failLogged("pinned-rebase-conflict", status() + " file=" + trackedName.toStdString());
			}
			// Keep my changes on a branch and move: the work is on the saved
			// branch, the checkout at the new head, the agent told before the
			// question, and the transcript says so. Only this conversation
			// runs: the second agent's, on the same checkout, is rebound only.
			if (!click(tab->banner_reconcile_buttons()[1]) || !latestIs(core::agent_turn_outcome::answered) || starts() != before + 1U
				|| !latestAnswer().contains(moveNote(currentHead) + QStringLiteral(" reconcile-prompt=none saved-branch=present rewritten=yes"))
				|| !latestNotice().startsWith(QStringLiteral("Updated to ") + currentHead + QStringLiteral(" — history rewritten")) || !latestNotice().contains(QStringLiteral("kept on bpr/saved/"))) {
				return failLogged("pinned-save-and-move", status());
			}

			// The second agent's never-used conversation moves to the head
			// under review without asking, and the question is answered.
			if (!choose(second) || tab->state() == qt::agent_tab_state::head_moved || !send(QStringLiteral("Review this pull request")) || !latestIs(core::agent_turn_outcome::answered)
				|| panel->pinned_conversation().has_value()) {
				return failLogged("pinned-unused-moves-silently", status());
			}
			// The second agent's conversation on the moved checkout: opened, it
			// says the move and holds no turn it did not ask; its next question
			// is told once, and nothing moves again.
			auto* const moved = tab->conversation_move_notice();
			if (!open(sharing) || tab->turn_count() != 1U || tab->state() == qt::agent_tab_state::head_moved || moved == nullptr || moved->isHidden()
				|| !moved->text().startsWith(QStringLiteral("Updated to ") + currentHead)) {
				return failLogged("pinned-shared-opened", status() + " turns=" + std::to_string(tab->turn_count()) + " moved=" + (moved ? moved->text().toStdString() : std::string{ "none" }));
			}
			before = starts();
			if (!send(QStringLiteral("verify-move-note in the other session")) || !latestIs(core::agent_turn_outcome::answered) || starts() != before + 1U
				|| !latestAnswer().contains(moveNote(currentHead)) || !latestNotice().startsWith(QStringLiteral("Updated to ") + currentHead) || !moved->isHidden()
				|| !send(QStringLiteral("verify-move-note once more")) || !latestAnswer().contains(QStringLiteral("move-note=none checkout=") + currentHead)) {
				return failLogged("pinned-shared-told", status());
			}

			// A replay continued at the earlier head makes a checkout of its
			// own there; read again, it follows the head, and a plain send
			// moves it.
			const auto continueReplay = [&](const std::string& aId) -> std::filesystem::path {
				const auto known = checkouts();
				if (!choose(first) || !offeredUpFront(aId)) {
					return { };
				}
				tab->banner_first_button()->click();
				if (!wait_until([&] { return tab->state() != qt::agent_tab_state::head_moved && tab->ask_button()->isEnabled(); })
					|| !send(QStringLiteral("native source question")) || !latestIs(core::agent_turn_outcome::answered)
					|| !latestAnswer().contains(QStringLiteral(" backend=")) || panel->pinned_conversation().has_value()
					|| window.side_chat()->head_oid_text().left(7) != earlierHead) {
					return { };
				}
				auto made = madeSince(known);
				if (made.empty() || !reread() || !open(aId) || tab->state() == qt::agent_tab_state::head_moved) {
					return { };
				}
				return made;
			};
			if (continueReplay(replays[0]).empty()) {
				return failLogged("pinned-continue", status() + " head=" + window.side_chat()->head_oid_text().toStdString() + " earlier=" + earlierHead.toStdString());
			}
			before = starts();
			if (!send(QStringLiteral("verify-move-note plain")) || !latestIs(core::agent_turn_outcome::answered) || starts() != before + 1U
				|| !latestAnswer().contains(moveNote(currentHead) + QStringLiteral(" reconcile-prompt=none saved-branch=none rewritten=yes"))
				|| latestNotice() != QStringLiteral("Updated to ") + currentHead + QStringLiteral(" — history rewritten")) {
				return failLogged("pinned-plain-move", status());
			}
			// Rebase onto the new head, with nothing in the way of it.
			const auto rebased = continueReplay(replays[1]);
			if (rebased.empty() || !writeFile(rebased / "course-rebase.txt", "carried over\n", false) || !send(QStringLiteral("verify-move-note rebase")) || !refusedWithAll(true)) {
				return failLogged("pinned-rebase-block", status());
			}
			// A setup publication for the same agent must not reload the
			// conversation. Changing this preference publishes immediately,
			// like a catalog result, without changing the agent or session.
			const auto toggleSuggestions = [&] {
				const auto shown    = tab->suggestions_shown();
				const auto selected = tab->session_menu()->selected();
				const auto turns    = tab->turn_count();
				const auto answer   = latestAnswer();
				const auto notice   = latestNotice();
				const auto state    = tab->state();
				tab->suggestions_toggle()->click();
				return tab->suggestions_shown() != shown && historyIn() && tab->session_menu()->selected() == selected
					&& tab->turn_count() == turns && latestAnswer() == answer && latestNotice() == notice && tab->state() == state;
			};
			if (!toggleSuggestions()) {
				return failLogged("pinned-rebase-settings-keep-refusal", status());
			}
			before = starts();
			if (!click(tab->banner_reconcile_buttons()[0]) || !latestIs(core::agent_turn_outcome::answered) || starts() != before + 1U
				|| !latestAnswer().contains(moveNote(currentHead) + QStringLiteral(" reconcile-prompt=none saved-branch=none")) || !latestNotice().contains(QStringLiteral("rebased"))
				|| !std::filesystem::exists(rebased / "course-rebase.txt")) {
				return failLogged("pinned-rebase", status());
			}
			if (!toggleSuggestions()) {
				return failLogged("pinned-rebase-settings-keep-answer", status());
			}
			// Ask the agent to reconcile: the built-in prompt follows the note.
			const auto asked = continueReplay(replays[2]);
			if (asked.empty() || !writeFile(asked / "course-ask.txt", "for the agent\n", false) || !send(QStringLiteral("verify-move-note ask")) || !refusedWithAll(true)) {
				return failLogged("pinned-ask-block", status());
			}
			before = starts();
			if (!click(tab->banner_reconcile_buttons()[2]) || !latestIs(core::agent_turn_outcome::answered) || starts() != before + 1U
				|| !latestAnswer().contains(moveNote(currentHead) + QStringLiteral(" reconcile-prompt=after-note saved-branch=present"))
				|| !latestNotice().contains(QStringLiteral("kept on bpr/saved/"))) {
				return failLogged("pinned-ask-agent", status());
			}
			if (!shutdown(*application)) {
				return EXIT_FAILURE;
			}
			std::cout << "agent-invocation-" << course << ":pass\n";
			return EXIT_SUCCESS;
		}
		if (replayCourse) {
			const auto profile = core::entry_profile_id(core::agent_protocol::claude_stream_json, 1U);
			if (!window.agent_tab()->choose_agent(profile.value())) {
				return fail(*application, "replay-agent-choice");
			}
			auto* tab       = window.agent_tab();
			auto* mode      = tab->session_notice();
			auto* histories = tab->history_button()->menu();
			if (!wait_until([&] { return !tab->ask_button()->property("conversationLoading").toBool() && histories && mode; })) {
				return fail(*application, "replay-history-ready");
			}
			const auto send = [&](const QString& aQuestion) {
				window.agent_tab()->question_editor()->setPlainText(aQuestion);
				if (!wait_until([&] { return tab->ask_button()->isEnabled(); })) {
					return false;
				}
				tab->ask_button()->click();
				return wait_until([&] {const auto count=tab->turn_count();return app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Quiescent && count>0U && tab->turn_outcome(count-1U)==core::agent_turn_outcome::answered; }, extended_agent_budget);
			};
			if (course == "transcript-replay") {
				if (tab->turn_count() != 0U) {
					return fail(*application, "legacy-not-silently-assigned");
				}
				if (!send(QStringLiteral("native source question"))) {
					return fail(*application, "replay-native-seed", panel->status_text().toStdString());
				}
				QMetaObject::invokeMethod(tab->history_button()->menu(), "aboutToShow");
				auto origin = QString{ };
				if (!wait_until([&] {origin=QString::fromStdString(tab->session_menu()->selected());return !origin.isEmpty() && tab->ask_button()->isEnabled(); })) {
					return fail(*application, "replay-native-origin");
				}
				const auto before    = app::detail::github_application_fixture_access::agent_invocation_evidence(*application);
				auto       workspace = std::filesystem::path{ };
				for (const auto& item : std::filesystem::recursive_directory_iterator(before.WorkspaceRoot)) {
					if (item.path().filename() == ".bpr-native-fixture-state") {
						workspace = item.path().parent_path();
						break;
					}
				}
				if (workspace.empty()) {
					return fail(*application, "replay-owned-workspace");
				}
				const auto pressure = workspace / "bpr-qualification-owned-pressure";
				if (std::filesystem::exists(pressure)) {
					return fail(*application, "storage-pressure-path-owned");
				}
				if (!tests::create_sparse_file(pressure, 16ULL * 1024ULL * 1024ULL * 1024ULL + 1ULL)) {
					return fail(*application, "large-project-sparse-file");
				}
				const auto continuedLargeProject = send(QStringLiteral("remember-tool-observation"));
				std::filesystem::remove(pressure);
				const auto afterPressure = app::detail::github_application_fixture_access::agent_invocation_evidence(*application);
				if (!continuedLargeProject || afterPressure.Statistics.ProcessStarts != before.Statistics.ProcessStarts + 1U
					|| afterPressure.Statistics.WorkspaceStarts != before.Statistics.WorkspaceStarts
					|| !std::filesystem::exists(workspace / ".bpr-native-fixture-state")) {
					return fail(*application, "large-project-native-continuation", panel->status_text().toStdString());
				}
				// The persistent backend still uses this directory between turns.
				// Windows therefore refuses to rename its live working directory.
				// Withhold the required ownership evidence instead: the same
				// retained-workspace inspection must refuse before any launch.
				const auto marker = workspace / ".git" / "bpr-owned-workspace";
				auto       held   = marker;
				held += ".course-held";
				auto markerError = std::error_code{ };
				if (!std::filesystem::is_regular_file(marker, markerError) || markerError
					|| std::filesystem::exists(held, markerError) || markerError) {
					return fail(*application, "missing-native-marker-owned", markerError.message());
				}
				std::filesystem::rename(marker, held, markerError);
				if (markerError) {
					return fail(*application, "missing-native-marker-held", markerError.message());
				}
				const auto restoreMarker = [&] {
					if (std::filesystem::exists(marker, markerError)) {
						markerError = std::make_error_code(std::errc::file_exists);
						return false;
					}
					if (markerError) {
						return false;
					}
					std::filesystem::rename(held, marker, markerError);
					return !markerError;
				};
				window.agent_tab()->question_editor()->setPlainText(QStringLiteral("failed request must not be replayed"));
				if (!wait_until([&] { return tab->ask_button()->isEnabled(); })) {
					const auto restored = restoreMarker();
					return fail(*application, restored ? "missing-native-send-ready" : "missing-native-marker-restore", markerError.message());
				}
				tab->ask_button()->click();
				const auto refused = wait_until([&] { return app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Quiescent && panel->status_text().contains(QStringLiteral("workspace_unavailable")); }, extended_agent_budget);
				if (!restoreMarker()) {
					return fail(*application, "missing-native-marker-restore", markerError.message());
				}
				if (!refused || app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Statistics.ProcessStarts != afterPressure.Statistics.ProcessStarts) {
					return fail(*application, "missing-native-no-retry", panel->status_text().toStdString());
				}
				auto* replay = tab->findChild<QAction*>(QStringLiteral("agentCarryOver"));
				if (!replay) {
					return fail(*application, "replay-explicit-offer");
				}
				replay->trigger();
				if (!wait_until([&] { return mode->text().startsWith(QStringLiteral("Carried over from a saved transcript.")) && tab->turn_count() == 2U && tab->ask_button()->isEnabled(); })) {
					return fail(*application, "replay-separate-projection");
				}
				if (app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Statistics.ProcessStarts != afterPressure.Statistics.ProcessStarts) {
					return fail(*application, "replay-choice-no-inference");
				}
				if (!send(QStringLiteral("verify-replay")) || !tab->turn_answer(tab->turn_count() - 1U).contains(QStringLiteral("transcript-replay-ok")) || !std::filesystem::exists(workspace / ".bpr-native-fixture-state")) {
					return fail(*application, "replay-shared-workspace", panel->output_text().toStdString());
				}
				for (auto* item : histories->actions()) {
					if (item->menu() != nullptr) {
						return fail(*application, "numbered-agent-slot-offered");
					}
				}
			} else {
				if (!wait_until([&] { return mode->text().startsWith(QStringLiteral("Carried over from a saved transcript.")) && tab->turn_count() >= 2U && tab->ask_button()->isEnabled(); })) {
					return fail(*application, "replay-restart-mode-and-history");
				}
				if (app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Statistics.ProcessStarts != 0U) {
					return fail(*application, "replay-restart-no-inference");
				}
				if (!send(QStringLiteral("verify-replay")) || !tab->turn_answer(tab->turn_count() - 1U).contains(QStringLiteral("transcript-replay-ok"))) {
					return fail(*application, "replay-restart-explicit-send", panel->output_text().toStdString());
				}
			}
			if (course == "transcript-replay") {
				const auto custom = core::entry_profile_id(core::agent_protocol::external_terminal, 3U);
				struct held_conversation_effects
				{
					std::function<void()> Release;
					void                  release()
					{
						if (Release) {
							Release();
							Release = { };
						}
					}
					~held_conversation_effects() { release(); }
				};
				// All setup and prior replay gestures are settled. Hold only now:
				// native history has its own queue and can answer this selection.
				auto       held                       = held_conversation_effects{ app::detail::github_application_fixture_access::hold_agent_conversation_effects(*application) };
				const auto chosen                     = tab->choose_agent(custom.value());
				const auto nativeReadyWhileLegacyHeld = chosen && wait_until([&] {
															const auto loaded = app::detail::github_application_fixture_access::agent_conversation_loaded(*application);
															return loaded.has_value() && !*loaded
																&& mode->text().contains(QStringLiteral("can't pick up this conversation where it stopped"))
																&& panel->selected_profile() == std::optional{ custom };
														},
																			 std::chrono::milliseconds{ 5000 });
				if (!nativeReadyWhileLegacyHeld) {
					held.release();
					return fail(*application, "nonresuming-independent-history-ready", mode->text().toStdString());
				}
				const auto before = app::detail::github_application_fixture_access::agent_invocation_evidence(*application);
				window.agent_tab()->question_editor()->setPlainText(QStringLiteral("unsupported native question"));
				if (!tab->ask_button()->property("conversationLoading").toBool() || tab->ask_button()->isEnabled()
					|| app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Statistics.ProcessStarts != before.Statistics.ProcessStarts) {
					held.release();
					return fail(*application, "nonresuming-send-blocked-until-both-histories-ready");
				}
				held.release();
				if (!wait_until([&] {
						const auto loaded = app::detail::github_application_fixture_access::agent_conversation_loaded(*application);
						return loaded.has_value() && *loaded && !tab->ask_button()->property("conversationLoading").toBool();
					})) {
					return fail(*application, "nonresuming-agent-choice");
				}
				if (!wait_until([&] { return tab->ask_button()->isEnabled(); })) {
					return fail(*application, "nonresuming-first-ready");
				}
				tab->ask_button()->click();
				if (!wait_until([&] { return app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Quiescent && panel->status_text().contains(QStringLiteral("private_storage_failure")); }, extended_agent_budget) || app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Statistics.ProcessStarts != before.Statistics.ProcessStarts) {
					return fail(*application, "unsupported-no-silent-fallback", panel->status_text().toStdString());
				}
				QMetaObject::invokeMethod(tab->history_button()->menu(), "aboutToShow");
				QApplication::processEvents();
				if (!mode->isVisibleTo(tab) || !mode->text().contains(QStringLiteral("can't pick up this conversation where it stopped"))) {
					return fail(*application, "unsupported-visible-capability");
				}
				if (!wait_until([&] { return tab->new_session_action()->isEnabled() && !tab->ask_button()->property("conversationLoading").toBool(); })) {
					return fail(*application, "unsupported-new-ready");
				}
				tab->new_session_action()->trigger();
				if (!wait_until([&] { return mode->text().startsWith(QStringLiteral("Carried over from a saved transcript.")) && tab->ask_button()->isEnabled(); })) {
					return fail(*application, "unsupported-replay-choice", mode->text().toStdString() + " status=" + panel->status_text().toStdString());
				}
				const auto unusedEntries = tab->session_menu()->ids().size();
				// Nothing was asked in it: New session is greyed, and says why.
				if (!wait_until([&] { return !tab->new_session_action()->isEnabled() && !tab->history_menu()->new_session_reason().isEmpty(); })) {
					return fail(*application, "unsupported-new-empty-greyed", tab->history_menu()->new_session_reason().toStdString());
				}
				tab->new_session_action()->trigger();
				if (!wait_until([&] { return tab->ask_button()->isEnabled(); }) || tab->session_menu()->ids().size() != unusedEntries || app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Statistics.ProcessStarts != before.Statistics.ProcessStarts) {
					return fail(*application, "unsupported-new-empty-reuse-no-inference");
				}
				if (!send(QStringLiteral("verify-nonresuming")) || !tab->turn_answer(tab->turn_count() - 1U).contains(QStringLiteral("nonresuming-replay-ok"))) {
					return fail(*application, "nonresuming-labelled-send", panel->output_text().toStdString());
				}
				if (!send(QStringLiteral("verify-nonresuming-followup")) || !tab->turn_answer(tab->turn_count() - 1U).contains(QStringLiteral("nonresuming-replay-ok"))) {
					return fail(*application, "nonresuming-second-generation-turn", panel->output_text().toStdString());
				}
				if (!tab->choose_agent(profile.value()) || !wait_until([&] { return mode->text().startsWith(QStringLiteral("Carried over from a saved transcript.")) && tab->turn_count() >= 2U && tab->ask_button()->isEnabled(); })) {
					return fail(*application, "legacy-return-after-custom");
				}
			}
			if (!window.grab().save(QString::fromStdU16String((dataRoot.parent_path() / (course == "transcript-replay" ? "transcript-replay.png" : "transcript-replay-reopen.png")).u16string())) || !shutdown(*application)) {
				return EXIT_FAILURE;
			}
			std::cout << "agent-invocation-" << course << ":pass\n";
			return EXIT_SUCCESS;
		}
		if (tourCourse) {
			// RFC-BPR-0133. The tour is written in its own tab, by the pull
			// request's author.
			window.open_tour_tab();
			auto* editor = window.tour_editor();
			auto* chat   = editor->side_chat();
			if (!wait_until([&] { return editor->shown().Draft && !editor->shown().Loading && editor->isVisible(); })) {
				return fail(*application, "tour-native-open");
			}
			if (course == "tour-native") {
				// [[BPR-1987]]. Change navigation prefers a base-side line when
				// available. This scenario requires a current-head source that
				// remains clear on reopen, not a historical line later mapped missing.
				auto* const surface  = window.comparison_surface();
				const auto  previous = surface->selected_source_range();
				const auto  result   = surface->current_result();
				if (!result) {
					return fail(*application, "tour-native-current-comparison");
				}
				const auto group = std::ranges::find_if(result->Alignment.Groups, [](const auto& aGroup) { return !aGroup.Right.empty(); });
				if (group == result->Alignment.Groups.end() || !surface->select_conversation_line(core::diff_side::right, group->Right.Begin)) {
					return fail(*application, "tour-native-select-current-head");
				}
				const auto selected = surface->selected_source_range();
				if (!selected || selected->first.Side != core::diff_side::right || selected->second != selected->first) {
					return fail(*application, "tour-native-current-head-selection");
				}
				window.add_tour_stop_action()->trigger();
				if (!wait_until([&] { return editor->shown().Draft && !editor->shown().Draft->Stops.empty() && !editor->shown().Saving; })) {
					return fail(*application, "tour-native-add-stop");
				}
				const auto& draft  = *editor->shown().Draft;
				const auto& source = draft.Stops.front().Original;
				if (!source || !core::valid(*source) || source->First.Side != core::diff_side::right || source->Last.Side != core::diff_side::right || source->Commit != draft.ObservedHead.value_or(draft.Head)
					|| source->First != selected->first || source->Last != selected->second) {
					return fail(*application, "tour-native-saved-current-head");
				}
				std::cout << "tour-native-source-input: base-preferred=" << (previous && previous->first.Side == core::diff_side::left) << " head-selected=1 saved-head=1\n";
			}
			const auto original = *editor->shown().Draft;
			if (original.Stops.empty()) {
				return fail(*application, "tour-native-restored-stop");
			}
			const auto stop                  = original.Stops.front().Id;
			auto       scopedProcesses       = std::set<std::string>{ };
			auto       retainedTourWorkspace = std::filesystem::path{ };
			for (const auto protocol : { core::agent_protocol::claude_stream_json, core::agent_protocol::codex_app_server }) {
				const auto profile = core::entry_profile_id(protocol, protocol == core::agent_protocol::claude_stream_json ? 1U : 2U);
				if (!window.agent_tab()->choose_agent(profile.value())) {
					return fail(*application, "tour-native-agent-choice");
				}
				for (const auto& thread : { core::tour_thread{ }, core::tour_thread{ core::tour_thread_kind::stop, stop } }) {
					editor->open_side_chat(thread);
					if (!wait_until([&] { return chat->current() == std::optional{ thread } && !chat->history_button()->property("loading").toBool(); })) {
						return fail(*application, "tour-native-history-loaded");
					}
					const auto prior              = chat->turn_count();
					auto       previousWorkspaces = std::set<std::filesystem::path>{ };
					const auto workspaceRoot      = dataRoot.parent_path();
					for (const auto& item : std::filesystem::recursive_directory_iterator(workspaceRoot)) {
						if (item.path().filename() == ".bpr-native-fixture-state") {
							previousWorkspaces.insert(item.path().parent_path());
						}
					}
					chat->composer()->setPlainText(thread.Kind == core::tour_thread_kind::stop ? QStringLiteral("explain-source-status") : QStringLiteral("Review this tour part"));
					if (!wait_until([&] { return chat->send_button()->isVisible() && chat->send_button()->isEnabled(); })) {
						return fail(*application, "tour-native-composer-ready");
					}
					// [[BPR-2040]]. The result is final before the same host's
					// cleanup retires. Hold only this reopened stop's cleanup.
					const auto checkRetirement = course == "tour-native-reopen" && protocol == core::agent_protocol::codex_app_server && thread.Kind == core::tour_thread_kind::stop;
					struct held_tour_retirement
					{
						std::function<void()> Release;
						std::function<bool()> Waiting;
						void                  release()
						{
							if (Release) {
								Release();
								Release = { };
							}
						}
						~held_tour_retirement() { release(); }
					};
					auto control = checkRetirement ? app::detail::github_application_fixture_access::hold_tour_retirement_effects(*application) : std::pair<std::function<void()>, std::function<bool()>>{ };
					auto held    = held_tour_retirement{ std::move(control.first), std::move(control.second) };
					if (checkRetirement && (!held.Release || !held.Waiting)) {
						return fail(*application, "tour-native-retirement-gate-armed");
					}
					chat->send_button()->click();
					if (checkRetirement) {
						if (!wait_until([&] { return held.Waiting() && chat->turn_count() > prior && chat->reply(chat->turn_count() - 1U) && chat->reply(chat->turn_count() - 1U)->original_body().find("process=") != std::string::npos; }, extended_agent_budget)) {
							held.release();
							return fail(*application, "tour-native-retirement-final-reply");
						}
						const auto before = app::detail::github_application_fixture_access::agent_invocation_evidence(*application);
						chat->composer()->setPlainText(QStringLiteral("remember-tool-observation"));
						// [[BPR-2253]]. Since [[BPR-2154]] words typed before
						// the host retires are a follow-up: the button is
						// Queue (or Steer), never Send, and what it queues is
						// released only by the retirement ([[BPR-2152]]).
						const auto followUp = chat->send_button()->accessibleName();
						if (before.Quiescent || chat->new_session_action()->isEnabled()
							|| (chat->send_button()->isEnabled() && followUp != QStringLiteral("Queue") && followUp != QStringLiteral("Steer"))
							|| chat->status_line(chat->turn_count() - 1U)->live()
							|| app::detail::github_application_fixture_access::agent_invocation_evidence(*application).AgentProcessLauncherInvocations != before.AgentProcessLauncherInvocations) {
							held.release();
							return fail(*application, "tour-native-capabilities-wait-for-retirement");
						}
						held.release();
					}
					if (!wait_until([&] { return chat->turn_count() > prior && chat->reply(chat->turn_count() - 1U) && chat->reply(chat->turn_count() - 1U)->original_body().find("process=") != std::string::npos && chat->new_session_action()->isEnabled(); }, extended_agent_budget)) {
						return fail(*application, "tour-native-first-answer", chat->chat_text().toStdString());
					}
					const auto first = chat->reply(chat->turn_count() - 1U)->original_body();
					if (thread.Kind == core::tour_thread_kind::stop && first.find("current-source-confirmed no-source-warning") == std::string::npos && first.find("accepted-update-confirmed") == std::string::npos) {
						return fail(*application, "tour-native-authoritative-source", first);
					}

					if (!scopedProcesses.insert(first.substr(first.find("process="))).second) {
						return fail(*application, "tour-native-thread-process-isolation");
					}
					if (!checkRetirement) {
						chat->composer()->setPlainText(QStringLiteral("remember-tool-observation"));
					}
					chat->send_button()->click();
					if (!wait_until([&] { return chat->turn_count() > prior + 1U && chat->reply(chat->turn_count() - 1U) && chat->reply(chat->turn_count() - 1U)->original_body().find("tool-observation-7f13") != std::string::npos && chat->new_session_action()->isEnabled(); }, extended_agent_budget)) {
						return fail(*application, "tour-native-followup", chat->chat_text().toStdString());
					}
					const auto second      = chat->reply(chat->turn_count() - 1U)->original_body();
					const auto identityKey = QStringLiteral("tour:%1:%2:%3").arg(static_cast<unsigned>(protocol)).arg(static_cast<unsigned>(thread.Kind)).arg(thread.Stop.value());
					if (native_fixture_field(first, "backend=") != native_fixture_field(second, "backend=")
						|| !verify_native_fixture_identity(second, identityKey, course == "tour-native-reopen", dataRoot.parent_path())) {
						return fail(*application, "tour-native-exact-backend-memory");
					}

					if (course == "tour-native") {
						auto createdWorkspaces = std::set<std::filesystem::path>{ };
						for (const auto& item : std::filesystem::recursive_directory_iterator(workspaceRoot)) {
							if (item.path().filename() == ".bpr-native-fixture-state") {
								createdWorkspaces.insert(item.path().parent_path());
							}
						}
						if (createdWorkspaces.size() != 1U || (!previousWorkspaces.empty() && createdWorkspaces != previousWorkspaces) || std::filesystem::exists(*createdWorkspaces.begin() / ".git" / "shallow")) {
							return fail(*application, "tour-native-complete-retained-workspace", "new-workspaces=" + std::to_string(createdWorkspaces.size()));
						}
						retainedTourWorkspace = *createdWorkspaces.begin();
					}

					if (first.substr(first.find("process=")) != second.substr(second.find("process="))) {
						return fail(*application, "tour-native-process-continuity");
					}
					auto expectedSaved = prior + 2U;
					if (thread.Kind == core::tour_thread_kind::stop) {
						const auto confirmedBefore = editor->shown().Draft->Stops.front();
						chat->composer()->setPlainText(QStringLiteral("update-source-explanation"));
						chat->send_button()->click();
						if (!wait_until([&] { return chat->new_session_action()->isEnabled() && chat->findChild<QPushButton*>(QStringLiteral("tourSideChatAccept")); }, extended_agent_budget)) {
							return fail(*application, "tour-native-update-proposal", chat->chat_text().toStdString());
						}
						chat->findChild<QPushButton*>(QStringLiteral("tourSideChatAccept"))->click();
						if (!wait_until([&] { return editor->shown().Draft->Stops.front().Body == "Source-preserving update from fixture." && !editor->shown().Saving; })) {
							return fail(*application, "tour-native-update-accepted");
						}
						const auto& after = editor->shown().Draft->Stops.front();
						if (after.Original != confirmedBefore.Original || after.Mapped != confirmedBefore.Mapped || after.Mapping != confirmedBefore.Mapping) {
							return fail(*application, "tour-native-update-keeps-confirmation");
						}
						editor->go_to_stop(stop);
						const auto* label = editor->findChild<QLabel*>(QStringLiteral("tourStopSource"));
						if (!label || label->text().contains(QStringLiteral("Lines not confirmed")) || label->text().contains(QStringLiteral("Source needs attention"))) {
							return fail(*application, "tour-native-update-source-label");
						}
						chat->composer()->setPlainText(QStringLiteral("explain-source-status"));
						chat->send_button()->click();
						if (!wait_until([&] { return chat->turn_count() > prior + 3U && chat->reply(chat->turn_count() - 1U) && chat->reply(chat->turn_count() - 1U)->original_body().find("accepted-update-confirmed") != std::string::npos && chat->new_session_action()->isEnabled(); }, extended_agent_budget)) {
							return fail(*application, "tour-native-current-accepted-snapshot", chat->chat_text().toStdString());
						}
						expectedSaved += 2U;
					}
					const auto acceptedBeforeNew = *editor->shown().Draft;

					if (thread.Kind == core::tour_thread_kind::tour) {
						if (!wait_until([&] { return editor->tour_agent()->draft_button()->isVisible() && editor->tour_agent()->draft_button()->isEnabled(); })) {
							return fail(*application, "tour-native-draft-ready");
						}
						editor->tour_agent()->draft_button()->click();
						if (!wait_until([&] { const auto& runs=editor->tour_agent()->session().Runs; return !runs.empty() && runs.back().Request==core::tour_agent_request::draft_tour && runs.back().State==core::tour_agent_run_state::answered; }, extended_agent_budget)) {
							return fail(*application, "tour-native-draft-proposal", editor->tour_agent()->transcript_text().toStdString());
						}
						// [[BPR-2138]], RFC-BPR-0101 (owner, 2026-11-12). Draft
						// Tour's first draft is a fresh run: it saves no turn in
						// the whole-tour conversation; its answer seeds the next.
					}
					QMetaObject::invokeMethod(chat->history_button()->menu(), "aboutToShow");
					auto priorId = QString{ };
					if (!wait_until([&] { const auto open=chat->session_rows().selected(); if (!open.empty() && chat->session_rows().turns(open)>=expectedSaved) { priorId=QString::fromStdString(open); } return !priorId.isEmpty() && !chat->history_button()->property("loading").toBool(); })) {
						return fail(*application, "tour-native-current-generation");
					}
					chat->new_session_action()->trigger();
					if (!wait_until([&] { return chat->turn_count() == 0U && !chat->history_button()->property("loading").toBool(); })) {
						return fail(*application, "tour-native-new-empty", chat->chat_text().toStdString());
					}
					const auto retained = chat->session_rows().ids().size();
					// Owner, attended review 2026-11-24: "New session either needs
					// to always work or get greyed out if it won't." On the session
					// nothing was asked in it is greyed, with why, and asks nothing.
					if (!wait_until([&] { return !chat->new_session_action()->isEnabled() && chat->history_menu()->new_session_reason() == QStringLiteral("This session is new: nothing has been asked in it."); })) {
						return fail(*application, "tour-native-new-empty-greyed", chat->history_menu()->new_session_reason().toStdString());
					}
					chat->new_session_action()->trigger();
					if (!wait_until([&] { return !chat->history_button()->property("loading").toBool(); }) || chat->session_rows().ids().size() != retained) {
						return fail(*application, "tour-native-empty-reuse");
					}

					if (priorId.isEmpty()) {
						return fail(*application, "tour-native-history-entry");
					}
					chat->session_rows().open(priorId.toStdString());
					if (!wait_until([&] { return chat->turn_count() >= prior + 2U && !chat->history_button()->property("loading").toBool(); })) {
						return fail(*application, "tour-native-history-reopen", chat->chat_text().toStdString());
					}
					if (thread.Kind == core::tour_thread_kind::tour) {
						auto* replay = chat->findChild<QAction*>(QStringLiteral("tourCarryOver"));
						if (!replay) {
							return fail(*application, "tour-replay-offer");
						}
						replay->trigger();
						auto* mode = chat->findChild<QLabel*>(QStringLiteral("tourSessionNotice"));
						if (!wait_until([&] { return mode && mode->text().startsWith(QStringLiteral("Carried over from a saved transcript.")) && !chat->history_button()->property("loading").toBool(); })) {
							return fail(*application, "tour-replay-mode");
						}
						const auto beforeReplay = chat->turn_count();
						chat->composer()->setPlainText(QStringLiteral("verify-replay"));
						chat->send_button()->click();
						if (!wait_until([&] { return chat->turn_count() > beforeReplay && chat->reply(chat->turn_count() - 1U) && chat->reply(chat->turn_count() - 1U)->original_body().find("transcript-replay-ok") != std::string::npos && chat->new_session_action()->isEnabled(); }, extended_agent_budget)) {
							return fail(*application, "tour-readonly-replay-send", chat->chat_text().toStdString());
						}
						if (!window.grab().save(QString::fromStdU16String((dataRoot.parent_path() / "transcript-replay-tour.png").u16string()))) {
							return fail(*application, "tour-replay-raster");
						}
						chat->session_rows().open(priorId.toStdString());
						if (!wait_until([&] { return mode->text().isEmpty() && mode->isHidden() && !chat->history_button()->property("loading").toBool(); })) {
							return fail(*application, "tour-native-provenance-after-replay");
						}
					}
					const auto beforeResume = chat->turn_count();
					chat->composer()->setPlainText(QStringLiteral("remember-tool-observation"));
					chat->send_button()->click();
					if (!wait_until([&] { return chat->turn_count() > beforeResume && chat->reply(chat->turn_count() - 1U) && chat->reply(chat->turn_count() - 1U)->original_body().find("memory=") != std::string::npos && chat->new_session_action()->isEnabled(); }, extended_agent_budget)
						|| !verify_native_fixture_identity(chat->reply(chat->turn_count() - 1U)->original_body(), identityKey, true, dataRoot.parent_path())) {
						return fail(*application, "tour-native-history-exact-memory-resume");
					}
					if (editor->shown().Draft->Stops != acceptedBeforeNew.Stops) {
						return fail(*application, "tour-native-new-preserves-accepted");
					}
				}
			}
			// Return to each chat after other agents/threads used the same files.
			// Exact per-conversation memory must survive switching and cache eviction.
			// Finish with an answered stop: the later persistent-process control
			// needs its current PID, not a historical reply from an evicted process.
			for (const auto protocol : { core::agent_protocol::claude_stream_json, core::agent_protocol::codex_app_server }) {
				const auto profile = core::entry_profile_id(protocol, protocol == core::agent_protocol::claude_stream_json ? 1U : 2U);
				if (!window.agent_tab()->choose_agent(profile.value())) {
					return fail(*application, "tour-native-return-agent");
				}
				for (const auto& thread : { core::tour_thread{ }, core::tour_thread{ core::tour_thread_kind::stop, stop } }) {
					editor->open_side_chat(thread);
					if (!wait_until([&] { return chat->current() == std::optional{ thread } && !chat->history_button()->property("loading").toBool(); })) {
						return fail(*application, "tour-native-return-ready");
					}
					const auto beforeRun = editor->tour_agent()->session().LastRun;
					const auto key       = QStringLiteral("tour:%1:%2:%3").arg(static_cast<unsigned>(protocol)).arg(static_cast<unsigned>(thread.Kind)).arg(thread.Stop.value());
					const auto question  = std::string{ "remember-tool-observation " } + std::string{ course } + ":" + key.toStdString();
					chat->composer()->setPlainText(QString::fromStdString(question));
					if (!wait_until([&] { return chat->send_button()->isVisible() && chat->send_button()->isEnabled(); })) {
						return fail(*application, "tour-native-return-send-ready");
					}
					chat->send_button()->click();
					if (!wait_until([&] {
							const auto& session = editor->tour_agent()->session();
							return session.LastRun > beforeRun && !session.Runs.empty() && session.Runs.back().Question == question && session.Runs.back().Thread == thread
								&& session.Runs.back().State == core::tour_agent_run_state::answered && session.Runs.back().Reply.find("memory=") != std::string::npos
								&& chat->turn_count() && chat->reply(chat->turn_count() - 1U) && chat->reply(chat->turn_count() - 1U)->original_body() == session.Runs.back().Reply && chat->new_session_action()->isEnabled();
						},
									extended_agent_budget)
						|| !verify_native_fixture_identity(chat->reply(chat->turn_count() - 1U)->original_body(), key, true, dataRoot.parent_path())) {
						return fail(*application, "tour-native-return-exact-memory", "key=" + key.toStdString() + " before-run=" + std::to_string(beforeRun) + " now=" + std::to_string(chat->turn_count()) + " answer=" + (chat->turn_count() && chat->reply(chat->turn_count() - 1U) ? chat->reply(chat->turn_count() - 1U)->original_body() : "none") + " chat=" + chat->chat_text().toStdString());
					}
				}
			}
			editor->open_side_chat({ core::tour_thread_kind::stop, stop });
			if (!wait_until([&] { return chat->current() == std::optional{ core::tour_thread{ core::tour_thread_kind::stop, stop } } && !chat->history_button()->property("loading").toBool(); })) {
				return fail(*application, "tour-native-last-stop-restored");
			}
			// Reset remains a separate confirmed BPR operation; Undo restores original scopes.
			const auto beforeReset = chat->chat_text();
			auto*      reset       = editor->findChild<QToolButton*>(QStringLiteral("tourResetTour"));
			if (!wait_until([&] { return reset && reset->isEnabled(); })) {
				return fail(*application, "tour-native-reset-ready");
			}
			reset->click();
			editor->findChild<QPushButton*>(QStringLiteral("tourResetConfirmButton"))->click();
			if (!wait_until([&] { return editor->shown().Draft->ChatGeneration != original.ChatGeneration && !editor->shown().Saving; })) {
				return fail(*application, "tour-native-reset");
			}
			editor->findChild<QPushButton*>(QStringLiteral("tourResetUndo"))->click();
			if (!wait_until([&] { return editor->shown().Draft->ChatGeneration == original.ChatGeneration && !editor->shown().Saving; })) {
				return fail(*application, "tour-native-undo-reset");
			}
			editor->open_side_chat({ core::tour_thread_kind::stop, stop });
			if (!wait_until([&] { return chat->chat_text() == beforeReset && !chat->history_button()->property("loading").toBool(); })) {
				return fail(*application, "tour-native-undo-history", chat->chat_text().toStdString());
			}
			if (course == "tour-native-reopen") {
				const auto pinned = app::detail::github_application_fixture_access::agent_chat_evidence(*application).Observed;
				if (!pinned || app::detail::github_application_fixture_access::review_ledger_file_exclusive(*application) != std::optional{ true }) {
					return fail(*application, "tour-native-head-move-ready");
				}
				window.github_refresh_action()->trigger();
				if (!wait_until([&] { const auto current = app::detail::github_application_fixture_access::agent_chat_evidence(*application).Observed; return current && current->HeadOid != pinned->HeadOid && (current->LeftEpoch != pinned->LeftEpoch || current->RightEpoch != pinned->RightEpoch); }, extended_agent_budget)) {
					return fail(*application, "tour-native-head-moved");
				}
				QMetaObject::invokeMethod(chat->history_button()->menu(), "aboutToShow");
				if (!wait_until([&] { const auto* action = chat->head_moved_card()->button_for(core::chat_notice_action::continue_at); return action && action->isVisible() && action->isEnabled() && !chat->history_button()->property("loading").toBool(); })) {
					return fail(*application, "tour-old-revision-action");
				}
				const auto beforeChoice = app::detail::github_application_fixture_access::agent_invocation_evidence(*application).AgentProcessLauncherInvocations;
				const auto oldProcess   = chat->reply(chat->turn_count() - 1U)->original_body();
				const auto oldId        = QString::fromStdString(chat->session_rows().selected());
				chat->composer()->setPlainText(QStringLiteral("verify-stale-native"));
				if (chat->send_button()->isEnabled()) {
					return fail(*application, "tour-stale-send-needs-choice");
				}
				chat->head_moved_card()->button_for(core::chat_notice_action::continue_at)->click();
				if (!chat->send_button()->isEnabled() || app::detail::github_application_fixture_access::agent_invocation_evidence(*application).AgentProcessLauncherInvocations != beforeChoice) {
					return fail(*application, "tour-old-choice-no-inference");
				}
				chat->send_button()->click();
				if (!wait_until([&] { return chat->new_session_action()->isEnabled() && chat->reply(chat->turn_count() - 1U) && chat->reply(chat->turn_count() - 1U)->original_body().find("stale-native-validated head=" + std::string{ core::canonical_hex(pinned->HeadOid).view() }) != std::string::npos; }, extended_agent_budget)) {
					return fail(*application, "tour-old-native-workspace-context", chat->chat_text().toStdString());
				}
				const auto continuedAnswer = chat->reply(chat->turn_count() - 1U)->original_body();
				if (continuedAnswer.substr(continuedAnswer.find("process=")) != oldProcess.substr(oldProcess.find("process="))) {
					return fail(*application, "tour-old-native-process-kept");
				}
				if (!window.grab().save(QString::fromStdU16String((dataRoot.parent_path() / "tour-old-revision.png").u16string()))) {
					return fail(*application, "tour-old-revision-raster");
				}
				chat->new_session_action()->trigger();
				if (!wait_until([&] { return chat->turn_count() == 0U && !chat->history_button()->property("loading").toBool(); })) {
					return fail(*application, "tour-current-native-generation");
				}
				const auto current = app::detail::github_application_fixture_access::agent_chat_evidence(*application).Observed;
				chat->composer()->setPlainText(QStringLiteral("verify-current-native"));
				chat->send_button()->click();
				if (!wait_until([&] { return current && chat->new_session_action()->isEnabled() && chat->reply(chat->turn_count() - 1U) && chat->reply(chat->turn_count() - 1U)->original_body().find("current-native-validated head=" + std::string{ core::canonical_hex(current->HeadOid).view() }) != std::string::npos; }, extended_agent_budget)) {
					return fail(*application, "tour-current-native-workspace-context", chat->chat_text().toStdString());
				}
				const auto freshAnswer = chat->reply(chat->turn_count() - 1U)->original_body();
				if (freshAnswer.substr(freshAnswer.find("process=")) == continuedAnswer.substr(continuedAnswer.find("process="))) {
					return fail(*application, "tour-current-native-distinct-process");
				}
				chat->session_rows().open(oldId.toStdString());
				if (!wait_until([&] { const auto* action = chat->head_moved_card()->button_for(core::chat_notice_action::continue_at); return action && action->isVisible() && !chat->history_button()->property("loading").toBool(); }) || chat->send_button()->isEnabled()) {
					return fail(*application, "tour-history-rechecks-old-choice");
				}
			}
			if (course == "tour-native") {
				// Withhold only this session's required marker. A failed continuation
				// must explain the workspace in the visible chat before any dispatch.
				const auto      marker = retainedTourWorkspace / ".git" / "bpr-owned-workspace";
				const auto      held   = retainedTourWorkspace / ".git" / "bpr-owned-workspace-held";
				std::error_code markerError;
				std::filesystem::rename(marker, held, markerError);
				if (markerError) {
					return fail(*application, "tour-native-marker-held", markerError.message());
				}
				const auto beforeRefusal = app::detail::github_application_fixture_access::agent_invocation_evidence(*application).AgentProcessLauncherInvocations;
				chat->composer()->setPlainText(QStringLiteral("this must refuse before the agent"));
				chat->send_button()->click();
				const auto refused = wait_until([&] { return chat->new_session_action()->isEnabled() && chat->chat_text().contains(QStringLiteral("retained native workspace")); }, extended_agent_budget);
				std::filesystem::rename(held, marker, markerError);
				if (markerError) {
					return fail(*application, "tour-native-marker-restored", markerError.message());
				}
				if (!refused || chat->chat_text().contains(QStringLiteral("Private history couldn't record"))
					|| app::detail::github_application_fixture_access::agent_invocation_evidence(*application).AgentProcessLauncherInvocations != beforeRefusal) {
					return fail(*application, "tour-native-workspace-refusal", chat->chat_text().toStdString());
				}
				if (!window.grab().save(QString::fromStdU16String((dataRoot.parent_path() / "native-tour-refusal.png").u16string()))) {
					return fail(*application, "tour-native-refusal-raster");
				}
			}
			const auto raster = dataRoot.parent_path() / (course == "tour-native" ? "native-tour.png" : "native-tour-reopen.png");
			if (!window.grab().save(QString::fromStdU16String(raster.u16string())) || !shutdown(*application)) {
				return EXIT_FAILURE;
			}
			std::cout << "agent-invocation-" << course << ":pass\n";
			return EXIT_SUCCESS;
		}
		for (const auto protocol : { core::agent_protocol::claude_stream_json, core::agent_protocol::codex_app_server }) {
			const auto entryId = protocol == core::agent_protocol::claude_stream_json ? 1U : 2U;
			const auto profile = core::entry_profile_id(protocol, entryId);
			const auto index   = panel->profile_selector()->findData(QVariant::fromValue<qulonglong>(profile.value()));
			if (index < 0) {
				return fail(*application, "native-profile");
			}
			if (!window.agent_tab()->choose_agent(profile.value())) {
				return fail(*application, "native-visible-agent-choice");
			}
			QApplication::processEvents();
			const auto before         = app::detail::github_application_fixture_access::agent_invocation_evidence(*application);
			const auto previousStarts = (entryId - 1U) * 4U;
			if (before.Statistics.ProcessStarts != previousStarts) {
				return fail(*application, "native-view-does-not-infer");
			}
			// The ordinary Agent-tab launch action traverses the production
			// profile/authority/private-run/workspace/process composition.
			window.agent_tab()->question_editor()->setPlainText(QStringLiteral("Review this pull request"));
			if (!wait_until([&] { return window.agent_tab()->ask_button()->isVisible() && window.agent_tab()->ask_button()->isEnabled(); })) {
				return fail(*application, "native-launch-ready", panel->status_text().toStdString());
			}
			window.agent_tab()->ask_button()->click();
			if (!wait_until([&] {
					const auto evidence = app::detail::github_application_fixture_access::agent_invocation_evidence(*application);
					return evidence.Quiescent && evidence.Statistics.ProcessStarts == previousStarts + 1U && panel->status_text().contains(QStringLiteral("success"));
				},
							extended_agent_budget)) {
				// Whether startup recovery refused the workspace neighbourhood,
				// and whether that folder exists: a refusal leaves none.
				const auto neighbourhood = dataRoot.parent_path() / (dataRoot.filename().native() + std::filesystem::path{ "-agent-workspaces-v1" }.native());
				const auto code          = fail(*application, "native-first-turn",
												panel->status_text().toStdString() + "\noutput:" + panel->output_text().toStdString() + "\nrecovery-refused="
													+ std::to_string(application->status().AgentWorkspaceRecoveryRefused) + " neighbourhood-exists=" + std::to_string(std::filesystem::exists(neighbourhood)));
				application.reset();
				relayLog("native-first-turn");
				return code;
			}
			const auto first = panel->output_text().toStdString();
			if (first.find("process=") == std::string::npos
				|| (course == "native-session" && first.find("First answer omits the tool observation") == std::string::npos)) {
				return fail(*application, "native-first-output");
			}
			if (!wait_until([&] {
					const auto count = window.agent_tab()->turn_count();
					return count > 0U && window.agent_tab()->turn_outcome(count - 1U) == core::agent_turn_outcome::answered
						&& window.agent_tab()->turn_answer(count - 1U) == QString::fromStdString(first).trimmed();
				})) {
				const auto count = window.agent_tab()->turn_count();
				return fail(*application, "native-visible-first-answer", "entry=" + std::to_string(entryId) + " count=" + std::to_string(count) + " expected=" + first + " actual=" + (count ? window.agent_tab()->turn_answer(count - 1U).toStdString() : "none"));
			}
			window.agent_tab()->question_editor()->setPlainText(QStringLiteral("remember-tool-observation"));
			if (!window.agent_tab()->ask_button()->isEnabled()) {
				return fail(*application, "native-followup-ready");
			}
			window.agent_tab()->ask_button()->click();
			if (!wait_until([&] {
					const auto evidence = app::detail::github_application_fixture_access::agent_invocation_evidence(*application);
					return evidence.Quiescent && evidence.Statistics.ProcessStarts == previousStarts + 2U && panel->status_text().contains(QStringLiteral("success"));
				},
							extended_agent_budget)) {
				return fail(*application, "native-followup", panel->status_text().toStdString());
			}
			const auto followup = panel->output_text().toStdString();
			if (followup.find("tool-observation-7f13 retained-file=yes") == std::string::npos
				|| first.substr(first.find("process=")) != followup.substr(followup.find("process="))
				|| native_fixture_field(first, "backend=") != native_fixture_field(followup, "backend=")
				|| !verify_native_fixture_identity(followup, QStringLiteral("agent:%1").arg(entryId), course == "native-session-reopen", dataRoot.parent_path())) {
				return fail(*application, "native-followup-continuity");
			}
			if (!wait_until([&] {
					const auto count = window.agent_tab()->turn_count();
					return count >= 2U && window.agent_tab()->turn_answer(count - 1U).contains(QStringLiteral("tool-observation-7f13"));
				})) {
				return fail(*application, "native-visible-answer");
			}
			const auto after = app::detail::github_application_fixture_access::agent_invocation_evidence(*application);
			// [[BPR-2345]]. Agent setup keeps the workspace its check made, and
			// the first turn takes it, so no turn here starts one: the first
			// session's turns use setup's, and a reopened one its retained one.
			if (after.Statistics.WorkspaceStarts != 0U) {
				return fail(*application, "native-retained-workspace", "workspace-starts=" + std::to_string(after.Statistics.WorkspaceStarts));
			}
			// Visible New session waits for admission and retains the completed native generation.
			QMetaObject::invokeMethod(window.agent_tab()->history_button()->menu(), "aboutToShow");

			auto* histories       = window.agent_tab()->history_button()->menu();
			auto  selectedHistory = QString{ };
			if (!wait_until([&] { const auto open=window.agent_tab()->session_menu()->selected(); if (!open.empty() && window.agent_tab()->session_menu()->turns(open)>=2U) { selectedHistory=QString::fromStdString(open); } return !selectedHistory.isEmpty() && window.agent_tab()->ask_button()->isEnabled(); })) {
				return fail(*application, "native-current-generation");
			}
			if (!window.agent_tab()->new_session_action()->isEnabled() || histories->actions().front() != window.agent_tab()->new_session_action()) {
				return fail(*application, "native-new-session-offered-first-in-history");
			}
			window.agent_tab()->new_session_action()->trigger();
			if (!wait_until([&] { return window.agent_tab()->turn_count() == 0U && window.agent_tab()->ask_button()->isEnabled(); })) {
				return fail(*application, "native-new-session-empty");
			}
			if (!histories || window.agent_tab()->session_menu()->ids().size() < 2U) {
				return fail(*application, "native-history-menu");
			}
			const auto retained = window.agent_tab()->session_menu()->ids().size();
			// On the session nothing was asked in, New session is greyed and
			// says why; pressed anyway, it asks the host nothing.
			if (!wait_until([&] { return !window.agent_tab()->new_session_action()->isEnabled() && window.agent_tab()->history_menu()->new_session_reason() == QStringLiteral("This session is new: nothing has been asked in it."); })) {
				return fail(*application, "native-new-session-greyed-when-new", window.agent_tab()->history_menu()->new_session_reason().toStdString());
			}
			window.agent_tab()->new_session_action()->trigger();
			if (!wait_until([&] { return window.agent_tab()->ask_button()->isEnabled(); }) || window.agent_tab()->session_menu()->ids().size() != retained) {
				return fail(*application, "native-empty-generation-reused");
			}
			window.agent_tab()->question_editor()->setPlainText(QStringLiteral("remember-tool-observation"));
			window.agent_tab()->ask_button()->click();
			if (!wait_until([&] { return window.agent_tab()->turn_count() == 1U && window.agent_tab()->turn_outcome(0U) == core::agent_turn_outcome::answered && window.agent_tab()->turn_answer(0U).contains(QStringLiteral("memory=")) && window.agent_tab()->ask_button()->isEnabled(); }, extended_agent_budget)) {
				return fail(*application, "native-new-generation-answer");
			}
			const auto fresh = window.agent_tab()->turn_answer(0U).toStdString();
			if (native_fixture_field(fresh, "backend=").empty()
				|| native_fixture_field(fresh, "backend=") == native_fixture_field(followup, "backend=")
				|| native_fixture_field(fresh, "memory=") == native_fixture_field(followup, "memory=")) {
				// NOLINTNEXTLINE(performance-inefficient-string-concatenation): a failure's message.
				return fail(*application, "native-new-generation-isolated-memory", "fresh=" + fresh + " original=" + followup + " visible=" + window.agent_tab()->turn_answer(0U).toStdString());
			}
			QMetaObject::invokeMethod(window.agent_tab()->history_button()->menu(), "aboutToShow");
			if (!wait_until([&] { return !window.agent_tab()->ask_button()->property("conversationLoading").toBool() && window.agent_tab()->ask_button()->isEnabled(); })) {
				return fail(*application, "native-new-generation-history-ready");
			}
			window.agent_tab()->session_menu()->open(selectedHistory.toStdString());
			if (!wait_until([&] { return window.agent_tab()->turn_count() >= 2U && window.agent_tab()->ask_button()->isEnabled(); })) {
				return fail(*application, "native-history-reopened");
			}
			const auto viewed = app::detail::github_application_fixture_access::agent_invocation_evidence(*application);
			if (viewed.Statistics.ProcessStarts != after.Statistics.ProcessStarts + 1U || viewed.Statistics.WorkspaceStarts != after.Statistics.WorkspaceStarts) {
				return fail(*application, "native-history-does-not-infer");
			}
			const auto beforeResume = window.agent_tab()->turn_count();
			window.agent_tab()->question_editor()->setPlainText(QStringLiteral("remember-tool-observation"));
			window.agent_tab()->ask_button()->click();
			if (!wait_until([&] { return window.agent_tab()->turn_count() > beforeResume && window.agent_tab()->turn_outcome(window.agent_tab()->turn_count() - 1U) == core::agent_turn_outcome::answered && window.agent_tab()->turn_answer(window.agent_tab()->turn_count() - 1U).contains(QStringLiteral("memory=")) && window.agent_tab()->ask_button()->isEnabled() && app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Statistics.ProcessStarts == previousStarts + 4U; }, extended_agent_budget)
				|| !verify_native_fixture_identity(window.agent_tab()->turn_answer(window.agent_tab()->turn_count() - 1U).toStdString(), QStringLiteral("agent:%1").arg(entryId), true, dataRoot.parent_path())) {
				return fail(*application, "native-history-exact-memory-resume");
			}
		}
		// [[BPR-2377]]. History › Sessions' rows through the real window, on
		// the fixture agent's sessions: a name becomes the session's title in
		// the rows and the tab's header; an empty name restores the default;
		// the trash can asks first, removes BetterPullReview's record and
		// transcript, keeps a workspace other sessions use, and leaves the
		// agent's own session files (the fixture's backend memory) alone.
		if (course == "native-session") {
			auto* const tab   = window.agent_tab();
			auto* const rows  = tab->session_menu();
			const auto  title = tab->session_title()->text();
			QMetaObject::invokeMethod(tab->history_button()->menu(), "aboutToShow");
			if (!wait_until([&] { return rows->ids().size() >= 2U && !rows->selected().empty(); })) {
				return fail(*application, "session-rows");
			}
			const auto openId  = rows->selected();
			auto       otherId = std::string{ };
			for (const auto& id : rows->ids()) {
				otherId = id != openId ? id : otherId;
			}
			rows->rename(openId, QStringLiteral("Course parser review"));
			if (!wait_until([&] { return tab->session_title()->text() == QStringLiteral("Course parser review") && rows->status() == QStringLiteral("Renamed."); })) {
				return fail(*application, "session-rename-shown", tab->session_title()->text().toStdString() + " status=" + rows->status().toStdString());
			}
			if (!window.grab().save(QString::fromStdU16String((dataRoot.parent_path() / "session-renamed.png").u16string()))) {
				return fail(*application, "session-rename-raster");
			}
			rows->rename(openId, QString{ });
			if (!wait_until([&] { return tab->session_title()->text() == title; })) {
				return fail(*application, "session-rename-restored", tab->session_title()->text().toStdString());
			}
			const auto workspaceState = [&] {
				const auto root = app::detail::github_application_fixture_access::agent_invocation_evidence(*application).WorkspaceRoot;
				for (const auto& item : std::filesystem::recursive_directory_iterator(root)) {
					if (item.path().filename() == ".bpr-native-fixture-state") {
						return true;
					}
				}
				return false;
			};
			const auto agentOwnFiles = dataRoot.parent_path() / "native-backend-memory";
			if (!workspaceState() || !std::filesystem::exists(agentOwnFiles) || otherId.empty()) {
				return fail(*application, "session-delete-preconditions");
			}
			const auto rowsBefore = rows->ids().size();
			rows->ask_delete(otherId);
			auto* const question = rows->question();
			if (question == nullptr || !question->isVisible()) {
				return fail(*application, "session-delete-asks");
			}
			question->findChild<QPushButton*>(QStringLiteral("deleteAgentSessionConfirm"))->click();
			if (!wait_until([&] { return rows->ids().size() == rowsBefore - 1U && rows->turns(otherId) == 0U && rows->status().startsWith(QStringLiteral("Deleted")) && !rows->status().contains(QStringLiteral("with its agent workspace")); })) {
				return fail(*application, "session-delete-shared", rows->status().toStdString());
			}
			if (!workspaceState() || !std::filesystem::exists(agentOwnFiles) || tab->turn_count() < 2U) {
				return fail(*application, "session-delete-kept-shared-workspace-and-agent-files");
			}
			std::cout << "AGENT_SESSION_MANAGEMENT:renamed:restored:deleted-shared:workspace-kept:agent-files-kept\n";
			// Owner, attended review 2026-11-24: "New session either needs to
			// always work or get greyed out if it won't. Right now you click
			// it and it does nothing which feels broken. You can tell it does
			// nothing because if you rename the session it keeps its name."
			// A named session with turns: New session opens an empty, unnamed
			// one and keeps the named one in History; on that new session it
			// is greyed, says why, and asks nothing.
			auto* const fresh = tab->new_session_action();
			rows->rename(openId, QStringLiteral("Named before New session"));
			if (!wait_until([&] { return tab->session_title()->text() == QStringLiteral("Named before New session") && fresh->isEnabled() && tab->history_menu()->new_session_reason().isEmpty(); })) {
				return fail(*application, "new-session-offered-on-a-named-session", tab->history_menu()->new_session_reason().toStdString());
			}
			const auto namedRows = rows->ids().size();
			fresh->trigger();
			if (!wait_until([&] { return tab->turn_count() == 0U && tab->session_title()->text() == title && !rows->selected().empty() && rows->selected() != openId && rows->ids().size() == namedRows + 1U && rows->turns(openId) >= 2U; })) {
				return fail(*application, "new-session-opens-an-empty-unnamed-session", tab->session_title()->text().toStdString() + " rows=" + std::to_string(rows->ids().size()));
			}
			if (!wait_until([&] { return !fresh->isEnabled() && tab->history_menu()->new_session_reason() == QStringLiteral("This session is new: nothing has been asked in it."); })) {
				return fail(*application, "new-session-greyed-on-the-new-session", tab->history_menu()->new_session_reason().toStdString());
			}
			const auto newId = rows->selected();
			fresh->trigger();
			QApplication::processEvents();
			if (rows->selected() != newId || rows->ids().size() != namedRows + 1U) {
				return fail(*application, "new-session-greyed-asks-nothing");
			}
			if (!window.grab().save(QString::fromStdU16String((dataRoot.parent_path() / "new-session-empty.png").u16string()))) {
				return fail(*application, "new-session-raster");
			}
			// The named session is still in History: it opens with its turns
			// and its name. The course leaves the tab as it found it.
			rows->open(openId);
			if (!wait_until([&] { return rows->selected() == openId && tab->turn_count() >= 2U && tab->session_title()->text() == QStringLiteral("Named before New session") && fresh->isEnabled(); })) {
				return fail(*application, "new-session-kept-the-named-session", tab->session_title()->text().toStdString());
			}
			rows->rename(openId, QString{ });
			if (!wait_until([&] { return tab->session_title()->text() == title; })) {
				return fail(*application, "new-session-course-name-restored", tab->session_title()->text().toStdString());
			}
			rows->ask_delete(newId);
			if (rows->question() == nullptr || !rows->question()->isVisible()) {
				return fail(*application, "new-session-course-delete-asks");
			}
			rows->question()->findChild<QPushButton*>(QStringLiteral("deleteAgentSessionConfirm"))->click();
			if (!wait_until([&] { return rows->ids().size() == namedRows && rows->selected() == openId && tab->turn_count() >= 2U; })) {
				return fail(*application, "new-session-course-restored", rows->status().toStdString());
			}
			std::cout << "AGENT_NEW_SESSION:named-session-kept:empty-unnamed-opened:greyed-when-new:asks-nothing\n";
		}
		const auto renderPath = dataRoot.parent_path() / (course == "native-session-reopen" ? "native-reopen.png" : "native-agent-tab.png");
		if (!window.grab().save(QString::fromStdU16String(renderPath.u16string()))) {
			return fail(*application, "native-render");
		}
		if (!shutdown(*application) || application->status().AgentWorkspaceCleanupFailed) {
			return EXIT_FAILURE;
		}
		std::cout << "agent-invocation-" << course << ":pass\n";
		return EXIT_SUCCESS;
	}

	if (setupWrapper) {
		window.choose_modality(qt::review_modality::review);
		if (!window.ai_tools_action()->isChecked()) {
			window.ai_tools_action()->trigger();
		}
		window.tray_tabs()->setCurrentIndex(2);
		// [[BPR-2215]]. Since main's BPR-2256 merge the setup is not open on
		// its own here (its page stayed hidden behind the Agent tab on Ubuntu
		// and Windows), so the course opens it as the reviewer does.
		window.open_agent_setup();
		auto* const setup            = window.agent_setup();
		const auto  button           = [setup](const QString& aName) { return setup->findChild<QPushButton*>(aName); };
		const auto  changeRepository = [setup] {
			auto* const step = setup->findChild<QWidget*>(QStringLiteral("agentSetupStep2"));
			return step != nullptr ? step->findChild<QPushButton*>(QStringLiteral("agentSetupChange")) : nullptr;
		};
		if (!wait_until([&] { return changeRepository() != nullptr; })) {
			return fail(*application, "wrapper-setup-clone-search", setup->step_text().toStdString());
		}
		changeRepository()->click();
		if (!wait_until([&] { return setup->isVisible() && button(QStringLiteral("agentSetupUseClone")) != nullptr && button(QStringLiteral("agentSetupUseClone"))->isEnabled(); })) {
			const auto* const useClone = button(QStringLiteral("agentSetupUseClone"));
			// The first hidden widget from the setup up, by class and name.
			auto hidden = std::string{ };
			for (const QWidget* at = setup; at != nullptr; at = at->parentWidget()) {
				if (at->isHidden()) {
					hidden += std::string{ at->metaObject()->className() } + "/" + at->objectName().toStdString() + " ";
				}
			}
			relayLog("wrapper-setup-repository");
			return fail(*application, "wrapper-setup-repository",
						"visible=" + std::to_string(setup->isVisible()) + " button=" + std::to_string(useClone != nullptr) + " enabled=" + std::to_string(useClone != nullptr && useClone->isEnabled())
							+ " buttons=" + std::to_string(setup->findChildren<QPushButton*>(QStringLiteral("agentSetupUseClone")).size()) + " tray-tab=" + std::to_string(window.tray_tabs()->currentIndex())
							+ " files=" + std::to_string(window.files_drawer()->contents_view()->model()->rowCount()) + " github=" + window.github_status_text()
							+ " hidden=" + hidden + "\n" + setup->step_text().toStdString());
		}
		button(QStringLiteral("agentSetupUseClone"))->click();
		if (!wait_until([&] { return button(QStringLiteral("agentSetupCheck")) != nullptr; })) {
			return fail(*application, "wrapper-setup-check");
		}
		const auto gitRoot       = diagnosticGit->parent_path();
		const auto agentHold     = externalExecutable.parent_path() / ".bpr-hold-agent-status";
		const auto workspaceHold = gitRoot / ".bpr-hold-workspace";
		const auto touch         = [](const std::filesystem::path& aPath) { auto marker = std::ofstream{ aPath }; marker << "hold"; };
		touch(agentHold);
		touch(workspaceHold);
		touch(gitRoot / workspace_failure_marker);
		button(QStringLiteral("agentSetupCheck"))->click();
		if (!wait_until([&] { return std::filesystem::is_regular_file(externalExecutable.parent_path() / ".bpr-agent-status-waiting")
								  && std::filesystem::is_regular_file(gitRoot / ".bpr-workspace-waiting"); }, extended_agent_budget)
			|| !setup->step_text().contains(QStringLiteral("Checking agent and preparing workspace")) || button(QStringLiteral("agentSetupCheck")) != nullptr) {
			return fail(*application, "wrapper-setup-both-busy");
		}
		std::filesystem::remove(workspaceHold);
		if (!wait_until([&] { return setup->findChild<QToolButton*>(QStringLiteral("agentSetupShowWorkspaceLog")) != nullptr; })
			|| !setup->step_text().contains(QStringLiteral("Checking agent")) || button(QStringLiteral("agentSetupCheck")) != nullptr) {
			return fail(*application, "wrapper-setup-agent-still-busy");
		}
		std::filesystem::remove(agentHold);
		if (!wait_until([&] { return button(QStringLiteral("agentSetupCheckPrivateCopy")) != nullptr; })) {
			return fail(*application, "wrapper-setup-fallback");
		}
		std::filesystem::remove(gitRoot / workspace_failure_marker);
		std::filesystem::remove(gitRoot / ".bpr-workspace-waiting");
		touch(workspaceHold);
		button(QStringLiteral("agentSetupCheckPrivateCopy"))->click();
		if (!wait_until([&] { return std::filesystem::is_regular_file(gitRoot / ".bpr-workspace-waiting") && setup->step_text().contains(QStringLiteral("Preparing workspace")); }, extended_agent_budget)
			|| button(QStringLiteral("agentSetupCheck")) != nullptr) {
			return fail(*application, "wrapper-setup-fallback-retries-with-workspace-progress");
		}
		// Stop reaches the workspace's token, and retry remains unavailable
		// until that cancelled materialization has settled and cleaned up.
		const auto cacheBeforeStop = snapshot_fixture_cache(dataRoot / "repositories" / "v1");
		if (!cacheBeforeStop) {
			return fail(*application, "wrapper-cache-before-stop");
		}
		button(QStringLiteral("agentSetupStop"))->click();
		std::filesystem::remove(workspaceHold);
		if (!wait_until([&] { return button(QStringLiteral("agentSetupCheck")) != nullptr; }, extended_agent_budget)) {
			return fail(*application, "wrapper-setup-stop-settles");
		}
		button(QStringLiteral("agentSetupCheck"))->click();
		if (!wait_until([&] { return !setup->needed() && window.agent_tab()->state() != qt::agent_tab_state::setting_up; }, extended_agent_budget)) {
			return fail(*application, "wrapper-setup-ready");
		}
		if (snapshot_fixture_cache(dataRoot / "repositories" / "v1") != cacheBeforeStop) {
			return fail(*application, "wrapper-cancellation-and-retry-keeps-source-cache");
		}
		// The wrapper reports third-party Bedrock sign-in as pretty JSON,
		// and needs its saved --no-extra-output argument for a readable answer.
		// Successful setup saves this same entry for subsequent requests.
		if (!wait_until([&] {
				const auto checked = adapters::sqlite::make_agent_setup_store(dataRoot)->load();
				return checked && checked->PreferredAgent == 1U && !checked->Agents.empty()
					&& checked->Agents.front().Arguments == std::vector<std::string>{ "--no-extra-output" };
			})) {
			return fail(*application, "wrapper-setup-exact-entry");
		}
		// [[BPR-1859]]. Settings › Agents › Check agent runs the
		// same check through the same host: while it runs it is not offered
		// again and offers Stop; it passes inline, and once the program is
		// gone it says so with its remedy.
		auto* const programs = window.agent_programs();
		std::filesystem::remove(externalExecutable.parent_path() / ".bpr-agent-status-waiting");
		touch(agentHold);
		if (programs->check_button() == nullptr || !programs->check_button()->isEnabled()) {
			return fail(*application, "settings-check-offered", programs->check_note()->text().toStdString());
		}
		programs->check_button()->click();
		if (!wait_until([&] { return std::filesystem::is_regular_file(externalExecutable.parent_path() / ".bpr-agent-status-waiting"); }, extended_agent_budget)
			|| programs->check_button()->isEnabled() || !programs->stop_check_button()->isVisibleTo(programs) || !programs->check_note()->text().startsWith(QStringLiteral("Checking"))) {
			return fail(*application, "settings-check-running", programs->check_note()->text().toStdString());
		}
		std::filesystem::remove(agentHold);
		const auto settingsPassed = QStringLiteral("✓ Claude process wrapper reports signed in");
		if (!wait_until([&] { return programs->check_button()->isEnabled() && programs->check_result_text().contains(settingsPassed) && !programs->check_result_text().contains(QChar{ 0x2715 }); },
						extended_agent_budget)) {
			return fail(*application, "settings-check-passed", programs->check_result_text().toStdString());
		}
		if (window.agent_tab()->state() == qt::agent_tab_state::setting_up) {
			return fail(*application, "settings-check-keeps-setup-finished");
		}
		const auto renderSettings = qEnvironmentVariable("BPR_SETUP_RENDER_DIR");
		std::filesystem::remove(externalExecutable);
		programs->check_button()->click();
		if (!wait_until([&] { return programs->check_button()->isEnabled() && programs->check_result_text().contains(QStringLiteral("✕")); }, extended_agent_budget)
			|| programs->check_result_text().contains(settingsPassed)) {
			return fail(*application, "settings-check-failed", programs->check_result_text().toStdString());
		}
		if (!renderSettings.isEmpty()) {
			QDir{ }.mkpath(renderSettings);
			static_cast<void>(programs->grab().save(renderSettings + QStringLiteral("/composed-settings-check-failed.png")));
		}
		// [[BPR-2345]]. The successful check kept its workspace and a check
		// again reuses it, so the reviewer's Remove in Settings drops it first:
		// the next check then builds a workspace, which the marker fails.
		if (!wait_until([&] { return programs->workspace_remove_button()->isEnabled(); }, extended_agent_budget)) {
			return fail(*application, "wrapper-setup-kept-workspace", programs->workspace_usage_label()->text().toStdString());
		}
		// [[BPR-2377]]. Remove… now leads to Clear local data, which reopens
		// the profile; this course removes them in place instead.
		app::detail::github_application_fixture_access::remove_idle_agent_workspaces(*application);
		if (!wait_until([&] { return programs->workspace_usage_label()->text().startsWith(QStringLiteral("Retained agent workspaces: none.")); }, extended_agent_budget)) {
			return fail(*application, "wrapper-setup-kept-workspace-removed", programs->workspace_usage_label()->text().toStdString());
		}
		{
			auto marker = std::ofstream{ diagnosticGit->parent_path() / workspace_failure_marker };
			marker << "fail the workspace after the successful setup check\n";
			if (!marker) {
				return fail(*application, "wrapper-setup-diagnostic-marker");
			}
		}
		setup->begin(core::setup_step::check);
		button(QStringLiteral("agentSetupCheck"))->click();
		if (!wait_until([&] {
				return setup->findChild<QToolButton*>(QStringLiteral("agentSetupShowDetails")) != nullptr
					&& setup->findChild<QToolButton*>(QStringLiteral("agentSetupShowWorkspaceLog")) != nullptr;
			},
						extended_agent_budget)) {
			return fail(*application, "wrapper-setup-diagnostics");
		}
		setup->findChild<QToolButton*>(QStringLiteral("agentSetupShowDetails"))->click();
		setup->findChild<QToolButton*>(QStringLiteral("agentSetupShowWorkspaceLog"))->click();
		if (!wait_until([&] {
				const auto output = setup->findChild<QPlainTextEdit*>(QStringLiteral("agentSetupShowDetailsText"));
				const auto log    = setup->findChild<QPlainTextEdit*>(QStringLiteral("agentSetupShowWorkspaceLogText"));
				const auto labels = setup->findChildren<QLabel*>();
				return output != nullptr && log != nullptr && output->height() >= output->minimumHeight() && log->height() >= log->minimumHeight()
					&& std::ranges::all_of(labels, [setup](const QLabel* aLabel) {
						   return !aLabel->isVisibleTo(setup) || !aLabel->wordWrap() || aLabel->height() >= aLabel->heightForWidth(aLabel->width());
					   });
			})) {
			return fail(*application, "wrapper-setup-readable-layout");
		}
		auto* const agentOutput     = setup->findChild<QPlainTextEdit*>(QStringLiteral("agentSetupShowDetailsText"));
		auto* const workspaceOutput = setup->findChild<QPlainTextEdit*>(QStringLiteral("agentSetupShowWorkspaceLogText"));
		if (agentOutput == nullptr || workspaceOutput == nullptr || !agentOutput->isVisibleTo(setup) || !workspaceOutput->isVisibleTo(setup)
			|| !agentOutput->toPlainText().contains(QStringLiteral("failed_to_start"))
			|| workspaceOutput->toPlainText() != QString::fromUtf8(redacted_git_diagnostic.data(), static_cast<qsizetype>(redacted_git_diagnostic.size()))) {
			return fail(*application, "wrapper-setup-diagnostic-content");
		}
		const auto renderRoot = qEnvironmentVariable("BPR_SETUP_RENDER_DIR");
		if (!renderRoot.isEmpty()) {
			QDir{ }.mkpath(renderRoot);
			if (!window.grab().save(renderRoot + QStringLiteral("/composed-wrapper-details.png"))) {
				return fail(*application, "wrapper-setup-render");
			}
		}
		// [[BPR-2377]]. Reset agents… is Clear local data's Agent setup: the
		// real History action opens Settings › Storage & privacy with only
		// Agent setup checked, Clear… asks once, and the confirmed selection
		// runs while the profile reopens. The desktop does that close and
		// reopen; this course, started without it, takes the request where
		// the desktop would and reopens the profile with it. Then the durable
		// settings: no legacy fallback may survive the canonical reset.
		auto* const reset = window.findChild<QAction*>(QStringLiteral("agentResetAgentsAction"));
		if (reset == nullptr) {
			return fail(*application, "wrapper-setup-reset-action");
		}
		auto requested = std::optional<core::profile_data_reset_request>{ };
		window.set_profile_data_reset_dispatch([&requested](const core::profile_data_reset_request aRequest) { requested = aRequest; });
		reset->trigger();
		auto* const clear      = window.profile_reset_panel_widget();
		const auto  agentSetup = core::profile_data_reset_selection{ core::profile_data_reset::agent_setup };
		if (!wait_until([&] {
				return clear != nullptr && window.settings() != nullptr && clear->isVisibleTo(window.settings())
					&& clear->checked() == core::plan_profile_data_reset(agentSetup).Selection && clear->clear_button()->isEnabled();
			})) {
			return fail(*application, "wrapper-setup-reset-opens-clear", clear != nullptr ? std::to_string(clear->checked().bits()) : "no panel");
		}
		clear->clear_button()->click();
		QApplication::processEvents();
		auto* const question = dynamic_cast<qt::profile_reset_confirmation*>(clear->window()->findChild<QDialog*>(QStringLiteral("profileResetConfirmation")));
		if (question == nullptr || !question->isVisible() || question->reset() != agentSetup) {
			return fail(*application, "wrapper-setup-reset-confirmation");
		}
		if (question->copy_box() != nullptr) {
			question->copy_box()->setChecked(false);
		}
		if (question->acknowledge_box() != nullptr) {
			question->acknowledge_box()->setChecked(true);
		}
		question->confirm_button()->click();
		if (!wait_until([&] { return requested.has_value(); }) || requested->Reset != agentSetup) {
			return fail(*application, "wrapper-setup-reset-request");
		}
		const auto noPublication = app::detail::github_application_fixture_access::review_mutation_evidence(*application).Submissions == 0U;
		if (!shutdown(*application) || !noPublication) {
			return EXIT_FAILURE;
		}
		application.reset();
		auto reopenOptions                    = app::detail::github_public_path_fixture_options{ };
		reopenOptions.ApplicationDataRoot     = dataRoot;
		reopenOptions.DataReset               = *requested;
		reopenOptions.ExternalAgentExecutable = externalExecutable;
		reopenOptions.GitExecutable           = diagnosticGit;
		auto       reopened                   = std::unique_ptr<app::github_application>{ };
		auto       reopenSettled              = false;
		const auto onReopened                 = [&](auto aResult) {
			reopenSettled = true;
			if (aResult) {
				reopened = std::move(*aResult);
			}
		};
		auto restart = app::detail::github_application_fixture_access::start(app::detail::github_public_path_fixture::github_com, std::move(reopenOptions), onReopened);
		if (!wait_until([&] { return reopenSettled && restart && restart->is_quiescent(); }, extended_agent_budget) || !reopened) {
			report("wrapper-setup-reset-reopen");
			return EXIT_FAILURE;
		}
		const auto cleared = app::detail::github_application_fixture_access::take_profile_data_reset_report(*reopened);
		if (!cleared || cleared->Outcome.Reason != core::release_maintenance_reason::none || !cleared->Outcome.Failed.empty() || cleared->Outcome.Reset != agentSetup) {
			return fail(*reopened, "wrapper-setup-reset-report");
		}
		reopened->show();
		// The reopened profile starts at Home: the course opens the same pull
		// request and the setup again, as the reviewer would.
		auto& freshWindow = reopened->window();
		freshWindow.github_connect_action()->trigger();
		if (!wait_until([&] { return freshWindow.github_open_action()->isEnabled(); })) {
			return fail(*reopened, "wrapper-setup-reset-connect", freshWindow.github_status_text());
		}
		freshWindow.home_open_bar()->setText(QStringLiteral("octo-org/review-repository#17"));
		freshWindow.home_open_action()->trigger();
		if (!wait_until([&] { return freshWindow.files_drawer()->contents_view()->model()->rowCount() != 0; })) {
			return fail(*reopened, "wrapper-setup-reset-open");
		}
		freshWindow.choose_modality(qt::review_modality::review);
		if (!freshWindow.ai_tools_action()->isChecked()) {
			freshWindow.ai_tools_action()->trigger();
		}
		freshWindow.tray_tabs()->setCurrentIndex(2);
		freshWindow.open_agent_setup();
		auto* const freshSetup = freshWindow.agent_setup();
		if (!wait_until([&] {
				auto       legacy = adapters::sqlite::make_workbench_defaults_store({ .StorageRoot = dataRoot });
				const auto kept   = legacy ? (*legacy)->load_preferences({ }) : application::workbench_settings_result<application::workbench_profile_preferences>{ std::unexpected{ application::workbench_settings_error{ } } };
				const auto fresh  = adapters::sqlite::make_agent_setup_store(dataRoot)->load();
				return kept && kept->ClaudeWrapper.empty() && kept->ClaudeModel.empty()
					&& kept->Behaviour.MarkRead == application::review_mark_read_behaviour::when_fully_seen
					&& fresh && fresh->Agents.empty() && fresh->AgentsMoved && freshSetup->step_text().contains(QStringLiteral("No agent found"));
			})) {
			return fail(*reopened, "wrapper-setup-durable-reset", freshSetup->step_text().toStdString());
		}
		const auto reopenedNoPublication = app::detail::github_application_fixture_access::review_mutation_evidence(*reopened).Submissions == 0U;
		if (!shutdown(*reopened) || !reopenedNoPublication) {
			return EXIT_FAILURE;
		}
		std::cout << "agent-invocation-setup-wrapper:pass\n";
		return EXIT_SUCCESS;
	}

	auto offerings = wait_terms{ };
	if (!wait_until_reporting(offerings, [&window, panel](wait_terms& aTerms) {
			aTerms.note(
				"profiles",
				static_cast<std::uint64_t>(panel->profile_selector()->count()));
			return aTerms.require(
					   "files-listed",
					   window.files_drawer()->contents_view()->model()->rowCount()
						   != 0)
				&& aTerms.require(
					"profiles-is-four", panel->profile_selector()->count() == 4)
				&& aTerms.require(
					"disclosure-present", !panel->disclosure_text().isEmpty());
		})) {
		return fail(
			*application, "agent-authority-and-offerings", offerings.render());
	}
	// [[BPR-0771]]. Opening from the Home bar lands on the reviewer's opening
	// modality, Overview by default; the retired locator this course opened
	// through left the window on Review. The course is about the review
	// surface, so it chooses Review from the strip, as a reviewer would.
	window.choose_modality(qt::review_modality::review);
	QApplication::processEvents();
	if (course == "positive-reopen") {
		const auto catalog = app::detail::github_application_fixture_access::
			agent_session_catalog(*application);
		const auto fixture = app::detail::github_application_fixture_access::evidence(
			*application);
		const auto exact = catalog.has_value()
			&& catalog->Catalog.Latest.has_value()
			&& catalog->Catalog.Latest->Id == core::agent_session_id{ 1U }
			&& catalog->Catalog.Latest->Profile
				== core::external_terminal_profile_id
			&& catalog->Catalog.Next == core::agent_session_id{ 2U }
			&& core::canonical_hex(catalog->Catalog.Latest->Binding.BaseOid).view()
				== fixture.BaseOid
			&& core::canonical_hex(catalog->Catalog.Latest->Binding.HeadOid).view()
				== fixture.HeadOneOid
			&& catalog->Catalog.Latest->Binding.LeftEpoch
				== core::epoch_ordinal{ 1U }
			&& catalog->Catalog.Latest->Binding.RightEpoch
				== core::epoch_ordinal{ 1U }
			&& catalog->Statistics.SessionAdmissions == 0U
			&& app::detail::github_application_fixture_access::
					agent_invocation_evidence(*application)
						.AgentProcessLauncherInvocations
				== 0U
			&& app::detail::github_application_fixture_access::
					review_mutation_evidence(*application)
						.Submissions
				== 0U
			&& panel->session_catalog_text().contains("Latest session #1")
			&& panel->session_catalog_text().contains("current")
			&& panel->session_catalog_text().contains("next #2");
		if (!shutdown(*application) || !exact
			|| app::detail::github_application_fixture_access::agent_invocation_evidence(*application).AgentProcessLauncherInvocations != 0U) {
			return EXIT_FAILURE;
		}
		std::cout << "agent-invocation-composition-reopen:pass\n";
		return EXIT_SUCCESS;
	}
	const auto externalIndex = panel->profile_selector()->findData(
		QVariant::fromValue<qulonglong>(core::external_terminal_profile_id.value()));
	if (externalIndex < 0) {
		return fail(*application, "external-profile");
	}
	panel->profile_selector()->setCurrentIndex(externalIndex);

	if (course != "gesture-cut") {
		auto* const files = window.files_drawer()->contents_view();
		const auto  first = files->model()->index(0, 0);
		files->selectionModel()->setCurrentIndex(
			first,
			QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
		auto selectedDiff = wait_terms{ };
		if (!wait_until_reporting(
				selectedDiff,
				[&window, panel](wait_terms& aTerms) {
					return aTerms.require(
							   "comparison-shown",
							   window.comparison_surface()->current_result()
								   != nullptr)
						&& aTerms.require(
							"start-enabled", panel->start_action()->isEnabled());
				},
				extended_agent_budget)) {
			return fail(*application, "real-selected-diff", selectedDiff.render());
		}
		auto* const surface = window.comparison_surface();
		if (!surface->navigate_change(core::change_navigation_direction::next,
									  core::change_navigation_policy::stop)) {
			return fail(*application, "semantic-selection-action");
		}
		auto semantic = wait_terms{ };
		if (!wait_until_reporting(semantic, [surface](wait_terms& aTerms) {
				return aTerms.require(
					"selection-present", surface->selection().has_value());
			})) {
			return fail(*application, "semantic-selection", semantic.render());
		}
		// The ledger can publish the selected file's receipt after the diff.
		auto receiptReady = wait_terms{ };
		if (!wait_until_reporting(receiptReady, [&window](wait_terms& aTerms) {
				return aTerms.require("read-enabled", window.read_action()->isEnabled());
			})) {
			return fail(*application, "receipt-action", receiptReady.render());
		}
		// Reinvocation must retain the receipt persisted by the killed run.
		// Triggering this toggle again would undo that receipt.
		if (course != "crash-reinvoke") {
			window.read_action()->trigger();
		}
		auto receipt = wait_terms{ };
		if (!wait_until_reporting(receipt, [&window](wait_terms& aTerms) {
				return aTerms.require(
					"read-checked", window.read_action()->isChecked());
			})) {
			return fail(*application, "receipt-projection", receipt.render());
		}
		if (course == "positive" || course == "positive-seed") {
			const auto  defectThread      = std::string{ "review-thread:PRRT_fixture_1" };
			auto* const conversationView  = window.conversation_view();
			auto* const conversationModel = window.conversation_model();
			auto        defectThreadTerms = wait_terms{ };
			if (
				conversationView == nullptr || conversationModel == nullptr
				|| !wait_until_reporting(
					defectThreadTerms,
					[conversationModel, &defectThread](wait_terms& aTerms) {
						return aTerms.require(
							"thread-index-valid",
							conversationModel->index_for_id(defectThread)
								.isValid());
					})) {
				return fail(
					*application, "defect-thread", defectThreadTerms.render());
			}
			conversationView->setCurrentIndex(
				conversationModel->index_for_id(defectThread));
			if (!window.classify_defect_action()->isEnabled()) {
				return fail(*application, "defect-action");
			}
			window.classify_defect_action()->trigger();
			auto defectPersisted = wait_terms{ };
			if (!wait_until_reporting(defectPersisted, [&window](wait_terms& aTerms) {
					aTerms.note(
						"defects", static_cast<std::uint64_t>(window.defect_count()));
					return aTerms.require(
						"defect-count-is-one", window.defect_count() == 1U);
				})) {
				return fail(
					*application, "defect-persistence", defectPersisted.render());
			}
			if (!app::detail::github_application_fixture_access::
					seed_agent_private_context_canary(
						*application,
						selectedNote,
						unselectedNoteCanary)) {
				return fail(*application, "private-canary-seed");
			}
			auto* const editor = window.review_editor();
			if (editor == nullptr || !editor->shown_draft().has_value()) {
				return fail(*application, "draft-canary-ready");
			}
			editor->body_editor()->setPlainText(
				QString::fromUtf8(
					selectedDraft.data(),
					static_cast<qsizetype>(selectedDraft.size())));
			// [[BPR-1211]]. Choices are offered again when the draft host
			// accepts the typed draft, which clears a selection made before it;
			// the course selects once that acceptance has landed.
			auto draftAccepted = wait_terms{ };
			if (!wait_until_reporting(draftAccepted, [&](wait_terms& aTerms) {
					const auto context = app::detail::github_application_fixture_access::agent_invocation_context(*application);
					return aTerms.require("draft-accepted", context.has_value() && context->CurrentDraft.has_value() && context->CurrentDraft->Draft.Body == selectedDraft);
				})) {
				return fail(*application, "draft-accepted", draftAccepted.render());
			}
			auto privateOfferings = wait_terms{ };
			if (!wait_until_reporting(privateOfferings, [panel](wait_terms& aTerms) {
					aTerms.note(
						"notes",
						static_cast<std::uint64_t>(panel->note_selector()->count()));
					return aTerms.require(
							   "notes-is-two", panel->note_selector()->count() == 2)
						&& aTerms.require(
							"draft-enabled", panel->draft_selector()->isEnabled());
				})) {
				return fail(
					*application,
					"private-selection-offerings",
					privateOfferings.render());
			}
			auto selectedNoteFound = false;
			for (auto row = 0; row < panel->note_selector()->count(); ++row) {
				auto* const item = panel->note_selector()->item(row);
				if (item->data(Qt::UserRole).toULongLong() == 246U) {
					item->setCheckState(Qt::Checked);
					selectedNoteFound = true;
				}
			}
			panel->draft_selector()->setChecked(true);
			expectedContext
				= app::detail::github_application_fixture_access::
					agent_invocation_context(*application);
			if (
				!expectedContext.has_value()
				|| expectedContext->Files.size() != 1U
				|| expectedContext->Private.LocalComments.size() != 2U
				|| !selectedNoteFound
				|| !expectedContext->CurrentDraft.has_value()
				|| expectedContext->CurrentDraft->Draft.Body != selectedDraft
				|| !expectedContext->Private.LastReviewedHead.has_value()
				|| expectedContext->Private.Defects.size() != 1U
				|| !expectedContext->Selection.has_value()
				|| expectedContext->Selection->Segments.empty()
				|| expectedContext->Selection->Groups.empty()) {
				return fail(*application, "independent-context-evidence");
			}

			// [[BPR-1245]]. RFC-BPR-0023 (BPR-0587): the launch panel's
			// mutable note and draft fields are refused with directions to
			// Private history, and nothing starts.
			panel->start_button()->click();
			auto refused = wait_terms{ };
			if (!wait_until_reporting(refused, [panel, &application](wait_terms& aTerms) {
					aTerms.note_identifier("status", panel->status_text().toStdString());
					return aTerms.require("directed-to-private-history", panel->status_text().contains(QStringLiteral("Choose immutable revisions or findings in Private history")))
						&& aTerms.require("nothing-started", app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Statistics.ProcessStarts == 0U);
				})) {
				return fail(*application, "mutable-context-refused", refused.render());
			}
			for (auto row = 0; row < panel->note_selector()->count(); ++row) {
				panel->note_selector()->item(row)->setCheckState(Qt::Unchecked);
			}
			panel->draft_selector()->setChecked(false);

			// The accepted flow: one reviewer revision in Private history,
			// selected as the only source, and a question asked about it.
			auto* const privatePanel = window.private_review();
			auto* const notesPages   = window.findChild<QTabWidget*>(QStringLiteral("privateConversationTabs"));
			auto* const privatePages = privatePanel == nullptr ? nullptr : privatePanel->findChild<QTabWidget*>(QStringLiteral("privateReviewPages"));
			auto* const composer     = privatePanel == nullptr ? nullptr : privatePanel->findChild<QPlainTextEdit*>(QStringLiteral("privateReviewerText"));
			auto* const turns        = privatePanel == nullptr ? nullptr : privatePanel->findChild<QListView*>(QStringLiteral("privateTurnList"));
			auto* const profiles     = privatePanel == nullptr ? nullptr : privatePanel->findChild<QComboBox*>(QStringLiteral("privateAgentProfile"));
			const auto  press        = [privatePanel](const char* aName) {
				auto* const button = privatePanel->findChild<QPushButton*>(QString::fromLatin1(aName));
				if (button == nullptr || !button->isEnabled()) {
					return false;
				}
				button->click();
				return true;
			};
			if (notesPages == nullptr || privatePages == nullptr || composer == nullptr || turns == nullptr || profiles == nullptr) {
				return fail(*application, "private-history-controls");
			}
			window.tray_tabs()->setCurrentIndex(2);
			for (auto page = 0; page < notesPages->count(); ++page) {
				if (notesPages->widget(page)->isAncestorOf(privatePanel)) {
					notesPages->setCurrentIndex(page);
				}
			}
			privatePages->setCurrentIndex(2);
			composer->setPlainText(QString::fromUtf8(selectedSource.data(), static_cast<qsizetype>(selectedSource.size())));
			auto ready = wait_terms{ };
			if (!wait_until_reporting(ready, [privatePanel](wait_terms& aTerms) {
					return aTerms.require("private-history-ready", privatePanel->isEnabled());
				})
				|| !press("privateCreatePr")) {
				return fail(*application, "private-history-ready", ready.render());
			}
			auto created = wait_terms{ };
			if (!wait_until_reporting(created, [privatePanel, selectedSource](wait_terms& aTerms) {
					const auto& rows = privatePanel->turn_model()->rows();
					// [[BPR-1527]]. A migrated canary note is also one row. Await
					// the exact newly committed reviewer turn before choosing it.
					return aTerms.require("reviewer-turn", rows.size() == 1U && privatePanel->isEnabled() && rows.front().Revision.Body == selectedSource && std::holds_alternative<core::private_reviewer_actor>(rows.front().Revision.Actor));
				})) {
				return fail(*application, "private-reviewer-turn", created.render());
			}
			turns->setCurrentIndex(privatePanel->turn_model()->index(0));
			if (!press("privateSelectSource") || privatePanel->selected_sources().size() != 1U) {
				return fail(*application, "private-source-selection");
			}
			profiles->setCurrentIndex(profiles->findData(QVariant::fromValue<qulonglong>(core::external_terminal_profile_id.value())));
			composer->setPlainText(QString::fromUtf8(privateQuestion.data(), static_cast<qsizetype>(privateQuestion.size())));
			expectedRun = private_run_expectation{
				.Question = std::string{ privateQuestion },
				.Source   = privatePanel->selected_sources().front(),
				.Body     = std::string{ selectedSource },
			};
			expectedContext = app::detail::github_application_fixture_access::agent_invocation_context(*application);
			if (!expectedContext.has_value() || !press("privateAskAgent")) {
				return fail(*application, "private-ask-agent");
			}
		}
	}

	if (workspaceDiagnostic) {
		if (!diagnosticGit.has_value()) {
			return fail(*application, "workspace-diagnostic-git");
		}
		window.adopt_dif(core::resolve_dif(
			{ .Visibility = core::dif_visibility::shown,
			  .Motion     = core::motion_mode::full },
			core::motion_observation::full));
		if (window.conversations_drawer()->state()
			!= core::workbench_drawer_state::expanded) {
			window.conversations_drawer_toggle_action()->trigger();
		}
		if (!window.ai_tools_action()->isChecked()) {
			window.ai_tools_action()->trigger();
		}
		QApplication::processEvents();
		workspaceFailureDif = window.dif();
		// [[BPR-1245]]. The corner Dif is one status row, 28 pixels
		// (8790cdc7b); the 40-pixel corner was rejected.
		if (workspaceFailureDif == nullptr || !window.dif_corner_slot()->isVisible()
			|| workspaceFailureDif->parentWidget() != &window || workspaceFailureDif->size() != QSize{ 28, 28 }) {
			return fail(*application, "workspace-diagnostic-dif");
		}
		auto marker = std::ofstream{
			diagnosticGit->parent_path() / workspace_failure_marker,
			std::ios::binary | std::ios::trunc,
		};
		marker << "fail the agent workspace pack only\n";
		if (!marker) {
			return fail(*application, "workspace-diagnostic-marker");
		}
	}
	if (crashMaterializing) {
		auto marker = std::ofstream{ diagnosticGit->parent_path() / ".bpr-pause-workspace" };
		marker << (course == "crash-materializing-init" ? "init" : "checkout-index");
		marker.close();
		if (!marker) {
			return fail(*application, "materialization-marker");
		}
	}
	// [[BPR-1245]]. The positive courses asked from Private history above.
	if (!expectedRun.has_value()) {
		panel->start_button()->click();
	}
	if (crashMaterializing) {
		auto checkpoint = wait_terms{ };
		if (!wait_until_reporting(checkpoint, [&dataRoot](wait_terms& aTerms) {
				return aTerms.require("materializing-git-paused",
									  std::filesystem::exists(dataRoot / "workspace-parent"));
			})) {
			return fail(*application, "materializing-git", checkpoint.render());
		}
		const auto fixture    = app::detail::github_application_fixture_access::evidence(*application);
		const auto invocation = app::detail::github_application_fixture_access::agent_invocation_evidence(*application);
		if (invocation.Statistics.SessionAdmissions != 1U || invocation.Statistics.ProcessStarts != 0U) {
			return fail(*application, "materializing-session");
		}
		for (const auto& [name, value] : std::array{
				 std::pair{ "base-oid", fixture.BaseOid }, std::pair{ "head-oid", fixture.HeadOneOid },
				 std::pair{ "kill-ready", std::string{ course } } }) {
			auto file = std::ofstream{ dataRoot / name };
			file << value;
			file.close();
			if (!file) {
				return fail(*application, "materializing-checkpoint");
			}
		}
		if (course == "cancel-materializing-checkout") {
			panel->cancel_action()->trigger();
			auto terminal = wait_terms{ };
			if (!wait_until_reporting(terminal, [&application, panel](wait_terms& aTerms) {
					const auto current = app::detail::github_application_fixture_access::agent_invocation_evidence(*application);
					return aTerms.require("cancelled", panel->status_text() == "Finished: cancelled")
						&& aTerms.require("quiescent", current.Quiescent)
						&& aTerms.require("no-agent-start", current.Statistics.ProcessStarts == 0U);
				})) {
				return fail(*application, "materialization-cancellation", terminal.render());
			}
			if (!shutdown(*application) || application->status().AgentWorkspaceCleanupFailed) {
				return EXIT_FAILURE;
			}
			std::cout << "agent-materialization-cancel:pass\n";
			return EXIT_SUCCESS;
		}
		for (;;) {
			QThread::msleep(100);
		}
	}
	if (course == "crash-running") {
		auto running = wait_terms{ };
		// [[BPR-1869]]. The canary reports its identities first, then the
		// descendant's working directory and HEAD; `origin` follows HEAD, so
		// once it is shown every line read below is whole. The review context
		// it echoes afterwards is not waited for.
		if (!wait_until_reporting(running, [panel](wait_terms& aTerms) {
				const auto output = panel->output_text().toStdString();
				aTerms.note("output-bytes", static_cast<std::uint64_t>(output.size()));
				aTerms.note("descendant-id-seen", output.find("descendant-id\t") != std::string::npos);
				aTerms.note("process-id-seen", output.find("process-id\t") != std::string::npos);
				aTerms.note_name("status", panel->status_text().toStdString());
				return aTerms.require("agent-and-descendant-running",
									  output.find("process-id\t") != std::string::npos
										  && output.find("descendant-id\t") != std::string::npos)
					&& aTerms.require("workspace-reported", output.find("\norigin\t") != std::string::npos);
			})) {
			return fail(*application, "crash-running", running.render());
		}
		const auto output   = panel->output_text().toStdString();
		const auto evidence = app::detail::github_application_fixture_access::
			agent_invocation_evidence(*application);
		const auto fixture    = app::detail::github_application_fixture_access::evidence(*application);
		const auto cwd        = line_value(output, "cwd\t");
		const auto agent      = line_value(output, "process-id\t");
		const auto descendant = line_value(output, "descendant-id\t");
		const auto supervisor = line_value(output, "supervisor-id\t");
		const auto marker     = line_value(output, "descendant-marker\t");
		if (!cwd || !agent || !descendant || !supervisor || !marker
			|| !exact_agent_process_launcher_path(evidence, panel->statistics().StartIntents == 1U)
			|| evidence.Statistics.SessionAdmissions != 1U
			|| evidence.Statistics.ProcessStarts != 1U
			|| output.find("head\t" + fixture.HeadOneOid) == std::string::npos
			|| !std::filesystem::exists(*cwd)) {
			return fail(*application, "crash-identity");
		}
		for (const auto& [name, value] : std::array{
				 std::pair{ "agent.pid", *agent }, std::pair{ "descendant.pid", *descendant },
				 std::pair{ "supervisor.pid", *supervisor },
				 std::pair{ "heartbeat-path", *marker }, std::pair{ "workspace-path", *cwd },
				 std::pair{ "workspace-parent", evidence.WorkspaceRoot.string() },
				 std::pair{ "base-oid", fixture.BaseOid }, std::pair{ "head-oid", fixture.HeadOneOid } }) {
			auto file = std::ofstream{ dataRoot / name };
			file << value;
			file.close();
			if (!file) {
				return fail(*application, "crash-checkpoint-write");
			}
		}
		{
			auto file = std::ofstream{ dataRoot / "kill-ready" };
			file << "crash-running";
			file.close();
			if (!file) {
				return fail(*application, "crash-ready-write");
			}
		}
		// The runner force-kills this process; no application destructor or
		// shutdown timer can contribute recovery evidence.
		for (;;) {
			QThread::msleep(100);
		}
	}
	if (course == "gesture-cut") {
		QThread::msleep(100);
		QApplication::processEvents();
		const auto evidence = app::detail::github_application_fixture_access::
			agent_invocation_evidence(*application);
		const auto passed = evidence.HostComposed
			&& panel->statistics().StartIntents == 1U
			&& evidence.Statistics.CoreDecisions == 0U
			&& evidence.Statistics.WorkspaceStarts == 0U
			&& evidence.Statistics.ProcessStarts == 0U;
		if (!shutdown(*application) || !passed) {
			return EXIT_FAILURE;
		}
		std::cout << "agent-invocation-gesture-cut:pass\n";
		return EXIT_SUCCESS;
	}
	if (workspaceDiagnostic) {
		auto terminal = wait_terms{ };
		if (!wait_until_reporting(
				terminal,
				[&application, panel](wait_terms& aTerms) {
					const auto evidence = app::detail::github_application_fixture_access::
						agent_invocation_evidence(*application);
					aTerms.note_identifier(
						"status", panel->status_text().toStdString());
					aTerms.note(
						"output-bytes",
						static_cast<std::uint64_t>(panel->output_text().size()));
					aTerms.note(
						"process-starts",
						static_cast<std::uint64_t>(
							evidence.Statistics.ProcessStarts));
					aTerms.note("quiescent", evidence.Quiescent);
					return aTerms.require(
							   "status-is-workspace-unavailable",
							   panel->status_text()
								   == QStringLiteral(
									   "Finished: workspace_unavailable"))
						&& aTerms.require(
							"diagnostic-is-exact",
							panel->output_text().toStdString()
								== redacted_git_diagnostic)
						&& aTerms.require(
							"workspace-starts-is-one",
							evidence.Statistics.WorkspaceStarts == 1U)
						&& aTerms.require(
							"process-starts-is-zero",
							evidence.Statistics.ProcessStarts == 0U)
						&& aTerms.require("host-is-quiescent", evidence.Quiescent);
				},
				extended_agent_budget)) {
			return fail(
				*application, "workspace-diagnostic-terminal", terminal.render());
		}
		const auto evidence = app::detail::github_application_fixture_access::
			agent_invocation_evidence(*application);
		const auto exact = evidence.Statistics.CoreDecisions == 1U
			&& evidence.Statistics.WorkspaceStarts == 1U
			&& evidence.Statistics.ProcessStarts == 0U
			&& evidence.Statistics.WorkspaceCleanups == 0U
			&& evidence.Quiescent && workspaceFailureDif != nullptr
			&& workspaceFailureDif->current_frame().Clip
				== qt::dif_index(qt::dif_clip_id::blocked);
		if (!shutdown(*application) || !exact) {
			return EXIT_FAILURE;
		}
		std::cout << "agent-invocation-workspace-diagnostic:pass\n";
		return EXIT_SUCCESS;
	}
	if (course == "cleanup-retry") {
		auto retryRunning = wait_terms{ };
		if (!wait_until_reporting(
				retryRunning,
				[panel](wait_terms& aTerms) {
					aTerms.note_identifier("status", panel->status_text().toStdString());
					aTerms.note(
						"output-bytes",
						static_cast<std::uint64_t>(panel->output_text().size()));
					return aTerms.require(
							   "status-is-running",
							   panel->status_text().startsWith(
								   QStringLiteral("Running in")))
						&& aTerms.require(
							"canary-complete-seen",
							panel->output_text().contains(
								QStringLiteral("canary-complete")));
				},
				extended_agent_budget)) {
			return fail(
				*application, "cleanup-retry-running", retryRunning.render());
		}
		const auto output    = panel->output_text().toStdString();
		const auto workspace = line_value(output, "cwd\t");
		const auto evidence  = app::detail::github_application_fixture_access::
			agent_invocation_evidence(*application);
		if (!workspace.has_value() || evidence.WorkspaceRoot.empty()) {
			return fail(*application, "cleanup-retry-workspace");
		}
		const auto workspacePath = std::filesystem::path{ *workspace };
		const auto originalPath  = evidence.WorkspaceRoot.parent_path()
			/ (evidence.WorkspaceRoot.filename().string() + "-retry-original");
		const auto substitutePath = evidence.WorkspaceRoot.parent_path()
			/ (evidence.WorkspaceRoot.filename().string() + "-retry-substitute");
		const auto releasePath = workspacePath / ".bpr-cleanup-retry-release";
		auto       restore     = [&] {
			auto restoreError = std::error_code{ };
			if (std::filesystem::exists(originalPath)) {
				if (std::filesystem::exists(workspacePath)
					&& !std::filesystem::exists(substitutePath)) {
					std::filesystem::rename(
						workspacePath, substitutePath, restoreError);
				}
				if (!restoreError && !std::filesystem::exists(workspacePath)) {
					std::filesystem::rename(
						originalPath, workspacePath, restoreError);
				}
			}
			if (!restoreError && std::filesystem::exists(workspacePath)) {
				auto release = std::ofstream{ releasePath, std::ios::binary };
				release << "release\n";
			}
			return !restoreError;
		};
		const auto restoreThenFail = [&](const std::string_view aReason) {
			static_cast<void>(restore());
			return fail(*application, aReason);
		};

		auto filesystemError = std::error_code{ };
		// On Windows the live canary holds its current directory's handle
		// without delete sharing, so this swap-aside rename is refused until
		// the canary vacates its cwd on entering the release poll; the retry
		// waits for exactly that release while the canary stays alive and
		// paused. POSIX permits the first attempt (BPR-0465).
		for (auto attempt = 0;; ++attempt) {
			std::filesystem::rename(workspacePath, originalPath, filesystemError);
			if (!filesystemError || attempt >= 3000) {
				break;
			}
			QThread::msleep(10);
		}
		if (filesystemError
			|| !std::filesystem::create_directory(workspacePath, filesystemError)) {
			return restoreThenFail("cleanup-retry-substitute");
		}
		std::filesystem::permissions(
			workspacePath,
			std::filesystem::perms::owner_all,
			std::filesystem::perm_options::replace,
			filesystemError);
		if (filesystemError) {
			return restoreThenFail("cleanup-retry-substitute-permissions");
		}
		{
			auto release = std::ofstream{ releasePath, std::ios::binary };
			release << "release\n";
			if (!release) {
				return restoreThenFail("cleanup-retry-release");
			}
		}
		auto firstRefusal = wait_terms{ };
		if (!wait_until_reporting(
				firstRefusal,
				[&application, panel](wait_terms& aTerms) {
					const auto current = app::detail::github_application_fixture_access::
						agent_invocation_evidence(*application);
					aTerms.note_identifier("status", panel->status_text().toStdString());
					aTerms.note(
						"cleanup-failures",
						static_cast<std::uint64_t>(
							current.Statistics.WorkspaceCleanupFailures));
					aTerms.note(
						"cleanups",
						static_cast<std::uint64_t>(
							current.Statistics.WorkspaceCleanups));
					return aTerms.require(
							   "status-is-finished-success",
							   panel->status_text()
								   == QStringLiteral("Finished: success"))
						&& aTerms.require(
							"cleanup-failures-is-one",
							current.Statistics.WorkspaceCleanupFailures == 1U)
						&& aTerms.require(
							"cleanups-is-zero",
							current.Statistics.WorkspaceCleanups == 0U)
						// [[BPR-2534]]. The refused workspace is set
						// aside and the host is free for the next turn.
						&& aTerms.require(
							"one-set-aside",
							current.Statistics.WorkspacesSetAside == 1U)
						&& aTerms.require("quiescent", current.Quiescent);
				},
				extended_agent_budget)) {
			report("cleanup-retry-first-refusal", firstRefusal.render());
			return restoreThenFail("cleanup-retry-first-refusal");
		}
		if (!restore()) {
			return fail(*application, "cleanup-retry-restore");
		}
		application->begin_shutdown();
		// `report` rather than `fail`: shutdown has already begun, so `fail`'s own
		// shutdown wait would be a second one. This used to return EXIT_FAILURE
		// having printed nothing whatsoever (BPR-0381).
		auto retryShutdown = wait_terms{ };
		if (!wait_until_reporting(
				retryShutdown,
				[&application](wait_terms& aTerms) {
					const auto status = application->status();
					aTerms.note("cleanup-failed", status.ShutdownCleanupFailed);
					return aTerms.require(
						"shutdown-complete", status.ShutdownComplete);
				},
				extended_agent_budget)) {
			report("cleanup-retry-shutdown", retryShutdown.render());
			return EXIT_FAILURE;
		}
		const auto finalEvidence = app::detail::github_application_fixture_access::
			agent_invocation_evidence(*application);
		const auto substitutePreserved = std::filesystem::exists(substitutePath)
			&& std::filesystem::exists(
											 substitutePath / ".bpr-cleanup-retry-release");
		const auto passed = finalEvidence.Quiescent
			&& finalEvidence.Statistics.WorkspaceCleanupFailures == 1U
			&& finalEvidence.Statistics.WorkspaceCleanups == 1U
			&& finalEvidence.Statistics.WorkspacesSetAside == 0U
			&& !std::filesystem::exists(workspacePath)
			&& !std::filesystem::exists(evidence.WorkspaceRoot)
			&& substitutePreserved
			&& !application->status().AgentWorkspaceCleanupFailed;
		std::filesystem::remove_all(substitutePath, filesystemError);
		if (!passed) {
			return EXIT_FAILURE;
		}
		std::cout << "agent-invocation-cleanup-retry:pass\n";
		return EXIT_SUCCESS;
	}
	auto descendantMarker = std::optional<std::string>{ };
	if (course == "cancellation" || course == "staleness") {
		auto running = wait_terms{ };
		if (!wait_until_reporting(
				running,
				[panel](wait_terms& aTerms) {
					aTerms.note_identifier("status", panel->status_text().toStdString());
					aTerms.note(
						"output-bytes",
						static_cast<std::uint64_t>(panel->output_text().size()));
					return aTerms.require(
							   "status-is-running",
							   panel->status_text().startsWith(
								   QStringLiteral("Running in")))
						&& aTerms.require(
							"canary-complete-seen",
							panel->output_text().contains(
								QStringLiteral("canary-complete")));
				},
				extended_agent_budget)) {
			return fail(*application, "running-course", running.render());
		}
		if (course == "cancellation") {
			descendantMarker = line_value(
				panel->output_text().toStdString(), "descendant-marker\t");
			if (!descendantMarker.has_value()
				|| !std::filesystem::exists(*descendantMarker)) {
				return fail(*application, "descendant-start");
			}
			panel->cancel_action()->trigger();
		} else {
			// [[BPR-1254]]. Moving the head reopens the review ledger while this
			// run's private store can still read or write the same file. Opening
			// refuses a file that changed while it was validated, so the ledger
			// store and the private store take turns with the file.
			const auto excluded = app::detail::github_application_fixture_access::
				review_ledger_file_exclusive(*application);
			if (excluded != std::optional{ true }) {
				auto exclusion = wait_terms{ };
				exclusion.note("answered", excluded.has_value());
				exclusion.note("waited", excluded.value_or(false));
				return fail(*application, "ledger-file-exclusion", exclusion.render());
			}
			if (!app::detail::github_application_fixture_access::
					reaccept_fixture_revision(*application, true)) {
				return fail(*application, "stale-revision");
			}
		}
		const auto expectedTerminal = course == "cancellation"
			? QStringLiteral("Finished: cancelled")
			: QStringLiteral("Finished: stale_result");
		auto       terminalReached  = wait_terms{ };
		auto       terminalCleaned  = wait_terms{ };
		if (!wait_until_reporting(
				terminalReached,
				[panel, &expectedTerminal](wait_terms& aTerms) {
					aTerms.note_identifier("status", panel->status_text().toStdString());
					return aTerms.require(
						"status-is-expected-terminal",
						panel->status_text() == expectedTerminal);
				},
				extended_agent_budget)
			// BPR-1835: cancellation reports BPR-1827's bounded stopped-run
			// summary. Stale output remains absent, and cleanup is still awaited.
			|| (course == "cancellation"
					? !is_cancellation_diagnostic_log(panel->output_text())
					: !panel->output_text().isEmpty())
			|| !wait_until_reporting(
				terminalCleaned,
				[&application](wait_terms& aTerms) {
					const auto evidence = app::detail::github_application_fixture_access::
						agent_invocation_evidence(*application);
					aTerms.note(
						"cleanups",
						static_cast<std::uint64_t>(
							evidence.Statistics.WorkspaceCleanups));
					return aTerms.require(
							   "cleanups-is-one",
							   evidence.Statistics.WorkspaceCleanups == 1U)
						&& aTerms.require("quiescent", evidence.Quiescent);
				})) {
			const auto failureEvidence = app::detail::github_application_fixture_access::
				agent_invocation_evidence(*application);
			// The third independently shaped dump this file carried, now the same
			// recorder as the others (BPR-0381).
			auto terminal = wait_terms{ };
			terminal.note_identifier(
				"agent-terminal-status", panel->status_text().toStdString());
			terminal.note_identifier(
				"agent-terminal-expected", expectedTerminal.toStdString());
			terminal.note(
				"agent-terminal-output-bytes",
				static_cast<std::uint64_t>(panel->output_text().toUtf8().size()));
			terminal.note(
				"agent-terminal-cleanups",
				static_cast<std::uint64_t>(
					failureEvidence.Statistics.WorkspaceCleanups));
			terminal.note("agent-terminal-quiescent", failureEvidence.Quiescent);
			terminal.note("agent-terminal-output-accepted", course == "cancellation" ? is_cancellation_diagnostic_log(panel->output_text()) : panel->output_text().isEmpty());
			terminal.note_identifier("reached", terminalReached.failing_term());
			terminal.note_identifier("cleaned", terminalCleaned.failing_term());
			return fail(
				*application, "typed-terminal-cleanup", terminal.render());
		}
		if (course == "staleness") {
			// [[BPR-1254]]. The moved head's review ledger answered its opening as
			// available, so the session catalog read for the new head refused
			// nothing and the panel still shows the stale terminal.
			auto reopened = wait_terms{ };
			if (!wait_until_reporting(
					reopened,
					[&application, panel, &expectedTerminal](wait_terms& aTerms) {
						const auto available = app::detail::github_application_fixture_access::
							review_ledger_available(*application);
						aTerms.note("ledger-answered", available.has_value());
						aTerms.note_identifier("status", panel->status_text().toStdString());
						return aTerms.require(
								   "ledger-settled",
								   app::detail::github_application_fixture_access::
									   review_ledger_settled(*application))
							&& aTerms.require(
								"ledger-available", available == std::optional{ true })
							&& aTerms.require(
								"status-is-expected-terminal",
								panel->status_text() == expectedTerminal);
					})) {
				return fail(*application, "ledger-reopened", reopened.render());
			}
		}
		if (course == "cancellation") {
			if (!descendantMarker.has_value()) {
				return fail(*application, "descendant-marker");
			}
			const auto stoppedSize = std::filesystem::file_size(*descendantMarker);
			QThread::msleep(250);
			if (std::filesystem::file_size(*descendantMarker) != stoppedSize) {
				return fail(*application, "descendant-stop");
			}
			std::error_code removeError;
			static_cast<void>(
				std::filesystem::remove(*descendantMarker, removeError));
		}
		if (!shutdown(*application)) {
			return EXIT_FAILURE;
		}
		std::cout << "agent-invocation-" << course << ":pass\n";
		return EXIT_SUCCESS;
	}

	auto finished = wait_terms{ };
	if (!wait_until_reporting(
			finished,
			[panel](wait_terms& aTerms) {
				aTerms.note_identifier("status", panel->status_text().toStdString());
				return aTerms.require(
					"status-is-finished",
					panel->status_text().startsWith(QStringLiteral("Finished:")));
			},
			extended_agent_budget)
		|| panel->status_text() != "Finished: success") {
		const auto failureEvidence = app::detail::github_application_fixture_access::
			agent_invocation_evidence(*application);
		// Was a hand-rolled dump that ended with the panel's whole output text.
		// That text is agent output and `evidence.WorkspaceRoot` is a filesystem
		// path carrying a local username -- BPR-0344's own evidence contains one --
		// so both are replaced by bounded facts. The status text is an identifier,
		// so it goes through the channel that bounds and sanitizes it (BPR-0381).
		auto success = wait_terms{ };
		success.note_identifier("agent-status", panel->status_text().toStdString());
		// [[BPR-1527]]. The launch panel can still hold an earlier deliberate
		// refusal when the later Private history operation has not dispatched.
		// Record that operation's own bounded status and selection as well.
		const auto* const privatePanel  = window.private_review();
		const auto* const privateStatus = privatePanel->findChild<QLabel*>(QStringLiteral("privateReviewStatus"));
		success.note_identifier("private-status", privateStatus != nullptr ? privateStatus->text().toStdString() : "absent");
		success.note("private-enabled", privatePanel->isEnabled());
		success.note("private-sources", static_cast<std::uint64_t>(privatePanel->selected_sources().size()));
		success.note("start-intents", static_cast<std::uint64_t>(panel->statistics().StartIntents));
		success.note(
			"core",
			static_cast<std::uint64_t>(failureEvidence.Statistics.CoreDecisions));
		success.note(
			"workspace",
			static_cast<std::uint64_t>(failureEvidence.Statistics.WorkspaceStarts));
		success.note(
			"process",
			static_cast<std::uint64_t>(failureEvidence.Statistics.ProcessStarts));
		success.note(
			"cleanup",
			static_cast<std::uint64_t>(
				failureEvidence.Statistics.WorkspaceCleanups));
		success.note(
			"output-bytes",
			static_cast<std::uint64_t>(panel->output_text().size()));
		success.note_identifier("reached", finished.failing_term());
		return fail(*application, "typed-success", success.render());
	}
	auto cleaned = wait_terms{ };
	if (!wait_until_reporting(cleaned, [&application](wait_terms& aTerms) {
			const auto current = app::detail::github_application_fixture_access::
				agent_invocation_evidence(*application);
			aTerms.note(
				"cleanups",
				static_cast<std::uint64_t>(current.Statistics.WorkspaceCleanups));
			return aTerms.require(
				"cleanups-is-one", current.Statistics.WorkspaceCleanups == 1U);
		})) {
		return fail(*application, "workspace-cleanup", cleaned.render());
	}
	const auto evidence = app::detail::github_application_fixture_access::
		agent_invocation_evidence(*application);
	const auto output  = panel->output_text().toStdString();
	const auto cwd     = line_value(output, "cwd\t");
	const auto fixture = app::detail::github_application_fixture_access::evidence(
		*application);
	if (course == "crash-reinvoke") {
		const auto catalog = app::detail::github_application_fixture_access::agent_session_catalog(*application);
		const auto passed  = exact_agent_process_launcher_path(evidence, panel->statistics().StartIntents == 1U)
			&& evidence.Quiescent && evidence.Statistics.SessionAdmissions == 1U
			&& evidence.Statistics.ProcessStarts == 1U && evidence.Statistics.WorkspaceCleanups == 1U
			&& cwd.has_value() && !std::filesystem::exists(*cwd)
			&& catalog.has_value() && catalog->Catalog.Latest.has_value()
			&& catalog->Catalog.Latest->Id == core::agent_session_id{ 2U }
			&& catalog->Catalog.Next == core::agent_session_id{ 3U }
			&& core::canonical_hex(catalog->Catalog.Latest->Binding.HeadOid).view() == fixture.HeadOneOid
			&& output.find("head\t" + fixture.HeadOneOid) != std::string::npos
			&& app::detail::github_application_fixture_access::review_mutation_evidence(*application).Submissions == 0U;
		const auto stopped = shutdown(*application);
		if (!passed || !stopped || std::filesystem::exists(evidence.WorkspaceRoot)
			|| application->status().AgentWorkspaceCleanupFailed) {
			auto terms = wait_terms{ };
			terms.note("path-exact", exact_agent_process_launcher_path(evidence, panel->statistics().StartIntents == 1U));
			terms.note("quiescent", evidence.Quiescent);
			terms.note("admissions", evidence.Statistics.SessionAdmissions);
			terms.note("processes", evidence.Statistics.ProcessStarts);
			terms.note("cleanups", evidence.Statistics.WorkspaceCleanups);
			terms.note("cwd-present", cwd.has_value());
			terms.note("cwd-removed", cwd.has_value() && !std::filesystem::exists(*cwd));
			terms.note("latest", catalog && catalog->Catalog.Latest ? catalog->Catalog.Latest->Id.value() : 0U);
			terms.note("next", catalog && catalog->Catalog.Next ? catalog->Catalog.Next->value() : 0U);
			terms.note("head-output", output.find("head\t" + fixture.HeadOneOid) != std::string::npos);
			terms.note("shutdown", stopped);
			terms.note("root-removed", !std::filesystem::exists(evidence.WorkspaceRoot));
			report("crash-reinvoke", terms.render());
			return EXIT_FAILURE;
		}
		std::cout << "agent-invocation-crash-reinvoke:pass\n";
		return EXIT_SUCCESS;
	}
	const auto                 stdinHex     = line_value(output, "stdin-hex\t");
	const auto                 decodedInput = stdinHex.has_value()
		? decode_hex(*stdinHex)
		: std::optional<std::string>{ };
	constexpr std::string_view contextHeader
		= "BPR-CONTEXT/2 EXTERNAL-TERMINAL\n";
	auto actualFields = std::optional<context_fields>{ };
	if (decodedInput.has_value() && decodedInput->starts_with(contextHeader)) {
		actualFields = parse_context_fields(
			std::string_view{ *decodedInput }.substr(contextHeader.size()));
	}
	auto expectedFields = expectedContext.has_value() && expectedRun.has_value()
		? std::optional{ expected_context_fields(*expectedContext, *expectedRun) }
		: std::optional<context_fields>{ };
	// The run identity and its selection digest are allocated at admission;
	// the course requires them present and takes their values as sent.
	if (expectedFields.has_value() && actualFields.has_value()) {
		for (const auto* const name : { "private.run", "private.selection_digest" }) {
			if (const auto found = actualFields->find(name); found != actualFields->end()) {
				expectedFields->emplace(name, found->second);
			}
		}
	}
	// [[BPR-1752]], RFC-BPR-0092. The review brief, checked for what it
	// must say about this fixture pull request and its workspace, then taken
	// as sent for the exact comparison of every other field.
	auto briefSays = false;
	if (expectedFields.has_value() && actualFields.has_value()) {
		const auto field = [&actualFields](const std::string& aName) {
			const auto found = actualFields->find(aName);
			return found == actualFields->end() ? std::string{ "<absent>" } : found->second;
		};
		briefSays = field("brief.title") == "Keep review snapshots deterministic" && field("brief.base_branch") == "main"
			&& field("brief.workspace") == "private_copy" && field("brief.diff") == "git diff " + std::string{ fixture.BaseOid } + "..." + std::string{ fixture.HeadOneOid }
			&& field("brief.description.cut_bytes") == "0" && field("brief.file.count") != "0" && field("brief.skill.source") == "built_in"
			// [[BPR-2140]]. The skill's text rides the system prompt where the
			// agent takes one, and the brief says so; otherwise the brief has it.
			// [[BPR-2298]] made the shipped skill version 6.
			&& field("brief.skill.version") == "8"
			&& (field("brief.skill.text").find("name: bpr-pr-review") != std::string::npos || (field("brief.skill.text") == "<absent>" && field("brief.skill.location") == "system_prompt"))
			// [[BPR-2059]]. The shipped suggested-comment format rides the brief.
			&& field("brief.comment_format.source") == "shipped" && field("brief.comment_format.version") == "suggested-comment-v4"
			&& field("brief.comment_format.text").find("the problem in one sentence, what goes wrong because of it, then the fix.") != std::string::npos
			// [[BPR-1753]], owner decision (b): the first turn about this
			// pull request carries no earlier one.
			&& field("brief.conversation.count") == "0" && field("brief.conversation.omitted") == "0"
			// [[BPR-2264]]. An Agent tab question carries the Writing style:
			// this agent takes no system prompt, so it is the last field.
			// [[BPR-2270]]: Comment labels comes first in it, since an Agent
			// tab answer may hold comments for the reviewer to post.
			// [[BPR-2222]]: the Agent tab contract leads, before Comment labels.
			&& field("writing_style").starts_with("BetterPullReview's Agent tab (the Agent tab contract).")
			&& field("writing_style").find("Comment labels (the /bpr:comment-labels Feature).") != std::string::npos
			&& field("writing_style").find("`suggestion`: an improvement to code that works") != std::string::npos
			&& field("writing_style").find("Writing style (the /bpr:writing-style Feature).") > field("writing_style").find("`typo`") && field("writing_style").find("Put the point first") != std::string::npos;
		for (const auto& [name, value] : *actualFields) {
			if (name.starts_with("brief.") || name == "writing_style") {
				expectedFields->emplace(name, value);
			}
		}
	}
	// [[BPR-0826]]. Since BPR-0705 each window session owns an application
	// session distinct from the profile runtime's ("Profile and window
	// ownership", docs/architecture/system-architecture.md). The expected session
	// is the one the composition gave the window this course invoked from, which
	// has to be the only live window, not the one-window constant assumed here
	// before.
	const auto liveWindows    = application->windows();
	const auto invokingWindow = liveWindows.size() == 1U
		&& application->window(liveWindows.front()) == &window;
	const auto composedSession     = invokingWindow
		? app::detail::github_application_fixture_access::window_application_session(
			  *application, liveWindows.front())
		: std::optional<core::application_session_id>{ };
	const auto acceptedAuthorities = expectedContext.has_value()
		&& composedSession.has_value()
		&& expectedContext->ApplicationSession == *composedSession
		&& expectedContext->NextSession == core::agent_session_id{ 1U }
		&& expectedContext->Authority.Host == core::git_host_id{ 1U }
		&& expectedContext->Authority.Repository == core::repository_id{ 2001U }
		&& expectedContext->Authority.PullRequest == core::pull_request_id{ 3001U }
		&& expectedContext->Binding.Host == expectedContext->Authority.Host
		&& expectedContext->Binding.Repository
			== expectedContext->Authority.Repository
		&& expectedContext->Binding.PullRequest
			== expectedContext->Authority.PullRequest
		&& core::canonical_hex(expectedContext->Binding.BaseOid).view()
			== fixture.BaseOid
		&& core::canonical_hex(expectedContext->Binding.HeadOid).view()
			== fixture.HeadOneOid
		&& expectedContext->Binding.LeftEpoch == core::epoch_ordinal{ 1U }
		&& expectedContext->Binding.RightEpoch == core::epoch_ordinal{ 1U }
		&& expectedContext->PullRequestUrl
			== "https://github.com/octo-org/review-repository/pull/17";
	const auto containsForbiddenContext = actualFields.has_value()
		&& contains_forbidden_context(*actualFields);
	const auto relativeWorkspace = cwd ? std::filesystem::path{ *cwd }.lexically_relative(dataRoot) : std::filesystem::path{ };
	const auto outsideCache      = !relativeWorkspace.empty() && *relativeWorkspace.begin() == "..";
	const auto exact             = exact_agent_process_launcher_path(
									   evidence, panel->statistics().StartIntents == 1U)
		&& evidence.Quiescent
		&& evidence.Statistics.CoreDecisions == 1U
		&& evidence.Statistics.WorkspaceStarts == 1U
		&& evidence.Statistics.ProcessStarts == 1U
		&& evidence.Statistics.WorkspaceCleanups == 1U
		&& cwd.has_value() && !std::filesystem::exists(*cwd)
		&& !evidence.WorkspaceRoot.empty()
#if defined(Q_OS_UNIX) || defined(Q_OS_WIN)
		&& !std::filesystem::exists(evidence.WorkspaceRoot)
#else
		&& std::filesystem::exists(evidence.WorkspaceRoot)
#endif
		&& outsideCache
		&& output.find("head\t" + fixture.HeadOneOid) != std::string::npos
		&& output.find("origin\tabsent") != std::string::npos
		&& output.find("alternates\tabsent") != std::string::npos
		&& output.find("http-alternates\tabsent") != std::string::npos
		&& output.find("hooks\tabsent") != std::string::npos
		&& output.find("worktrees\tabsent") != std::string::npos
		&& acceptedAuthorities && actualFields.has_value()
		&& expectedFields.has_value() && *actualFields == *expectedFields
		&& actualFields->at("schema") == "3" && briefSays
		&& actualFields->at("file.count") == "1"
		&& actualFields->at("file.0.read") == "2"
		&& actualFields->at("file.0.changed_since_review") == "0"
		&& actualFields->at("last_reviewed_head.present") == "1"
		&& actualFields->at("defect.count") == "1"
		&& actualFields->at("selection.present") == "1"
		&& actualFields->at("selection.mapping_confidence") == "0"
		&& actualFields->at("selection.source_text.present") == "0"
		&& actualFields->at("note.count") == "0"
		&& actualFields->at("draft.count") == "0"
		&& actualFields->contains("private.run")
		&& actualFields->contains("private.selection_digest")
		&& actualFields->at("private.0.body") == selectedSource
		&& actualFields->at("chat_message") == privateQuestion
		&& !containsForbiddenContext
		&& decodedInput->find(unselectedNoteCanary) == std::string::npos
		&& decodedInput->find(selectedNote) == std::string::npos
		&& decodedInput->find(selectedDraft) == std::string::npos
		&& output.find("GITHUB_TOKEN") == std::string::npos
		&& output.find("BPR_CREDENTIAL_CANARY_0250") == std::string::npos;
	if (!exact) {
		std::cerr << "agent-exact-context-output:\n"
				  << output << "\nagent-exact-context-evidence:"
				  << evidence.AgentProcessLauncherComposed << ':'
				  << evidence.AgentProcessLauncherInvocations << ':'
				  << panel->statistics().StartIntents << ':'
				  << evidence.Quiescent << ':'
				  << evidence.Statistics.CoreDecisions << ':'
				  << evidence.Statistics.WorkspaceStarts << ':'
				  << evidence.Statistics.ProcessStarts << ':'
				  << evidence.Statistics.WorkspaceCleanups << ':'
				  << (actualFields.has_value() ? actualFields->size() : 0U) << ':'
				  << (expectedFields.has_value() ? expectedFields->size() : 0U)
				  << "\nagent-exact-context-session:"
				  << (expectedContext.has_value()
						  ? expectedContext->ApplicationSession.value()
						  : 0U)
				  << ':'
				  << (composedSession.has_value() ? composedSession->value() : 0U)
				  << ':' << liveWindows.size() << ':' << invokingWindow
				  << "\nagent-exact-context-terms: launcher="
				  << exact_agent_process_launcher_path(evidence, panel->statistics().StartIntents == 1U)
				  << " cwd_set=" << cwd.has_value()
				  << " cwd_gone=" << (cwd.has_value() && !std::filesystem::exists(*cwd))
				  << " root_set=" << !evidence.WorkspaceRoot.empty()
				  << " root_exists=" << (!evidence.WorkspaceRoot.empty() && std::filesystem::exists(evidence.WorkspaceRoot))
				  << " outside_cache=" << outsideCache
				  << " relative=" << relativeWorkspace.generic_string()
				  << " data_root=" << dataRoot.generic_string()
				  << " authorities=" << acceptedAuthorities
				  << " fields_equal=" << (actualFields.has_value() && expectedFields.has_value() && *actualFields == *expectedFields)
				  << " brief=" << briefSays
				  << " forbidden=" << containsForbiddenContext << '\n';
		if (actualFields.has_value() && expectedFields.has_value()) {
			for (const auto& [name, value] : *actualFields) {
				const auto found = expectedFields->find(name);
				if (found == expectedFields->end() || found->second != value) {
					std::cerr << "agent-exact-context-field-differs: " << name << '\n';
				}
			}
			for (const auto& [name, value] : *expectedFields) {
				if (!actualFields->contains(name)) {
					std::cerr << "agent-exact-context-field-missing: " << name << '\n';
				}
			}
			for (const auto* name : { "schema", "file.count", "file.0.read", "file.0.changed_since_review", "last_reviewed_head.present",
									  "defect.count", "selection.present", "selection.mapping_confidence", "selection.source_text.present",
									  "note.count", "draft.count" }) {
				const auto found = actualFields->find(name);
				std::cerr << "agent-exact-context-field: " << name << '=' << (found == actualFields->end() ? std::string{ "<absent>" } : found->second) << '\n';
			}
			std::cerr << "agent-exact-context-private: body=" << (actualFields->contains("private.0.body") && actualFields->at("private.0.body") == selectedSource)
					  << " chat=" << (actualFields->contains("chat_message") && actualFields->at("chat_message") == privateQuestion) << '\n';
			if (!briefSays) {
				for (const auto& [name, value] : *actualFields) {
					if (name.starts_with("brief.") && !name.ends_with(".text")) {
						std::cerr << "agent-exact-context-brief: " << name << '=' << value.substr(0, 160) << '\n';
					}
				}
			}
		}
	}
	const auto shutdownComplete = shutdown(*application);
	const auto rootRemoved      = shutdownComplete
		&& !std::filesystem::exists(evidence.WorkspaceRoot)
		&& !application->status().AgentWorkspaceCleanupFailed;
	if (!shutdownComplete || !exact || !rootRemoved) {
		return EXIT_FAILURE;
	}
	std::cout
		<< (course == "positive-seed"
				? "agent-invocation-composition-seed:pass\n"
				: "agent-invocation-composition:pass\n");
	return EXIT_SUCCESS;
}
