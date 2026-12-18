#include "../git_contract/windows_system_root.hpp"
#include "../sqlite_contract/scratch_root.hpp"
#include "../support/cut_controls.hpp"
#include "../support/document_tab_stand_in.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "../workspace_contract/workspace_fixture.hpp"
#include "bpr/adapters/syntax/packaged_syntax_classifier.hpp"
#include "bpr/application/github_projection.hpp"
#include "bpr/application/local_changes_host.hpp"
#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/application/manual_executor.hpp"
#include "bpr/core/author_source.hpp"
#include "bpr/core/author_worktree.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/author_source_notice_view.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/local_changes_panel.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/suggestion_editor.hpp"
#include "bpr/qt/view_picker.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "local_draft_desktop.hpp"
#include "local_draft_open_diagnostic.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QGuiApplication>
#include <QLabel>
#include <QPushButton>
#include <QStyleHints>
#include <QTabWidget>
#include <QTimer>

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <memory>
#include <string>
#include <string_view>

/// \file
/// \brief [[BPR-2674]], [[BPR-2677]]. Author's diff shows the current source,
/// says nothing while it does, and wears one notice when it does not, through
/// the real workbench window and composition on a real worktree and a local
/// bare repository standing in for GitHub.
///
/// The owner, 2026-12-18: "In Author mode, I am currently looking at the diff
/// of a file and it doesn't match what's on GitHub. It matches an earlier
/// commit and refreshing doesn't seem to update what I'm seeing in the app."
/// The Edit view showed the file on disk; the changes were committed and
/// pushed from that very worktree, so the local head, the files on disk and
/// GitHub's head agreed, and only the diff was behind. It was the draft's
/// captured comparison, read from the draft store, and nothing but the
/// candidate menu's own Refresh captured another: not the window's Refresh,
/// not a commit, not a push.
///
/// [[BPR-2677]]. [[BPR-2674]] stood a line over every diff that named both
/// sides by commit. The owner accepted what it flagged and rejected the line
/// ("This is garbage ux"): a diff that is current now wears nothing, and one
/// that is not wears one row with a sentence, no commit in it, and the one
/// button that mends it.
///
/// The courses, each on its own worktree:
///   - a pull request's worktree. A commit and a push made in a terminal are
///     followed when the author comes back to the application, with no press:
///     the open diff, the diff reopened after closing the draft, and the Edit
///     view show the new contents, and no notice stands over any of them. The
///     window's Refresh does the same. An edit not committed is in the diff
///     as it is in Edit. GitHub's head ahead of the branch is said in one
///     notice, and its Fetch and Update brings the branch up and takes the
///     notice away.
///   - a local draft with no pull request. It keeps its capture until the
///     author refreshes (RFC-BPR-0108): the notice says the diff is behind
///     the branch and offers Refresh, and the window's Refresh, lent to the
///     draft, captures and keeps the file in front.
///
/// No agent runs and nothing leaves the machine. `--look NAME` holds one
/// state for the owner (`current`, `behind`, `github-ahead`).

namespace {
	using namespace bpr;
	using tests::expect;
	using tests::workspace_contract::git_runner;
	using tests::workspace_contract::read_file;
	using tests::workspace_contract::write_file;

	constexpr auto file = "src/endpoint.cpp";

	[[nodiscard]] auto endpoint(const std::string_view aBody) -> std::string
	{
		return "#include \"net/endpoint.hpp\"\n\nnamespace demo::net {\n\nauto parse_port(std::string_view aText) -> int\n{\n" + std::string{ aBody } + "}\n\n}\n";
	}

	const auto as_on_main    = endpoint("\treturn std::atoi(aText.data());\n");
	const auto first_commit  = endpoint("\tauto value = 0;\n\tstd::from_chars(aText.data(), aText.data() + aText.size(), value);\n\treturn value;\n");
	const auto second_commit = endpoint("\tauto value = 0;\n\tconst auto read = std::from_chars(aText.data(), aText.data() + aText.size(), value);\n\treturn read.ec == std::errc{ } ? value : -1;\n");
	const auto third_commit  = endpoint("\tauto value = 0;\n\tconst auto read = std::from_chars(aText.data(), aText.data() + aText.size(), value);\n\treturn read.ec == std::errc{ } && value > 0 && value < 65536 ? value : -1;\n");
	const auto not_committed = endpoint("\t// Not committed yet.\n\treturn -1;\n");

