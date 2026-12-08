// RFC-BPR-0138 ([[BPR-2552]]). The babysat read's request and answers: one
// GraphQL query naming every babysat pull request of the account, with and
// without the fields an older server refuses; recorded answers with whether
// each check is required and the base branch head's checks, and without
// them; a refusal, a pull request the account cannot read, a merge, and the
// rate limit from the response headers.
#include "github_babysat_read.hpp"
#include "github_read_contract.hpp"

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <string_view>

namespace {
	using namespace bpr;
	using namespace bpr::adapters::github::detail;
	using core::babysat_check_conclusion;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	auto fixture(const std::string_view aName) -> std::string
	{
		auto file = std::ifstream{ std::string{ BPR_BABYSAT_FIXTURE_DIR } + "/" + std::string{ aName }, std::ios::binary };
		expect(file.good(), "the fixture opens");
		return { std::istreambuf_iterator<char>{ file }, std::istreambuf_iterator<char>{ } };
	}

	auto ok(std::string aBody, const std::string_view aRemaining = "4321") -> wire_response
	{
		return {
			.Status  = 200,
			.Headers = { { .Name = "Content-Type", .Value = "application/json; charset=utf-8" }, { .Name = "X-RateLimit-Resource", .Value = "graphql" }, { .Name = "X-RateLimit-Limit", .Value = "5000" }, { .Name = "X-RateLimit-Remaining", .Value = std::string{ aRemaining } }, { .Name = "X-RateLimit-Reset", .Value = "1800003600" } },
			.Body    = std::move(aBody),
		};
	}

	auto ref(const std::int64_t aNumber, std::string aRepository = "octo/widgets") -> core::pull_request_ref
	{
		return { .Host = "github.com", .Account = "me", .Repository = std::move(aRepository), .Number = aNumber };
	}

	auto find(const core::babysat_read& aRead, const std::string_view aName) -> const core::babysat_check*
	{
		const auto found = std::ranges::find(aRead.Checks, aName, &core::babysat_check::Name);
		return found == aRead.Checks.end() ? nullptr : &*found;
	}

	void test_request()
	{
		auto semantic                = semantic_read_request{ .Server = server_contract::github_com, .Operation = read_operation::list_babysat_pull_requests, .Page = 1U };
		semantic.BabysatPullRequests = { { "octo/gears", 7U }, { "octo/widgets", 12U } };
		const auto extended          = compile_read_request(semantic);
		expect(extended.has_value(), "the babysat read compiles");
		expect(extended->Method == http_method::post && extended->Path == "/graphql", "one GraphQL request");
		expect(extended->Body.find("b0:repository(owner:$o0,name:$n0){pullRequest(number:7)") != std::string::npos
				   && extended->Body.find("b1:repository(owner:$o1,name:$n1){pullRequest(number:12)") != std::string::npos,
			   "one alias per pull request, across repositories");
		expect(extended->Body.find("isRequired(pullRequestNumber:7)") != std::string::npos && extended->Body.find("isRequired(pullRequestNumber:12)") != std::string::npos,
			   "whether each check is required, for that pull request");
		expect(extended->Body.find("baseRef{target") != std::string::npos, "and the base branch head's checks");
		expect(extended->Body.find("\"o0\":\"octo\"") != std::string::npos && extended->Body.find("\"n1\":\"widgets\"") != std::string::npos, "the repositories are variables");
		expect(extended->Body.find("body") == std::string::npos && extended->Body.find("title") == std::string::npos, "no body or title is asked for");
		expect(validate_outbound_read_request(*extended).has_value(), "and validates");

		semantic.BabysatPlain = true;
		const auto plain      = compile_read_request(semantic);
		expect(plain.has_value() && plain->Body.find("isRequired") == std::string::npos && plain->Body.find("baseRef{") == std::string::npos,
			   "the plain read leaves out what an older server refuses");

		auto unsorted                = semantic;
		unsorted.BabysatPullRequests = { { "octo/widgets", 12U }, { "octo/gears", 7U } };
		expect(!compile_read_request(unsorted).has_value(), "pull requests are sorted and unique");
		auto injected                = semantic;
		injected.BabysatPullRequests = { { "octo/wid\"gets", 12U } };
		expect(!compile_read_request(injected).has_value(), "only a safe repository name");
		auto many = semantic;
		many.BabysatPullRequests.clear();
		for (std::uint32_t number = 1U; number <= core::maximum_babysat_pull_requests + 1U; ++number) {
			many.BabysatPullRequests.emplace_back("octo/widgets", number);
		}
		expect(!compile_read_request(many).has_value(), "at most eight");
		auto other                = semantic_read_request{ .Server = server_contract::github_com, .Operation = read_operation::list_notifications, .Page = 1U };
		other.BabysatPullRequests = { { "octo/widgets", 12U } };
		expect(!compile_read_request(other).has_value(), "no other read names babysat pull requests");
	}

