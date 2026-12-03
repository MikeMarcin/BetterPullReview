/// \file
/// \brief Proves which replies to me wait: unread, in a conversation that is
/// not resolved, with no post of mine after them, to me because I wrote
/// there or am mentioned; and that the Overview's entry is that tally.

#include "bpr/core/replies_to_me.hpp"

#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using post   = core::reply_post;
	using places = std::vector<std::size_t>;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	[[nodiscard]] auto waiting(const std::vector<post>& aPosts, const bool aResolved = false, const std::string_view aViewer = "mona") -> places
	{
		return core::decide_replies_to_me(aViewer, aResolved, aPosts);
	}

	void unread_unresolved_unanswered()
	{
		// A thread I started, with one reply.
		const auto fresh = std::vector<post>{ { .Author = "mona", .Body = "Why a copy?" }, { .Author = "octo", .Body = "It outlives the view.", .Unread = true } };
		expect(waiting(fresh) == places{ 1U }, "an unread reply in my unresolved thread, not answered, waits");

		// Each of the three conditions, alone, takes it out.
		auto read      = fresh;
		read[1].Unread = false;
		expect(waiting(read).empty(), "a reply I have read does not wait");
		expect(waiting(fresh, true).empty(), "a reply in a resolved thread does not wait");
		auto answered = fresh;
		answered.push_back({ .Author = "mona", .Body = "Fine." });
		expect(waiting(answered).empty(), "a reply I answered does not wait");

		// And every pair of them.
		expect(waiting(read, true).empty(), "read and resolved");
		auto readAnswered      = answered;
		readAnswered[1].Unread = false;
		expect(waiting(readAnswered).empty(), "read and answered");
		expect(waiting(answered, true).empty(), "resolved and answered");
		expect(waiting(readAnswered, true).empty(), "read, resolved and answered");
	}

	void my_own_posts()
	{
		// My own posts never wait, read or not: a reply posted from the web
		// is unread here and is still my answer.
		const auto mine = std::vector<post>{ { .Author = "octo", .Body = "Rename?" }, { .Author = "mona", .Body = "Done.", .Unread = true } };
		expect(waiting(mine).empty(), "my own unread post is not a reply to me");
		const auto fromWeb = std::vector<post>{ { .Author = "mona", .Body = "Why?" }, { .Author = "octo", .Body = "Because.", .Unread = true }, { .Author = "Mona", .Body = "Ok.", .Unread = true } };
		expect(waiting(fromWeb).empty(), "my later post answers, whatever its login's case and though I have not read it here");

		// Only what follows my last post waits.
		const auto longThread = std::vector<post>{
			{ .Author = "octo", .Body = "First.", .Unread = true },
			{ .Author = "mona", .Body = "Second." },
			{ .Author = "hubot", .Body = "Third.", .Unread = true },
			{ .Author = "mona", .Body = "Fourth." },
			{ .Author = "octo", .Body = "Fifth.", .Unread = true },
			{ .Author = "hubot", .Body = "Sixth." },
			{ .Author = "octo", .Body = "Seventh.", .Unread = true },
		};
		expect(waiting(longThread) == places{ 4U, 6U }, "the unread posts after my last one wait, each; a read one between them does not");

		// A thread I only replied in is mine to follow as well.
		const auto joined = std::vector<post>{ { .Author = "octo", .Body = "Root." }, { .Author = "mona", .Body = "Agreed." }, { .Author = "hubot", .Body = "Then let's.", .Unread = true } };
		expect(waiting(joined) == places{ 2U }, "a reply after mine in someone else's thread waits");
	}

	void mentions()
	{
		const auto stranger = std::vector<post>{ { .Author = "octo", .Body = "Root.", .Unread = true }, { .Author = "hubot", .Body = "Reply.", .Unread = true } };
		expect(waiting(stranger).empty(), "a thread I never wrote in, with no mention, holds no reply to me");

		const auto named = std::vector<post>{ { .Author = "octo", .Body = "Root.", .Unread = true }, { .Author = "hubot", .Body = "@Mona can you check?", .Unread = true } };
		expect(waiting(named) == places{ 1U }, "an unread post that mentions me waits, in a thread I never wrote in");

		const auto code = std::vector<post>{ { .Author = "octo", .Body = "Use `@mona` here, or mail mona@example.invalid.", .Unread = true } };
		expect(waiting(code).empty(), "a mention is one GitHub links: not in code, not an address");

		const auto self = std::vector<post>{ { .Author = "mona", .Body = "@mona note to self", .Unread = true } };
		expect(waiting(self).empty(), "my own mention of me is not a reply to me");

		// A pull request comment or a review's summary is one post.
		const auto comment = std::vector<post>{ { .Author = "octo", .Body = "@mona thoughts?", .Unread = true } };
		expect(waiting(comment) == places{ 0U }, "a pull request comment that mentions me waits until I read it");
		auto seen           = comment;
		seen.front().Unread = false;
		expect(waiting(seen).empty(), "and no longer once read");

		// A mention before my last post is answered by it.
		const auto answered = std::vector<post>{ { .Author = "octo", .Body = "@mona ?", .Unread = true }, { .Author = "mona", .Body = "Yes." } };
		expect(waiting(answered).empty(), "a mention I answered does not wait");
	}

	void no_viewer_and_empty()
	{
		const auto posts = std::vector<post>{ { .Author = "mona", .Body = "Why?" }, { .Author = "octo", .Body = "Because.", .Unread = true } };
		expect(waiting(posts, false, "").empty(), "without a viewer nothing is to me");
		expect(waiting({ }).empty(), "a conversation with no post holds nothing");
		// A reply whose author GitHub no longer names is still someone else's.
		const auto ghost = std::vector<post>{ { .Author = "mona", .Body = "Why?" }, { .Author = "", .Body = "Because.", .Unread = true } };
		expect(waiting(ghost) == places{ 1U }, "a reply with no author named waits");
	}

	void tally_and_attention()
	{
		auto       tally = core::replies_to_me_tally{ };
		const auto first = std::vector<post>{ { .Author = "mona", .Body = "A" }, { .Author = "octo", .Body = "B", .Unread = true }, { .Author = "hubot", .Body = "C", .Unread = true } };
		const auto next  = std::vector<post>{ { .Author = "mona", .Body = "A" }, { .Author = "Octo", .Body = "B", .Unread = true } };
		const auto none  = std::vector<post>{ { .Author = "mona", .Body = "A" }, { .Author = "octo", .Body = "B" } };
		const auto ghost = std::vector<post>{ { .Author = "mona", .Body = "A" }, { .Author = "", .Body = "B", .Unread = true } };
		for (const auto* posts : { &first, &next, &none, &ghost }) {
			core::tally_replies_to_me(tally, *posts, waiting(*posts));
		}
		expect(tally == core::replies_to_me_tally{ .Replies = 4U, .Conversations = 3U, .From = { "octo", "hubot" } },
			   "replies and the conversations that hold them are counted; each author is named once, as first met, and no name is made up");

		using kind      = core::status_attention_kind;
		const auto base = core::decide_status_attention({ .Viewer = "mona", .Conflicts = true, .WaitingOn = { "octo" } });
		expect(base.size() == 2U, "the accepted read alone names no replies");
		const auto with = core::attend_replies_to_me(base, tally);
		expect(with.size() == 3U && with[0].Kind == kind::conflicts && with[1].Kind == kind::waiting_on && with[2].Kind == kind::replies_to_me && with[2].Count == 4U
				   && with[2].Conversations == 3U && with[2].Names == std::vector<std::string>{ "octo", "hubot" },
			   "the waiting replies are the list's last entry, with their conversations and who wrote them");
		const auto fewer = core::attend_replies_to_me(with, core::replies_to_me_tally{ .Replies = 1U, .Conversations = 1U, .From = { "hubot" } });
		expect(fewer.size() == 3U && fewer[2].Count == 1U && fewer[2].Names == std::vector<std::string>{ "hubot" }, "a new tally replaces the entry; there is never a second one");
		expect(core::attend_replies_to_me(with, { }) == base, "with none waiting the list has no such entry");
		expect(core::attend_replies_to_me({ }, tally).size() == 1U, "replies alone need attention");
	}

	/// [[BPR-2471]]. A conversation is mine when I posted in it, whatever
	/// else is true of it.
	void posted_in()
	{
		const auto in = [](const std::vector<post>& aPosts, const std::string_view aViewer = "mona") { return core::decide_posted_in(aViewer, aPosts); };
		expect(in({ { .Author = "mona", .Body = "Why a copy?" } }), "my own thread, with no reply, is mine");
		expect(in({ { .Author = "octo", .Body = "Rename?" }, { .Author = "mona", .Body = "Done." }, { .Author = "octo", .Body = "Thanks." } }),
			   "a thread I answered in, answered after, is mine");
		expect(in({ { .Author = "octo", .Body = "Rename?" }, { .Author = "MONA", .Body = "Done.", .Unread = true } }), "logins compare as GitHub compares them, read or not");
		expect(!in({ { .Author = "octo", .Body = "@mona what do you think?" } }), "a mention alone does not make a thread mine");
		expect(!in({ { .Author = "octo", .Body = "Rename?" }, { .Author = "mona", .Body = "Pending answer", .Pending = true } }), "a post of my pending review is not yet said");
		expect(in({ { .Author = "mona", .Body = "Asked" }, { .Author = "mona", .Body = "Pending", .Pending = true } }), "a pending post beside a posted one leaves it mine");
		expect(!in({ { .Author = "mona", .Body = "Mine" } }, ""), "with no viewer nothing is mine");
		expect(!in({ }), "an empty conversation is nobody's");
		expect(!in({ { .Author = "", .Body = "ghost" } }), "a post GitHub names no author for is not mine");
	}

	void deterministic()
	{
		const auto posts = std::vector<post>{ { .Author = "mona", .Body = "A" }, { .Author = "octo", .Body = "B", .Unread = true } };
		expect(waiting(posts) == waiting(posts), "equal inputs give equal answers");
	}
}

int main()
{
	unread_unresolved_unanswered();
	my_own_posts();
	mentions();
	no_viewer_and_empty();
	tally_and_attention();
	posted_in();
	deterministic();
	std::cout << "REPLIES_TO_ME_OK\n";
	return EXIT_SUCCESS;
}