	void settle(application::manual_executor& aLanes)
	{
		for (int round = 0; round < 10; ++round) {
			aLanes.drain();
			QApplication::processEvents();
		}
	}

	void capture(QWidget& aWidget, const QString& aName)
	{
		// The window a person looks at is the active one: a default button
		// wears its accent. The platform never makes a window active that is
		// kept off screen, so Qt is told it is.
		if (!aWidget.isActiveWindow()) {
			QT_WARNING_PUSH
			QT_WARNING_DISABLE_DEPRECATED
			QApplication::setActiveWindow(&aWidget);
			QT_WARNING_POP
		}
		QApplication::processEvents();
		const auto directory = qEnvironmentVariable("BPR_LOCAL_DRAFT_RENDER_DIR");
		const auto image     = aWidget.grab().toImage();
		expect(!image.isNull(), "rendered window");
		if (!directory.isEmpty()) {
			QDir{ }.mkpath(directory);
			expect(image.save(QDir{ directory }.filePath(aName + QStringLiteral(".png"))), "render saved");
		}
		std::cout << "RENDER " << aName.toStdString() << ' ' << image.width() << 'x' << image.height() << '\n';
		tests::expect_whole_controls(aWidget, aName.toStdString());
	}

	void commit(const git_runner& aGit, const std::filesystem::path& aCheckout, const std::string& aPath, const std::string& aBytes, const std::string& aMessage)
	{
		write_file(aCheckout / aPath, aBytes);
		aGit(aCheckout, { "add", "-A" });
		aGit(aCheckout, { "commit", "--quiet", "-m", aMessage });
	}

	struct worktree_fixture
	{
		std::filesystem::path Root;
		std::filesystem::path Worktree;
		std::filesystem::path Hosted;
		std::filesystem::path Scratch;
	};

	/// A branch `fix/port-parsing` one commit ahead of main, pushed, with a
	/// clean tree: the local head, the files on disk and "GitHub" agree.
	/// origin names GitHub; the worktree's own configuration rewrites that
	/// URL to the bare repository beside it.
	auto make_worktree(const git_runner& aGit, const std::filesystem::path& aRoot) -> worktree_fixture
	{
		constexpr auto url  = "https://github.com/bpr-fixtures/engine.git";
		auto           made = worktree_fixture{ .Root = aRoot, .Worktree = aRoot / "engine", .Hosted = aRoot / "hosted.git", .Scratch = aRoot / "git-output.txt" };
		const auto     seed = aRoot / "seed";
		std::filesystem::create_directories(seed);
		aGit(seed, { "init", "--quiet" });
		write_file(seed / "docs/addresses.md", "# Addresses\n\nAn address is a host and a port.\n");
		commit(aGit, seed, file, as_on_main, "Endpoints");
		aGit(aRoot, { "clone", "--quiet", "--bare", seed.string(), made.Hosted.string() });
		aGit(aRoot, { "clone", "--quiet", made.Hosted.string(), made.Worktree.string() });
		aGit(made.Worktree, { "remote", "set-url", "origin", url });
		aGit(made.Worktree, { "config", "url." + made.Hosted.generic_string() + ".insteadOf", url });
		aGit(made.Worktree, { "config", "user.name", "BPR fixture" });
		aGit(made.Worktree, { "config", "user.email", "fixture@example.invalid" });
		aGit(made.Worktree, { "config", "commit.gpgsign", "false" });
		aGit(made.Worktree, { "checkout", "--quiet", "-b", "fix/port-parsing" });
		write_file(made.Worktree / "docs/ports.md", "# Ports\n\nPorts are parsed strictly.\n");
		commit(aGit, made.Worktree, file, first_commit, "Parse ports with from_chars");
		aGit(made.Worktree, { "push", "--quiet", "-u", "origin", "fix/port-parsing" });
		return made;
	}

