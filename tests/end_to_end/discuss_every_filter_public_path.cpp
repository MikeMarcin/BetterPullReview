// RFC-BPR-0146 Stage 3 ([[BPR-2578]]). Every filter in both layouts, through
// the composed window on conversations-v1 or bot-threads-v1 (the course's one
// argument), with a draft of mine and a Local comment on the shown file:
//
// - AC08: Find, Label, Show, Replies to you, Threads you're in and File each
//   change what Tree and what Cards list.
// - AC02: under combinations of the bar's filters, Tree and Cards list the
//   same conversations, save the bot runs Cards folds (and the thread Cards
//   keeps current). Cards' folds are opened to count what they hold.
// - Q3: a draft or Local comment is a one-line note in Cards in its file's
//   place, and pressing it goes where its Tree row goes.
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "bpr/core/discuss_layout.hpp"
#include "bpr/core/feedback_convention.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/conversation_finder.hpp"
#include "bpr/qt/discuss_layout_switch.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QAbstractButton>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QLineEdit>
#include <QMouseEvent>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QToolButton>

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using tests::expect;
	using access = app::detail::github_application_fixture_access;

	using bpr::tests::wait_for_state;

	void settle()
	{
		for (auto round = 0; round < 8; ++round) {
			QApplication::sendPostedEvents();
			QApplication::processEvents();
		}
	}

	[[nodiscard]] auto mine(const std::string& aId) -> bool
	{
		return aId.starts_with("draft:") || aId.starts_with("local:");
	}
} // namespace

