/// \file
/// \brief RFC-BPR-0140 ([[BPR-2559]]). A babysat reviewed pull request's
/// update, read in the background through the composed application, on
/// returning-review-v1 served at its next push (the viewer reviewed the
/// first head).
///
/// The window opens the pull request first, so its epoch host has accepted
/// it and its clone holds both heads. Babysitting the pull request as
/// reviewed, with my returning point on the first head, the profile's
/// update reader reads the update with no further press:
///
/// - it accepts the same pull request under the same cache scope as the
///   window's epoch host, so it reads the same clone, the one directory
///   under the profile's Git cache;
/// - the core classifies the update: exactly the one file that changed
///   since the first head is new to me, and the update is not marked Seen;
/// - nothing is read: the row's unseen comments and Seen are as they were.

#include "../../src/app/src/github_application_fixture_access.hpp"
#include "bpr/application/babysitting_host.hpp"
#include "bpr/core/babysitting.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"
#include "public_path_poll.hpp"

#include <QApplication>
#include <QLineEdit>
#include <QTemporaryDir>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace {
	using namespace bpr;
	using access = app::detail::github_application_fixture_access;

	template <typename Predicate>
	void wait(Predicate aPredicate, const char* aMessage)
	{
		if (!e2e::wait_until_plain(aPredicate, e2e::extended_agent_budget)) {
			throw std::runtime_error{ aMessage };
		}
	}

	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			throw std::runtime_error{ aMessage };
		}
	}

	[[nodiscard]] auto hex(const core::repository_cache_scope_id& aScope) -> std::string
	{
		constexpr auto digits = std::string_view{ "0123456789abcdef" };
		auto           text   = std::string{ };
		for (const auto byte : aScope.bytes()) {
			text.push_back(digits[static_cast<std::size_t>(byte) >> 4U]);
			text.push_back(digits[static_cast<std::size_t>(byte) & 0x0FU]);
		}
		return text;
	}
}