	[[nodiscard]] auto head_of(const git_runner& aGit, const std::filesystem::path& aCheckout, const std::filesystem::path& aScratch) -> std::string
	{
		return aGit.output(aCheckout, { "rev-parse", "HEAD" }, aScratch);
	}

	[[nodiscard]] auto short_of(const std::string& aCommit) -> QString
	{
		return QString::fromStdString(aCommit.substr(0U, 7U));
	}

	struct session
	{
		application::manual_executor                  Lanes;
		std::unique_ptr<qt::workbench_window>         Window;
		std::unique_ptr<app::local_draft_desktop>     Drafts;
		adapters::syntax::packaged_definition_catalog Definitions;

		session(const std::filesystem::path& aProfile, const std::filesystem::path& aGit, const QString& aChosen)
		{
			Window = std::make_unique<qt::workbench_window>();
			Window->resize(1280, 800);
			Window->show();
			// [[BPR-2642]]. The window's tab host, as the application composes
			// it: the draft's file wears its tab over the code.
			tests::stand_in_for_document_tabs(*Window);
			Drafts                = std::make_unique<app::local_draft_desktop>(*Window, aProfile, aGit, bpr::tests::git_contract::windows_system_root(), Lanes, Lanes, app::local_draft_syntax{ .Definitions = &Definitions, .Effects = &Lanes }, &Lanes);
			const auto scheme     = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark ? core::os_color_scheme::dark : core::os_color_scheme::light;
			auto       appearance = qt::appearance_profile{ qt::default_appearance_settings(), { .Scheme = scheme } };
			appearance.apply_to(*Window);
			Window->comparison_surface()->adopt_appearance(appearance);
			Drafts->adopt_appearance(appearance);
			Drafts->set_folder_chooser([aChosen] { return aChosen; });
			// As the application stands with no pull request read: GitHub's
			// own refresh is not offered.
			Window->publish(application::github_presentation_update{
				.Transition = application::github_transition_projection{ .Commands = { core::github_command_projection{ .Id             = core::github_command_id::refresh_pull_request,
																														.Enabled        = false,
																														.DisabledReason = core::github_reason_code::no_active_pull_request } } } });
			settle(Lanes);
		}
		~session()
		{
			Drafts->shutdown();
			settle(Lanes);
		}
		session(const session&)                    = delete;
		auto operator=(const session&) -> session& = delete;
		session(session&&)                         = delete;
		auto operator=(session&&) -> session&      = delete;