	void test_extended_answer()
	{
		const auto read = read_babysat_response(ok(fixture("extended.json")), { ref(12), ref(40, "octo/private") }, "me");
		expect(!read.Refused && !read.Answer.Failure, "the answer is read");
		expect(read.Answer.RateRemaining == 4321U && read.Answer.RateReset == 1'800'003'600, "the rate limit comes from the response headers");
		expect(read.Answer.Results.size() == 2U, "one result per pull request");
		const auto& first = read.Answer.Results[0];
		expect(first.Ref == ref(12) && first.Read.has_value(), "the first is read");
		const auto& pull = *first.Read;
		expect(pull.Head == "aaaaaaa1111111111111111111111111111111111" && pull.Base == "main" && pull.State == core::babysat_pull_request_state::open, "head, base, state");
		expect(pull.Merge == core::queue_merge_state::blocked && pull.Decision == core::queue_review_decision::changes_requested && !pull.AutoMerge, "merge state, decision, auto-merge");
		expect(pull.HeadPushedAt.has_value(), "the head's time");
		const auto* linux = find(pull, "build-linux");
		expect(linux != nullptr && linux->Required == true && linux->Conclusion == babysat_check_conclusion::failed && !linux->OnBase, "a required failure not seen on the base");
		const auto* mac = find(pull, "build-mac");
		expect(mac != nullptr && mac->OnBase == babysat_check_conclusion::failed, "a failure also on the base, matched by name");
		const auto* lint = find(pull, "lint");
		expect(lint != nullptr && lint->Required == false, "a check that is not required");
		const auto* docs = find(pull, "docs");
		expect(docs != nullptr && docs->Conclusion == babysat_check_conclusion::running, "a running check");
		const auto* fuzz = find(pull, "fuzz");
		expect(fuzz != nullptr && fuzz->Conclusion == babysat_check_conclusion::did_not_finish, "a check that timed out did not finish");
		const auto* legacy = find(pull, "ci/legacy");
		expect(legacy != nullptr && legacy->Conclusion == babysat_check_conclusion::passed && legacy->OnBase == babysat_check_conclusion::passed, "a commit status by its context");
		expect(pull.AwaitingReply == 1U, "one unresolved conversation's latest comment is someone else's; my own reply and a resolved one do not wait on me");
		expect((pull.AwaitedReviewers == std::vector<std::string>{ "bob", "core" }), "requested reviewers by login and team");
		expect(std::ranges::none_of(pull.Activity, [](const core::babysat_activity& aActivity) { return aActivity.Id == "PRR_2"; }), "a pending review is not activity");
		const auto bot = std::ranges::find(pull.Activity, std::string{ "IC_1" }, &core::babysat_activity::Id);
		expect(bot != pull.Activity.end() && bot->Bot && bot->Kind == core::babysat_activity_kind::comment, "a bot's comment outside a conversation");
		const auto mine = std::ranges::find(pull.Activity, std::string{ "RC_3" }, &core::babysat_activity::Id);
		expect(mine != pull.Activity.end() && mine->Mine && mine->Kind == core::babysat_activity_kind::conversation_comment, "my own reply, whatever its case");
		const auto changes = std::ranges::find(pull.Activity, std::string{ "PRR_1" }, &core::babysat_activity::Id);
		expect(changes != pull.Activity.end() && changes->Kind == core::babysat_activity_kind::changes_requested && changes->Login == "alice", "a review that requests changes");
		const auto& second = read.Answer.Results[1];
		expect(second.Ref == ref(40, "octo/private") && !second.Read && second.Failure == core::babysat_read_failure::no_access, "a null alias could not be read by this account");
	}

	void test_plain_and_refused_answers()
	{
		const auto refused = read_babysat_response(ok(fixture("refused.json")), { ref(12) }, "me");
		expect(refused.Refused && refused.Answer.Failure == core::babysat_read_failure::unreachable, "a refused field asks again without it");
		const auto plain = read_babysat_response(ok(fixture("plain.json")), { ref(12) }, "me");
		expect(!plain.Answer.Failure && plain.Answer.Results.size() == 1U && plain.Answer.Results.front().Read, "the plain answer is read");
		const auto& pull = *plain.Answer.Results.front().Read;
		expect(std::ranges::all_of(pull.Checks, [](const core::babysat_check& aCheck) { return !aCheck.Required && !aCheck.OnBase; }), "without the fields, requirement and base are unknown, never guessed");
		expect(pull.Checks.size() == 2U && pull.Checks[1].Conclusion == babysat_check_conclusion::pending, "a queued check is pending");
		expect(pull.AutoMerge && pull.Merge == core::queue_merge_state::unstable && pull.Decision == core::queue_review_decision::none, "auto-merge on, unstable, no decision");
		const auto merged = read_babysat_response(ok(fixture("merged.json")), { ref(12) }, "me");
		expect(merged.Answer.Results.size() == 1U && merged.Answer.Results.front().Read && merged.Answer.Results.front().Read->State == core::babysat_pull_request_state::merged,
			   "a merge is read");
		expect(merged.Answer.Results.front().Read->Checks.empty(), "a merged pull request may have no commits page");
	}

	void test_failures()
	{
		auto limited    = ok("{\"message\":\"API rate limit exceeded\"}", "0");
		limited.Status  = 403;
		const auto read = read_babysat_response(limited, { ref(12) }, "me");
		expect(read.Answer.Failure == core::babysat_read_failure::rate_limited && read.Answer.RateRemaining == 0U, "a spent rate limit");
		auto gone   = ok("{}");
		gone.Status = 404;
		expect(read_babysat_response(gone, { ref(12) }, "me").Answer.Failure == core::babysat_read_failure::no_access, "404 is lost access");
		auto broken   = ok("{}");
		broken.Status = 502;
		expect(read_babysat_response(broken, { ref(12) }, "me").Answer.Failure == core::babysat_read_failure::unreachable, "5xx is unreachable");
		expect(read_babysat_response(ok("{\"data\":"), { ref(12) }, "me").Answer.Failure == core::babysat_read_failure::unreachable, "a body that does not parse");
		const auto missing = read_babysat_response(ok("{\"data\":{}}"), { ref(12) }, "me");
		expect(missing.Answer.Results.size() == 1U && missing.Answer.Results.front().Failure == core::babysat_read_failure::unreachable, "an alias the answer leaves out is not lost access");
	}
} // namespace

auto main() -> int
{
	test_request();
	test_extended_answer();
	test_plain_and_refused_answers();
	test_failures();
	return EXIT_SUCCESS;
}