int main(int aArgc, char** aArgv)
try {
	QApplication  qtApplication{ aArgc, aArgv };
	const auto    arguments = QApplication::arguments();
	const auto    bots      = !arguments.contains(QStringLiteral("conversations-v1"));
	const auto    fixture   = bots ? std::string{ "bot-threads-v1" } : std::string{ "conversations-v1" };
	QTemporaryDir temporary{ QDir::tempPath() + QStringLiteral("/bpr-discuss-every-filter-XXXXXX") };
	const auto    dataRoot = e2e::private_data_root(temporary);
	expect(dataRoot.has_value(), "private composed course root");
	auto options                = app::detail::github_public_path_fixture_options{ };
	options.ApplicationDataRoot = dataRoot;
	std::unique_ptr<app::github_application> application;
	bool                                     terminal = false;
	auto                                     startup  = access::start(bots ? app::detail::github_public_path_fixture::bot_threads_v1 : app::detail::github_public_path_fixture::conversations_v1, options,
																	  [&](auto aResult) {
									 terminal = true;
									 if (aResult) {
										 application = std::move(*aResult);
									 }
																	  });
	wait_for_state([&] { return terminal && startup->is_quiescent(); }, "composition starts");
	expect(application != nullptr, "startup succeeds");
	application->show();
	auto& window = application->window();
	window.resize(1440, 900);
	window.github_connect_action()->trigger();
	wait_for_state([&] { return window.github_open_action()->isEnabled(); }, "fixture account connects");
	window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/conversations#418"));
	window.home_open_action()->trigger();
	wait_for_state([&] { return window.overview_page()->projection().has_value(); }, "the pull request opens");
	wait_for_state([&] { return access::reveal_fixture_file(*application, "src/core/src/private_thread_lineage.cpp") == app::detail::fixture_file_reveal_result::shown; },
				   "a file is shown in Review");
	const auto marked = access::apply_fixture_read_state(*application, fixture);
	expect(marked.has_value() && *marked > 0U, "the fixture's read state is recorded through the ledger");
	settle();
	// Mine: a draft on the shown file (its hunk starts at line 34, within the
	// lines a seeded draft is placed on), and a Local comment on that file as
	// a whole. Tree lists no Local comment on the pull request itself.
	auto seeded = app::detail::fixture_file_reveal_result::pending;
	wait_for_state(
		[&] {
			seeded = access::seed_attended_comment_draft(*application, core::diff_side::right, "DRAFT-NOTE: the column should keep its width here.");
			return seeded != app::detail::fixture_file_reveal_result::pending;
		},
		"a draft is written");
	expect(seeded == app::detail::fixture_file_reveal_result::shown, "the draft is saved");
	expect(access::seed_local_comment(*application, "LOCAL-NOTE: ask about the release notes before merging.", true), "a Local comment on the file is stored");
	settle();

	window.choose_modality(qt::review_modality::discuss);
	auto* const panel  = window.conversation_panel();
	auto* const cards  = panel->cards();
	auto* const finder = window.finder();
	wait_for_state([&] { return cards->feed() && cards->cards().size() > 10U && !cards->timeline_lines().empty(); }, "Discuss lists the pull request's threads as cards");
	const auto show = [&](const core::discuss_layout aLayout) {
		auto* const layoutSwitch = window.discuss_layout_switch_in(window.discuss_layout_shown());
		(aLayout == core::discuss_layout::list ? layoutSwitch->list_button() : layoutSwitch->cards_button())->click();
		wait_for_state([&] { return window.discuss_layout_shown() == aLayout; }, "the switch changes the layout");
		settle();
	};
	show(core::discuss_layout::cards);
	settle();
	for (const auto& conversation : finder->conversations()) {
		if (conversation.Draft) {
			std::cout << "DISCUSS_EVERY_FILTER mine " << conversation.Id << " path=" << conversation.Path.toStdString() << '\n';
		}
	}
	std::cout << "DISCUSS_EVERY_FILTER notes tree=" << finder->listed_notes().size() << " cards=" << cards->discuss_notes().size() << '\n';
	wait_for_state([&] { return finder->listed_notes().size() >= 2U && cards->discuss_notes().size() >= 2U; }, "Tree lists my draft and Local comment, and Cards has them as notes");

	// Renders for the owner's look, when BPR_DISCUSS_EVERY_FILTER_RENDER_ROOT
	// names a directory.
	const auto renderRoot = qEnvironmentVariable("BPR_DISCUSS_EVERY_FILTER_RENDER_ROOT");
	const auto render     = [&](const QString& aName) {
		settle();
		if (!renderRoot.isEmpty()) {
			expect(QDir{ }.mkpath(renderRoot), "render directory");
			expect(window.grab().save(renderRoot + QLatin1Char{ '/' } + QString::fromStdString(fixture) + QLatin1Char{ '-' } + aName + QStringLiteral(".png")), "rendered");
		}
	};
	// Q3: each a one-line note, the draft in its file's place.
	const auto noteLines = [&] {
		auto lines = std::vector<qt::timeline_line>{ };
		for (const auto& line : cards->timeline_lines()) {
			if (line.Kind == qt::timeline_line::kind::note) {
				lines.push_back(line);
			}
		}
		return lines;
	};
	{
		const auto lines = noteLines();
		const auto draft = std::ranges::find_if(lines, [](const qt::timeline_line& aLine) { return aLine.Id.starts_with("draft:"); });
		const auto local = std::ranges::find_if(lines, [](const qt::timeline_line& aLine) { return aLine.Id.starts_with("local:"); });
		expect(draft != lines.end() && draft->Tag.startsWith(QStringLiteral("Draft")) && draft->Words.contains(QStringLiteral("DRAFT-NOTE")) && draft->Line > 0U,
			   "my draft is a note labelled Draft, with its line and words");
		expect(local != lines.end() && local->Tag == QStringLiteral("Local") && local->Words.contains(QStringLiteral("LOCAL-NOTE")), "my Local comment is a note labelled Local");
		if (draft != lines.end()) {
			// After the last thread on its file, and before any later file's.
			const auto& all   = cards->timeline_lines();
			const auto  at    = std::ranges::find(all, draft->Id, &qt::timeline_line::Id);
			auto        heads = std::vector<QString>{ };
			for (auto line = all.begin(); line != at; ++line) {
				if (line->Kind == qt::timeline_line::kind::path) {
					heads.push_back(line->Path);
				}
			}
			expect(!heads.empty() && heads.back() == draft->Path, "the draft's note stands under its own file's heading");
			cards->verticalScrollBar()->setValue(std::max(0, draft->Rect.top() - 300));
			render(QStringLiteral("cards-notes"));
		}
		if (local != lines.end() && draft != lines.end()) {
			expect(local->Path == draft->Path, "both notes stand in their file's place");
		}
	}

	// What each layout lists. Tree: its rows. Cards: its cards, with every fold
	// opened, and its notes.
	const auto tree_listed = [&] {
		settle();
		auto ids = std::set<std::string>{ };
		for (const auto& key : finder->shown_keys()) {
			if (key.starts_with("row:")) {
				ids.insert(key.substr(4U, key.find('/', 4U) - 4U));
			}
		}
		return ids;
	};
	const auto cards_listed = [&] {
		settle();
		for (auto round = 0; round < 8; ++round) {
			auto closed = std::optional<std::string>{ };
			for (const auto& line : cards->timeline_lines()) {
				if (!line.Fold.empty() && !line.Open) {
					closed = line.Fold;
					break;
				}
			}
			if (!closed) {
				break;
			}
			cards->toggle_fold(*closed);
			settle();
		}
		auto ids = std::set<std::string>{ };
		for (const auto& card : cards->cards()) {
			ids.insert(card.Id);
		}
		for (const auto& line : noteLines()) {
			ids.insert(line.Id);
		}
		return ids;
	};
	auto botsAlone = std::set<std::string>{ };
	for (const auto& conversation : finder->conversations()) {
		if (conversation.BotsAlone) {
			botsAlone.insert(conversation.Id);
		}
	}
	expect(bots == !botsAlone.empty(), "bot-threads-v1 has threads only bots wrote in; conversations-v1 has none");

	auto* const bar        = window.discuss_bar();
	auto* const clear      = bar->findChild<QAbstractButton*>(QStringLiteral("conversationClearFilters"));
	auto* const fileChoice = bar->findChild<QComboBox*>(QStringLiteral("conversationFileScope"));
	expect(clear != nullptr && fileChoice != nullptr, "the bar has Clear filters and File's chooser");
	// conversations-v1 has nothing on no file, so File does not offer it.
	const auto offFileOffered = fileChoice->findText(QStringLiteral("Not on a file")) >= 0;
	expect(offFileOffered == bots, "File offers Not on a file where something is on no file");
	const auto set_button = [&](QAbstractButton* aButton, const bool aOn) {
		if (aButton->isChecked() != aOn) {
			aButton->click();
		}
	};
	const auto clear_all = [&] {
		if (clear->isVisible()) {
			clear->click();
		}
		set_button(panel->only_this_file_button(), false);
		auto filters = finder->filters();
		filters.Search.clear();
		filters.Label.reset();
		filters.State = qt::finder_state::all;
		finder->set_filters(std::move(filters));
		settle();
	};
	enum class file_choice { every,
							 one,
							 off_file };
	struct combination
	{
		bool                                OnlyNew      = false;
		bool                                HideResolved = false;
		bool                                HideBots     = false;
		bool                                Mine         = false;
		bool                                Replies      = false;
		qt::finder_state                    State        = qt::finder_state::all;
		file_choice                         File         = file_choice::every;
		QString                             Search;
		std::optional<core::feedback_label> Label;
	};
	const auto apply = [&](const combination& aCombination) {
		clear_all();
		set_button(panel->filter_unread_button(), aCombination.OnlyNew);
		set_button(panel->filter_unresolved_button(), aCombination.HideResolved);
		set_button(panel->fold_bots_button(), aCombination.HideBots);
		set_button(panel->filter_mine_button(), aCombination.Mine);
		set_button(panel->filter_replies_button(), aCombination.Replies);
		if (aCombination.File != file_choice::every) {
			const auto wanted = aCombination.File == file_choice::off_file ? QStringLiteral("Not on a file") : QStringLiteral("src/adapters/qt/src/conversation_cards_view.cpp");
			set_button(panel->only_this_file_button(), true);
			fileChoice->setCurrentIndex(fileChoice->findText(wanted));
			expect(fileChoice->currentText() == wanted, "File offers the file and Not on a file");
		}
		auto filters   = finder->filters();
		filters.Search = aCombination.Search;
		filters.Label  = aCombination.Label;
		filters.State  = aCombination.State;
		finder->set_filters(std::move(filters));
		settle();
	};
	const auto listed = [&](const combination& aCombination) {
		apply(aCombination);
		show(core::discuss_layout::list);
		auto tree = tree_listed();
		show(core::discuss_layout::cards);
		auto both = cards_listed();
		// Under one file Cards lists that file's threads as beside the code,
		// and my drafts there as its own notes: the published are compared.
		if (aCombination.File == file_choice::one) {
			std::erase_if(tree, mine);
			std::erase_if(both, [&](const std::string& aId) { return mine(aId) || aId.starts_with("draft"); });
		}
		return std::pair{ std::move(tree), std::move(both) };
	};
	auto       differing = 0;
	const auto same      = [&](const combination& aCombination, const std::string_view aName) {
		const auto [tree, both] = listed(aCombination);
		auto agrees             = std::ranges::includes(both, tree);
		for (const auto& id : both) {
			agrees = agrees && (tree.contains(id) || id == cards->open_thread_id() || (aCombination.HideBots && botsAlone.contains(id)));
		}
		if (!agrees) {
			++differing;
			std::cout << "DISCUSS_EVERY_FILTER differs (" << aName << "): new " << aCombination.OnlyNew << " resolved " << aCombination.HideResolved << " bots " << aCombination.HideBots
					  << " mine " << aCombination.Mine << " replies " << aCombination.Replies << " show " << static_cast<int>(aCombination.State) << " file "
					  << static_cast<int>(aCombination.File) << " find '" << aCombination.Search.toStdString() << "' label " << aCombination.Label.has_value() << " tree " << tree.size()
					  << ", cards " << both.size() << " current '" << cards->open_thread_id() << "'\n";
			for (const auto& id : tree) {
				if (!both.contains(id)) {
					std::cout << "  only in Tree: " << id << '\n';
				}
			}
			for (const auto& id : both) {
				if (!tree.contains(id)) {
					std::cout << "  only in Cards: " << id << '\n';
				}
			}
		}
		return std::pair{ tree, both };
	};

	if (offFileOffered) {
		set_button(panel->only_this_file_button(), true);
		fileChoice->setCurrentIndex(fileChoice->findText(QStringLiteral("Not on a file")));
		show(core::discuss_layout::cards);
		render(QStringLiteral("cards-not-on-a-file"));
		show(core::discuss_layout::list);
		render(QStringLiteral("tree-not-on-a-file"));
		show(core::discuss_layout::cards);
		clear_all();
	}
	{
		auto filters  = finder->filters();
		filters.State = qt::finder_state::draft;
		finder->set_filters(std::move(filters));
		show(core::discuss_layout::cards);
		render(QStringLiteral("cards-show-draft"));
		show(core::discuss_layout::list);
		render(QStringLiteral("tree-show-draft"));
		show(core::discuss_layout::cards);
		clear_all();
	}
	// AC08: each of the six alone changes what both layouts list.
	const auto [everyTree, everyCards] = same(combination{ }, "no filter");
	std::cout << "DISCUSS_EVERY_FILTER " << fixture << " every: tree " << everyTree.size() << ", cards " << everyCards.size() << '\n';
	auto label = std::optional<core::feedback_label>{ };
	for (auto value = std::size_t{ 0U }; value < core::feedback_label_count && !label.has_value(); ++value) {
		const auto candidate = static_cast<core::feedback_label>(value);
		auto       filters   = finder->filters();
		filters.Label        = candidate;
		finder->set_filters(std::move(filters));
		settle();
		if (!tree_listed().empty()) {
			label = candidate;
		}
		clear_all();
	}
	const auto alone = std::vector<std::pair<std::string_view, combination>>{
		{ "Find", combination{ .Search = QStringLiteral("Discuss") } },
		{ "Label", combination{ .Label = label } },
		{ "Show Draft", combination{ .State = qt::finder_state::draft } },
		{ "Show Local", combination{ .State = qt::finder_state::local } },
		{ "Show Published", combination{ .State = qt::finder_state::published } },
		{ "Replies to you", combination{ .Replies = true } },
		{ "Threads you're in", combination{ .Mine = true } },
		{ "File: one file", combination{ .File = file_choice::one } },
		{ "File: Not on a file", combination{ .File = file_choice::off_file } },
	};
	for (const auto& [name, combination] : alone) {
		if (combination.File == file_choice::off_file && !offFileOffered) {
			continue;
		}
		if (name == "Label" && !label.has_value()) {
			std::cout << "DISCUSS_EVERY_FILTER " << fixture << ": no label has members; Label is compared with none chosen\n";
		}
		const auto [tree, both] = same(combination, name);
		std::cout << "DISCUSS_EVERY_FILTER " << fixture << ' ' << name << ": tree " << tree.size() << ", cards " << both.size() << '\n';
		if (name != "Label" || label.has_value()) {
			expect(tree != everyTree && both != everyCards, "each filter changes what both layouts list");
		}
	}

	// AC02: combinations of the bar's filters.
	auto compared = 0;
	for (auto bits = 0U; bits < 32U; ++bits) {
		for (const auto state : { qt::finder_state::all, qt::finder_state::draft, qt::finder_state::published }) {
			for (const auto file : { file_choice::every, file_choice::off_file, file_choice::one }) {
				// Every combination of the five toggles over the whole pull
				// request; each toggle alone, none and all under each Show and
				// File. Each comparison draws both layouts.
				const auto corner = bits == 0U || bits == 31U || (bits & (bits - 1U)) == 0U;
				const auto whole  = state == qt::finder_state::all && file == file_choice::every;
				if ((!whole && !corner) || (file == file_choice::off_file && !offFileOffered)) {
					continue;
				}
				static_cast<void>(same(combination{ .OnlyNew      = (bits & 1U) != 0U,
													.HideResolved = (bits & 2U) != 0U,
													.HideBots     = (bits & 4U) != 0U,
													.Mine         = (bits & 8U) != 0U,
													.Replies      = (bits & 16U) != 0U,
													.State        = state,
													.File         = file,
													.Search       = bits % 3U == 0U ? QStringLiteral("the") : QString{ },
													.Label        = bits % 5U == 0U ? label : std::nullopt },
									   "combination"));
				++compared;
			}
		}
	}
	std::cout << "DISCUSS_EVERY_FILTER " << fixture << " combinations=" << compared << '\n';
	expect(differing == 0, "Tree and Cards list the same conversations, save the bot runs Cards folds");

	// Q3: pressing the draft's note goes where its Tree row goes: Review.
	clear_all();
	show(core::discuss_layout::cards);
	const auto lines = noteLines();
	const auto draft = std::ranges::find_if(lines, [](const qt::timeline_line& aLine) { return aLine.Id.starts_with("draft:"); });
	expect(draft != lines.end(), "the draft's note is listed again");
	if (draft != lines.end()) {
		cards->verticalScrollBar()->setValue(std::max(0, draft->Rect.top() - 40));
		settle();
		const auto  at = draft->Rect.center() - QPoint{ 0, cards->verticalScrollBar()->value() };
		QMouseEvent press{ QEvent::MouseButtonPress, QPointF{ at }, cards->viewport()->mapToGlobal(QPointF{ at }), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier };
		QApplication::sendEvent(cards->viewport(), &press);
		settle();
		wait_for_state([&] { return window.current_modality() == qt::review_modality::review; }, "pressing the draft's note goes to Review, as Return on its Tree row does");
	}

	application->begin_shutdown();
	wait_for_state([&] { return application->status().ShutdownComplete; }, "course quiescence");
	std::cout << "DISCUSS_EVERY_FILTER_PUBLIC_PATH_OK\n";
	return EXIT_SUCCESS;
} catch (...) {
	return bpr::tests::failing_exit();
}