		[[nodiscard]] auto page() const -> qt::local_draft_parts* { return Window->local_draft(); }
		[[nodiscard]] auto notice() const -> qt::author_source_notice_view* { return Window->author_source_notice(); }
		[[nodiscard]] auto source() const -> const core::author_source& { return notice()->source(); }
		/// Nothing stands over the diff: no row, no words, no button.
		[[nodiscard]] auto silent() const -> bool { return notice()->isHidden() && notice()->text().isEmpty() && !source().attention(); }
		[[nodiscard]] auto refresh() const -> QAction* { return Window->findChild<QAction*>(QStringLiteral("refreshPullRequestAction")); }
		/// The after side the diff viewer shows.
		[[nodiscard]] auto shown() const -> std::string
		{
			const auto& presented = Window->local_comparison();
			return presented && presented->Right ? *presented->Right : std::string{ };
		}
		/// The after side of the draft's own captured comparison.
		[[nodiscard]] auto captured() const -> std::string
		{
			const auto& view = page()->projection().File;
			return view && view->Presented && view->Presented->Right ? *view->Presented->Right : std::string{ };
		}
		[[nodiscard]] auto captures() const -> std::size_t { return page()->projection().Draft ? page()->projection().Draft->Candidates.size() : 0U; }
		[[nodiscard]] auto front() const -> std::string { return page()->projection().File ? page()->projection().File->Path : std::string{ }; }
		void               say() const
		{
			const auto& local = page()->local_projection();
			std::cerr << "notice=" << notice()->text().toStdString() << "\ndetail=" << notice()->detail().toStdString() << "\nshown=" << !notice()->isHidden() << " kind=" << core::stable_name(source().Notice)
					  << " view=" << core::stable_name(source().View) << " capture=" << core::stable_name(source().Capture) << " offer=" << core::stable_name(source().Offer) << " enabled="
					  << source().OfferEnabled << " hosted=" << static_cast<int>(source().Hosted.State) << " captures=" << captures() << " front=" << front() << " running=" << application::name(local.Running)
					  << " observed=" << local.Observed << " hosted=" << local.Hosted.Observed << " busy=" << page()->projection().Busy << " refreshOffered=" << page()->projection().RefreshOffered
					  << " liveFile=" << (local.File ? local.File->Path : std::string{ "none" }) << "\nshown:\n"
					  << shown() << "captured:\n"
					  << captured() << '\n';
		}
		/// Settles until `aDone`, saying where things stand when it does not come.
		template <typename TDone>
		void until(TDone aDone, const std::string_view aWhat)
		{
			tests::wait_for_state(
				[&] {
					settle(Lanes);
					return aDone();
				},
				aWhat, [this] { say(); });
		}
		/// The author comes back to the application from another one.
		void come_back()
		{
			Q_EMIT qGuiApp->applicationStateChanged(Qt::ApplicationActive);
			settle(Lanes);
		}
		/// The Edit view's text for the file in front, then the diff again.
		[[nodiscard]] auto edited() -> std::string
		{
			auto* const picker = Window->review_view_picker();
			picker->segment(qt::review_view::edit)->click();
			until([&] { return page()->edit_path() == file && page()->editor()->isVisible(); }, "the Edit view opens the file in front");
			auto text = page()->editor()->text();
			picker->segment(qt::review_view::two_panes)->click();
			settle(Lanes);
			return text;
		}
		/// Prepare Pull Request on the fixture's folder, in Author, on Files.
		void open(const bool aPullRequest)
		{
			Window->home_prepare_button()->click();
			settle(Lanes);
			if (!page()->projection().Draft) {
				tests::end_to_end::print_local_draft_open(page()->projection());
			}
			expect(page()->projection().Draft.has_value(), "the worktree opens as a local draft");
			if (aPullRequest) {
				// As a pull request opened by its author into this worktree.
				Drafts->associate_for_look(7U);
				settle(Lanes);
				expect(page()->projection().Draft && core::draft_on_github(*page()->projection().Draft), "the draft is its pull request's worktree");
			}
			Window->choose_modality(qt::review_modality::author, core::workbench_modality_entry::choose);
			settle(Lanes);
			Window->file_search_tabs()->setCurrentIndex(0);
			settle(Lanes);
			until([&] { return page()->local_projection().Observed && page()->local_projection().Running == application::local_changes_operation::none && !page()->projection().Busy; }, "the worktree is read");
			expect(Window->open_local_file(QString::fromLatin1(file)), "the changed file is in Files");
			until([&] { return front() == file && !shown().empty(); }, "the file's diff is shown");
		}
	};

	/// Holds a look where the owner judges it, the lanes still running.
	auto hold(session& aSession, const std::string_view aLook) -> int
	{
		auto pump = QTimer{ };
		QObject::connect(&pump, &QTimer::timeout, aSession.Window.get(), [&aSession] { aSession.Lanes.drain(); });
		pump.start(16);
		std::cout << "ATTENDED_SOURCE_" << aLook << std::endl;
		return QApplication::exec();
	}

	[[nodiscard]] auto pull_request(const std::string& aHead) -> core::pull_request_checkout
	{
		auto read             = core::pull_request_checkout{ };
		read.Repository.Host  = "github.com";
		read.Repository.Owner = "bpr-fixtures";
		read.Repository.Name  = "engine";
		read.HeadRepository   = read.Repository;
		read.Number           = 7U;
		read.HeadRef          = "fix/port-parsing";
		read.BaseRef          = "main";
		read.Head             = core::parse_git_commit_oid(aHead);
		return read;
	}

