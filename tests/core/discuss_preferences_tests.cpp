// [[BPR-2171]]. Who Discuss treats as a bot, the per-repository marks, and
// the column's width, with their stored form. [[BPR-2504]]: which threads are
// the bots' alone, for Threads' Hide bot threads.
#include "bpr/core/discuss_preferences.hpp"

#include <array>
#include <cstdlib>
#include <iostream>
#include <string_view>

namespace {
	using namespace bpr::core;

	int Failures = 0;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			++Failures;
		}
	}

	void detection()
	{
		expect(github_bot_login("github-actions[bot]") && github_bot_login("Dependabot[BOT]"), "GitHub's App logins are bots, in any case");
		expect(!github_bot_login("[bot]") && !github_bot_login("botanist") && !github_bot_login("jiayin"), "anything else is not");
		const auto repository = repository_mark_key("github.com", "BPR-Fixtures", "Conversations");
		expect(repository == "github.com/bpr-fixtures/conversations", "a repository is keyed by host, owner and name, folded");
		expect(repository_mark_key("github.com", "", "x").empty(), "a repository without an owner has no key");
		auto preferences = mark_author({ }, repository, "Renovate-Helper", true);
		expect(author_is_bot("renovate-helper", marks_of(preferences, repository)), "Mark as bot makes an author a bot in that repository");
		expect(!author_is_bot("renovate-helper", marks_of(preferences, "github.com/other/repo")), "and nowhere else");
		preferences = mark_author(std::move(preferences), repository, "codecov[bot]", false);
		expect(!author_is_bot("Codecov[bot]", marks_of(preferences, repository)), "Not a bot overrides GitHub");
		const auto undone = mark_author(mark_author(preferences, repository, "codecov[bot]", true), repository, "renovate-helper", false);
		expect(undone.Marks.empty(), "a mark that says what GitHub says is no mark, and a repository with none is gone");
		expect(mark_author({ }, repository, "jiayin", false).Marks.empty(), "Not a bot on a person changes nothing");
		expect(mark_author({ }, "", "jiayin", true).Marks.empty() && mark_author({ }, repository, "", true).Marks.empty(), "no repository or login changes nothing");
	}

	/// [[BPR-2504]]. A thread is hidden only when no person wrote in it.
	void threads_by_bots_alone()
	{
		const auto none = author_bot_marks{ };
		{
			constexpr auto authors = std::array<std::string_view, 2U>{ "github-actions[bot]", "Codecov[BOT]" };
			expect(bots_alone(authors, none), "a thread only GitHub Apps wrote in is the bots' alone");
		}
		{
			constexpr auto authors = std::array<std::string_view, 3U>{ "github-actions[bot]", "jiayin", "codecov[bot]" };
			expect(!bots_alone(authors, none), "one person's reply keeps a bot's thread");
		}
		{
			constexpr auto authors = std::array<std::string_view, 2U>{ "jiayin", "tbutler" };
			expect(!bots_alone(authors, none), "a thread of people is not");
		}
		{
			constexpr auto authors = std::array<std::string_view, 2U>{ "github-actions[bot]", "" };
			expect(!bots_alone(authors, none), "a deleted account, which GitHub gives no login, counts as a person");
		}
		{
			constexpr auto authors = std::array<std::string_view, 2U>{ "github-actions[bot]", "ghost" };
			expect(!bots_alone(authors, none), "and so does GitHub's ghost, a User");
		}
		{
			constexpr auto authors = std::array<std::string_view, 1U>{ "" };
			expect(!bots_alone(authors, none), "a thread whose only author is unknown is not the bots'");
		}
		expect(!bots_alone({ }, none), "a thread with no post is no bot's");
		// The owner: the rule Discuss folds by, and no other. A thread of one
		// author is the bots' exactly when `author_is_bot` says so.
		{
			const auto key   = repository_mark_key("github.com", "a", "b");
			const auto prefs = mark_author(mark_author({ }, key, "release-helper", true), key, "codecov[bot]", false);
			for (const auto login : { "github-actions[bot]", "Dependabot[BOT]", "[bot]", "botanist", "jiayin", "ghost", "", "release-helper", "codecov[bot]" }) {
				const auto one = std::array<std::string_view, 1U>{ login };
				for (const auto* const set : { &none, &marks_of(prefs, key) }) {
					expect(bots_alone(one, *set) == author_is_bot(login, *set), "Threads and Discuss classify every author alike");
				}
			}
		}
		const auto repository = repository_mark_key("github.com", "a", "b");
		auto       marked     = mark_author({ }, repository, "Release-Helper", true);
		marked                = mark_author(std::move(marked), repository, "codecov[bot]", false);
		{
			constexpr auto authors = std::array<std::string_view, 2U>{ "release-helper", "github-actions[bot]" };
			expect(bots_alone(authors, marks_of(marked, repository)) && !bots_alone(authors, none), "an author marked as a bot in the repository counts as one there");
		}
		{
			constexpr auto authors = std::array<std::string_view, 2U>{ "codecov[bot]", "github-actions[bot]" };
			expect(!bots_alone(authors, marks_of(marked, repository)), "and one marked Not a bot as a person");
		}
	}

	void stored()
	{
		auto preferences = mark_author({ }, "github.com/a/b", "Person", true);
		preferences      = mark_author(std::move(preferences), "github.com/a/b", "app[bot]", false);
		const auto row   = stored_discuss_preferences_of(preferences);
		expect(row.Marks.size() == 2U && row.Marks.front().Login == "app[bot]" && row.Marks.front().Bot == 0, "stored in key order, logins folded");
		const auto read = read_discuss_preferences(row);
		expect(read.Preferences == preferences && !read.Recovered && read.Writable, "what is stored reads back");
		expect(read_discuss_preferences(std::nullopt) == discuss_preferences_read{ }, "nothing stored is nothing chosen");
		auto damaged = row;
		damaged.Marks.push_back(stored_author_mark{ .Repository = "github.com/a/b", .Login = "x", .Bot = 7 });
		const auto recovered = read_discuss_preferences(damaged);
		expect(recovered.Recovered && recovered.Preferences.Marks == preferences.Marks, "a damaged value is left out, the rest kept");
		auto newer    = row;
		newer.Version = discuss_preferences_version + 1;
		expect(!read_discuss_preferences(newer).Writable && read_discuss_preferences(newer).Preferences == discuss_preferences{ }, "a newer build's store is read as nothing and kept");
	}
}

auto main() -> int
{
	detection();
	threads_by_bots_alone();
	stored();
	if (Failures != 0) {
		std::cerr << Failures << " expectation(s) failed\n";
		return EXIT_FAILURE;
	}
	std::cout << "DISCUSS_PREFERENCES_OK\n";
	return EXIT_SUCCESS;
}