auto main(int argc, char** argv) -> int
{
	qputenv("QT_QPA_PLATFORM", qEnvironmentVariableIsSet("QT_QPA_PLATFORM") ? qgetenv("QT_QPA_PLATFORM") : QByteArray{ "offscreen" });
	QApplication  qtApplication{ argc, argv };
	QTemporaryDir data;
	auto          dataRoot = e2e::private_data_root(data);
	if (!dataRoot) {
		std::cerr << "private data root refused\n";
		return EXIT_FAILURE;
	}
	std::unique_ptr<app::github_application> application;
	try {
		auto options       = app::detail::github_public_path_fixture_options{ .ApplicationDataRoot = dataRoot };
		options.EpochPhase = app::detail::github_epoch_fixture_phase::reuse;
		// The reader reads the pull request a second time.
		options.RepeatReadSessions = true;
		// The babysat read serves the pull request at its head.
		options.PersonalDiscovery = app::detail::github_personal_discovery_fixture{ };
		options.PersonalDiscovery->OpenPullRequests.push_back({ .Number = 21U, .Author = "octo-author", .BabysatHead = "cd24836cfb58a9c14f4d3464d68a57ff8aa2a186" });
		auto terminal = false;
		auto startup  = access::start(app::detail::github_public_path_fixture::returning_review_v1,
									  std::move(options), [&](auto aResult) { terminal = true; if (aResult) { application = std::move(*aResult); } });
		wait([&] { return terminal && startup && startup->is_quiescent(); }, "startup terminal");
		expect(application != nullptr, "startup succeeds");
		application->show();
		auto& window = application->window();
		window.resize(1440, 960);
		window.github_connect_action()->trigger();
		wait([&] { return window.github_open_action()->isEnabled(); }, "connected");
		window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/nested-folders#21"));
		window.home_open_action()->trigger();
		wait([&] { return window.go_to_file_line(QStringLiteral("src/engine/renderer.cpp"), 12U, false); }, "the window opens the pull request: a file's diff opens");
		wait([&] { return access::window_epoch_authority(*application).has_value() && !access::window_accepted_base(*application).empty(); }, "the window's epoch host accepted the pull request");
		const auto windowAuthority = access::window_epoch_authority(*application);
		const auto base            = access::window_accepted_base(*application);

		const auto ref = access::open_pull_request_ref(*application);
		expect(ref.has_value(), "the window names the pull request");
		// Home's row for it, when it has one: nothing the reader does marks
		// it Seen or reads a comment.
		const auto row = [&]() -> std::optional<core::queue_item> {
			const auto items = access::queue_items(*application);
			const auto found = std::ranges::find(items, *ref, &core::queue_item::Ref);
			return found == items.end() ? std::nullopt : std::optional{ *found };
		};
		const auto before = row();

		// Babysit it as reviewed, my returning point on the first head.
		auto* const babysitting = access::babysitting(*application);
		expect(babysitting != nullptr, "the profile babysits");
		const auto reviewedHead = std::string{ "b20cb443428212543f5911e091a0ffeb407d23cf" };
		babysitting->set_babysit_reviewed(true);
		babysitting->reviewed(*ref);
		const auto babysat = [&]() -> const core::babysat_pull_request* {
			const auto& state = babysitting->state();
			const auto  found = std::ranges::find(state.PullRequests, *ref, &core::babysat_pull_request::Ref);
			return found == state.PullRequests.end() ? nullptr : &*found;
		};
		expect(babysat() != nullptr && babysat()->Role == core::babysat_role::reviewed, "submitting a review with the setting on babysits it as reviewed");
		babysitting->returning(*ref, reviewedHead, base);
		const auto decided = [&] { return babysat() != nullptr && babysat()->Memory.Update.has_value() && babysat()->Memory.Update->Head == babysat()->Memory.Head; };
		if (!e2e::wait_until_plain(decided, e2e::extended_agent_budget)) {
			const auto* const pr = babysat();
			std::cout << "babysat-update: baseline=" << (pr != nullptr && pr->Memory.Baseline) << " head=" << (pr != nullptr ? pr->Memory.Head : "-")
					  << " returning=" << (pr != nullptr ? pr->ReturningHead : "-") << " update=" << (pr != nullptr && pr->Memory.Update ? pr->Memory.Update->Head : "-")
					  << " due=" << babysitting->updates_due().size() << " core-due=" << core::babysat_updates_due(babysitting->state()).size() << " ref=" << ref->Host << '/' << ref->Account
					  << " paused=" << babysitting->state().Paused << " ended=" << (pr != nullptr && pr->EndedAt.has_value()) << " role=" << (pr != nullptr ? static_cast<int>(pr->Role) : -1) << " reader=" << access::babysat_update_authority(*application).has_value() << " stopped=" << access::babysat_update_stopped(*application) << '\n';
			for (const auto& entry : pr != nullptr ? pr->Log : std::vector<core::babysat_log_entry>{ }) {
				std::cout << "babysat-update: log " << entry.Text << '\n';
			}
			throw std::runtime_error{ "the update is read and decided with no press" };
		}

		// The same clone: the reader's cache scope is the window's, and the
		// clone it names is the one directory under the profile's Git cache.
		const auto readerAuthority = access::babysat_update_authority(*application);
		expect(readerAuthority.has_value(), "the reader's epoch host accepted the pull request");
		expect(readerAuthority->Cache == windowAuthority->Cache && readerAuthority->Repository == windowAuthority->Repository && readerAuthority->Profile == windowAuthority->Profile
				   && readerAuthority->Account == windowAuthority->Account && readerAuthority->Host == windowAuthority->Host && readerAuthority->Mode == windowAuthority->Mode,
			   "the reader reads the pull request under the window's cache scope");
		const auto clone = *dataRoot / "repositories" / "v1" / (hex(readerAuthority->Cache) + ".git");
		expect(std::filesystem::is_directory(clone), "that scope's clone is the profile's: " + clone.string());
		std::cout << "babysat-update: clone=" << clone.filename().string() << '\n';

		const auto& update = *babysat()->Memory.Update;
		std::cout << "babysat-update: changed=" << update.Changed << " interesting=" << update.Interesting << " commits=" << update.Commits << '\n';
		expect(update.Classified && update.Returning == reviewedHead, "the update is classified from my returning point");
		expect(update.Interesting == 1U && update.Changed >= 1U, "exactly the one file that changed since the first head is new to me");
		expect(!update.Seen, "an update with a file new to me is not marked Seen");

		const auto after = row();
		expect(before.has_value() == after.has_value()
				   && (!after || (after->Facts.SeenHead == before->Facts.SeenHead && after->Facts.UnseenComments == before->Facts.UnseenComments)),
			   "nothing was marked Seen or read");
		std::cout << "babysat-update: note=" << core::babysat_update_note(*babysat(), babysat()->Memory.Head) << '\n';

		application->begin_shutdown();
		wait([&] { return application->status().ShutdownComplete; }, "shutdown");
		std::cout << "babysat-update:pass\n";
		return EXIT_SUCCESS;
	} catch (const std::exception& aFailure) {
		std::cerr << "babysat-update: " << aFailure.what() << '\n';
		return EXIT_FAILURE;
	}
}