	/// The owner's case: a pull request opened by its author into this worktree.
	auto a_pull_requests_worktree(const git_runner& aGit, const std::filesystem::path& aGitExecutable, const std::string_view aLook, const bool aHold) -> int
	{
		auto       profileRoot = tests::sqlite_contract::scratch_root{ "author-source-profile" };
		auto       scratchRoot = tests::sqlite_contract::scratch_root{ "author-source-worktrees" };
		const auto made        = make_worktree(aGit, std::filesystem::canonical(scratchRoot.path()));
		const auto first       = head_of(aGit, made.Worktree, made.Scratch);
		auto       s           = session{ profileRoot.path(), aGitExecutable, QString::fromStdString(made.Worktree.string()) };
		auto&      window      = *s.Window;
		s.open(true);

		// Files, in a pull request's worktree: the file on disk against the
		// branch's merge base, with nothing said over it.
		s.until([&] { return s.source().View == core::author_source_view::whole_pull_request && s.shown() == first_commit; }, "Files shows the file on disk");
		expect(s.source().OnDisk && s.source().Right && core::canonical_hex(*s.source().Right).view() == first, "over the branch's own head");
		expect(s.silent(), "a diff that is current wears no notice: " + s.notice()->text().toStdString());
		expect(s.captures() == 1U && s.captured() == first_commit, "the draft holds one capture of the same contents");

		// The window's Refresh is the draft's own while no pull request is
		// read: it reads the worktree and GitHub's branch.
		auto* const refresh = s.refresh();
		expect(refresh != nullptr && refresh->isEnabled(), "Refresh is offered on a draft with no pull request read");
		refresh->trigger();
		s.until([&] { return s.page()->local_projection().Hosted.Observed && s.source().Hosted.State == core::feedback_head_state::same; }, "Refresh reads GitHub's branch, which has the same commit");
		expect(s.silent() && s.notice()->offer_button()->isHidden() && s.captures() == 1U, "nothing differs: no notice, no action, and Refresh captured nothing");
		expect(s.page()->status_text(2, 2).contains(QStringLiteral("Up to date")), "and the status line agrees: " + s.page()->status_text(2, 2).toStdString());
		capture(window, QStringLiteral("author-source-current"));
		if (aLook == "current") {
			return aHold ? hold(s, aLook) : EXIT_SUCCESS;
		}

		// The owner's steps: a commit and a push from this worktree, in a terminal.
		commit(aGit, made.Worktree, file, second_commit, "Refuse text that is not a number");
		aGit(made.Worktree, { "push", "--quiet", "origin", "fix/port-parsing" });
		const auto second = head_of(aGit, made.Worktree, made.Scratch);
		expect(s.shown() == first_commit, "nothing has read the worktree yet");
		// Coming back to the application reads it: no press.
		s.come_back();
		s.until([&] { return s.shown() == second_commit && s.captures() == 2U && s.captured() == second_commit; }, "the open diff follows the commit without a press");
		expect(s.front() == file, "the file in front stays in front: " + s.front());
		expect(s.source().Right && core::canonical_hex(*s.source().Right).view() == second && s.silent(), "the diff stands at the new head, and nothing is said over it: " + s.notice()->text().toStdString());
		expect(s.edited() == second_commit && s.shown() == second_commit, "the Edit view and the diff show the same after side");
		const auto* const latest = core::latest_candidate(*s.page()->projection().Draft);
		expect(latest != nullptr && core::canonical_hex(latest->Head).view() == second && s.page()->projection().Shown == latest->Ordinal && !s.page()->projection().RefreshOffered,
			   "the draft's capture is of the new head, and nothing is left to refresh");

		// The diff reopened: the draft closed and opened again from Home.
		s.page()->close_button()->click();
		s.until([&] { return window.showing_home(); }, "the draft closes to Home");
		window.home_prepare_button()->click();
		settle(s.Lanes);
		window.choose_modality(qt::review_modality::author, core::workbench_modality_entry::choose);
		window.file_search_tabs()->setCurrentIndex(0);
		s.until([&] { return s.page()->projection().Draft && s.page()->local_projection().Observed && s.page()->local_projection().Running == application::local_changes_operation::none; }, "the draft opens again");
		// Whichever file it opened on, the changed one is asked for by a person.
		if (s.front() == file) {
			expect(window.open_local_file(QStringLiteral("docs/ports.md")), "another file of the draft opens");
			s.until([&] { return s.front() == "docs/ports.md"; }, "the other file is in front");
		}
		expect(window.open_local_file(QString::fromLatin1(file)), "the file opens again");
		s.until([&] { return s.front() == file && s.shown() == second_commit && s.captured() == second_commit; }, "a reopened diff shows the new contents, from the draft's capture and from the disk");
		expect(s.captures() == 2U, "opening again captured nothing");

		// Another commit and push, then the window's Refresh instead of coming back.
		commit(aGit, made.Worktree, file, third_commit, "Refuse ports out of range");
		aGit(made.Worktree, { "push", "--quiet", "origin", "fix/port-parsing" });
		const auto third = head_of(aGit, made.Worktree, made.Scratch);
		expect(s.shown() == second_commit, "nothing has read the worktree yet");
		s.refresh()->trigger();
		s.until([&] {
			return s.shown() == third_commit && s.captures() == 3U && s.captured() == third_commit && s.source().Hosted.State == core::feedback_head_state::same && s.source().Hosted.PullRequest
				&& core::canonical_hex(*s.source().Hosted.PullRequest).view() == third && s.silent();
		},
				"Refresh updates the open diff and reads GitHub's head");
		expect(s.front() == file && s.edited() == third_commit, "the file stays in front and Edit agrees");
		// Refresh pressed again with nothing new keeps what the draft has.
		s.refresh()->trigger();
		s.until([&] { return s.page()->local_projection().Running == application::local_changes_operation::none && !s.page()->projection().Busy; }, "the second Refresh ends");
		expect(s.captures() == 3U && s.shown() == third_commit, "a Refresh with nothing new captures nothing");

		// An edit not committed: the diff shows the file on disk, as Edit does.
		write_file(made.Worktree / file, not_committed);
		s.refresh()->trigger();
		s.until([&] { return s.shown() == not_committed; }, "the diff shows the uncommitted file on disk");
		expect(s.edited() == not_committed && s.shown() == not_committed, "the Edit view and the diff agree on a file not committed");
		expect(s.captures() == 3U && s.source().OnDisk && s.silent(), "no capture was needed to show it, and nothing is said over it");
		aGit(made.Worktree, { "checkout", "--quiet", "--", file });

		// GitHub's head ahead of the branch: another author pushed. Reading
		// GitHub's branch fetches nothing, so the commit is one this
		// worktree does not hold yet and cannot count: the notice says
		// GitHub has commits, with no number and no commit in its words.
		const auto other = made.Root / "other";
		aGit(made.Root, { "clone", "--quiet", "--branch", "fix/port-parsing", made.Hosted.string(), other.string() });
		commit(aGit, other, "docs/ports.md", "# Ports\n\nPorts are parsed strictly: 1 to 65535.\n", "Say the range");
		aGit(other, { "push", "--quiet", "origin", "fix/port-parsing" });
		const auto ahead = head_of(aGit, other, made.Scratch);
		s.Drafts->set_pull_request_checkout(pull_request(ahead));
		s.refresh()->trigger();
		s.until([&] {
			return s.shown() == third_commit && s.source().Offer == core::author_source_offer::fetch_and_update && s.notice()->offer_button()->isVisibleTo(&window)
				&& s.notice()->offer_button()->isEnabled() && s.page()->local_projection().Running == application::local_changes_operation::none;
		},
				"GitHub ahead of the branch is flagged, with Fetch and Update");
		expect(s.notice()->isVisibleTo(&window) && s.source().Notice == core::author_source_notice::github_ahead && s.notice()->text() == QStringLiteral("GitHub has commits your branch does not. Your branch is behind GitHub's."),
			   "one notice says so in words: " + s.notice()->text().toStdString());
		expect(!s.notice()->text().contains(short_of(ahead)) && !s.notice()->text().contains(short_of(third)), "with no commit in its words");
		expect(s.notice()->detail() == QStringLiteral("Your branch is at %1. GitHub's is at %2.").arg(short_of(third), short_of(ahead)) && s.notice()->toolTip() == s.notice()->detail(),
			   "the commits are its tooltip: " + s.notice()->detail().toStdString());
		expect(s.notice()->offer_button()->text() == QStringLiteral("Fetch and Update") && s.notice()->offer_button()->isDefault(), "and its one button is the press that mends it");
		expect(!s.page()->status_text(2, 2).contains(QStringLiteral("Up to date")), "the status line does not say Up to date under it: " + s.page()->status_text(2, 2).toStdString());
		capture(window, QStringLiteral("author-source-github-ahead"));
		if (aLook == "github-ahead") {
			return aHold ? hold(s, aLook) : EXIT_SUCCESS;
		}
		s.notice()->offer_button()->click();
		s.until([&] { return head_of(aGit, made.Worktree, made.Scratch) == ahead && s.source().Hosted.State == core::feedback_head_state::same && s.silent() && s.captures() == 4U; },
				"Fetch and Update brings the branch up, the draft follows it, and the notice is gone");
		expect(s.source().Right && core::canonical_hex(*s.source().Right).view() == ahead && s.notice()->offer_button()->isHidden(), "nothing is left to say: " + s.notice()->text().toStdString());
		s.until([&] { return s.page()->status_text(2, 2).contains(QStringLiteral("Up to date")); }, "and the status line says Up to date again");
		expect(read_file(made.Worktree / "docs/ports.md") == "# Ports\n\nPorts are parsed strictly: 1 to 65535.\n" && aGit.output(made.Worktree, { "stash", "list" }, made.Scratch).empty(),
			   "the branch was fast-forwarded and nothing was stashed");
		std::cout << "author-source-pull-request:pass\n";
		return EXIT_SUCCESS;
	}

	/// RFC-BPR-0108: a local draft with no pull request keeps its capture
	/// until the author refreshes; it says when that capture is behind.
	auto a_local_draft(const git_runner& aGit, const std::filesystem::path& aGitExecutable, const std::string_view aLook, const bool aHold) -> int
	{
		auto       profileRoot = tests::sqlite_contract::scratch_root{ "author-source-local-profile" };
		auto       scratchRoot = tests::sqlite_contract::scratch_root{ "author-source-local-worktrees" };
		const auto made        = make_worktree(aGit, std::filesystem::canonical(scratchRoot.path()));
		const auto first       = head_of(aGit, made.Worktree, made.Scratch);
		auto       s           = session{ profileRoot.path(), aGitExecutable, QString::fromStdString(made.Worktree.string()) };
		auto&      window      = *s.Window;
		s.open(false);
		expect(s.source().View == core::author_source_view::captured && s.shown() == first_commit, "Files shows the draft's capture");
		expect(s.source().Right && core::canonical_hex(*s.source().Right).view() == first, "of the branch's head");
		expect(s.silent() && s.notice()->offer_button()->isHidden(), "a current capture wears no notice: " + s.notice()->text().toStdString());

		commit(aGit, made.Worktree, file, second_commit, "Refuse text that is not a number");
		const auto second = head_of(aGit, made.Worktree, made.Scratch);
		s.come_back();
		s.until([&] { return s.source().Capture == core::author_source_capture::behind && s.notice()->offer_button()->isVisibleTo(&window) && s.notice()->offer_button()->isEnabled(); },
				"the diff is said to be behind the branch");
		expect(s.notice()->isVisibleTo(&window) && s.source().Notice == core::author_source_notice::capture_behind && s.notice()->text() == QStringLiteral("This diff is behind your branch. Your branch has moved since this diff was captured."),
			   "in words: " + s.notice()->text().toStdString());
		expect(!s.notice()->text().contains(short_of(first)) && !s.notice()->text().contains(short_of(second)), "with no commit in its words");
		expect(s.notice()->detail() == QStringLiteral("This diff shows your branch at %1. It is now at %2.").arg(short_of(first), short_of(second)) && s.notice()->toolTip() == s.notice()->detail(),
			   "the commits are its tooltip: " + s.notice()->detail().toStdString());
		expect(s.notice()->offer_button()->text() == QStringLiteral("Refresh") && s.notice()->offer_button()->isDefault(), "with Refresh as its one button");
		expect(s.captures() == 1U && s.shown() == first_commit, "a local draft's capture is not replaced without the author");
		s.until([&] { return !s.page()->status_text(2, 2).contains(QStringLiteral("Up to date")); }, "the status line does not say Up to date under a capture that is behind");
		capture(window, QStringLiteral("author-source-behind"));
		if (aLook == "behind") {
			return aHold ? hold(s, aLook) : EXIT_SUCCESS;
		}

		// The window's Refresh, lent to the draft: it captures, and the file stays.
		auto* const refresh = s.refresh();
		expect(refresh != nullptr && refresh->isEnabled() && refresh->toolTip() == QStringLiteral("Read your worktree and GitHub's branch again"), "Refresh is the draft's own: " + refresh->toolTip().toStdString());
		refresh->trigger();
		s.until([&] { return s.captures() == 2U && s.shown() == second_commit && s.source().Capture == core::author_source_capture::current && s.silent(); },
				"Refresh captures the branch, the open diff shows it, and the notice is gone");
		expect(s.front() == file && s.notice()->offer_button()->isHidden(), "the file in front stays in front, and nothing is left to offer");
		expect(s.source().Right && core::canonical_hex(*s.source().Right).view() == second, "the diff stands at the new head");
		expect(s.edited() == second_commit, "and Edit shows the same contents");

		// The notice's own Refresh does the same.
		commit(aGit, made.Worktree, file, third_commit, "Refuse ports out of range");
		s.come_back();
		s.until([&] { return s.notice()->offer_button()->isVisibleTo(&window) && s.notice()->offer_button()->isEnabled(); }, "the diff is behind again");
		s.notice()->offer_button()->click();
		s.until([&] { return s.captures() == 3U && s.shown() == third_commit && s.silent(); }, "the notice's Refresh captures the branch and the notice is gone");

		// Leaving the draft gives Refresh back to the pull request.
		s.page()->close_button()->click();
		s.until([&] { return window.showing_home(); }, "the draft closes to Home");
		expect(!refresh->isEnabled() && s.silent(), "with no draft shown Refresh is the pull request's again");
		std::cout << "author-source-local-draft:pass\n";
		return EXIT_SUCCESS;
	}
}

auto main(int aArgc, char** aArgv) -> int
try {
	QApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
	QApplication app{ aArgc, aArgv };
	const auto   git = tests::workspace_contract::git_from(aArgc, aArgv);
	if (!git) {
		std::cout << "author-source-desktop-public-path:skipped (no Git)\n";
		return EXIT_SUCCESS;
	}
	const auto gitExecutable = std::filesystem::canonical(std::filesystem::path{ aArgv[2] });
	auto       look          = std::string_view{ };
	auto       check         = false;
	for (int index = 3; index < aArgc; ++index) {
		const auto argument = std::string_view{ aArgv[index] };
		if (argument == "--look" && index + 1 < aArgc) {
			look = aArgv[++index];
		} else if (argument == "--check") {
			check = true;
		}
	}
	if (!look.empty()) {
		// One state held for the owner; `--check` reaches it and leaves.
		if (look != "current" && look != "behind" && look != "github-ahead") {
			std::cerr << "unknown look: " << look << '\n';
			return EXIT_FAILURE;
		}
		const auto result = look == "behind" ? a_local_draft(*git, gitExecutable, look, !check) : a_pull_requests_worktree(*git, gitExecutable, look, !check);
		if (check && result == EXIT_SUCCESS) {
			std::cout << "ATTENDED_SOURCE_" << look << '\n';
		}
		return result;
	}
	if (a_pull_requests_worktree(*git, gitExecutable, { }, false) != EXIT_SUCCESS || a_local_draft(*git, gitExecutable, { }, false) != EXIT_SUCCESS) {
		return EXIT_FAILURE;
	}
	std::cout << "author-source-desktop-public-path:pass\n";
	return EXIT_SUCCESS;
} catch (const bpr::tests::expectation_failed&) {
	return bpr::tests::failing_exit();
} catch (const std::exception& aError) {
	std::cerr << "author-source-desktop-public-path:failed " << aError.what() << '\n';
	return EXIT_FAILURE;
}
