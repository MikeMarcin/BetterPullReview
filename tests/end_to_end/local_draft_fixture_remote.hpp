#ifndef BPR_TESTS_END_TO_END_LOCAL_DRAFT_FIXTURE_REMOTE_HPP
#define BPR_TESTS_END_TO_END_LOCAL_DRAFT_FIXTURE_REMOTE_HPP

#include "../support/test_expectation.hpp"
#include "../workspace_contract/workspace_fixture.hpp"

#include <filesystem>
#include <string>
#include <string_view>

namespace bpr::e2e {
	/// [[BPR-2582]]. The draft needs a GitHub identity, but opening it also
	/// asks Git for the hosted branch tip. Keep that transport in the fixture.
	inline void set_local_draft_fixture_remote(const tests::workspace_contract::git_runner& aGit,
											   const std::filesystem::path& aClone, const std::filesystem::path& aHosted, const std::string_view aUrl)
	{
		const auto local = aHosted.generic_string();
		aGit(aClone, { "config", "--local", "protocol.https.allow", "never" });
		aGit(aClone, { "config", "--local", "url." + local + ".insteadOf", aUrl });
		aGit(aClone, { "remote", "set-url", "origin", aUrl });
		// --get-url expands the same rewrite without contacting the remote.
		const auto resolved = aGit.output(aClone, { "ls-remote", "--get-url", aUrl }, aHosted.parent_path() / "resolved-fixture-url.txt");
		tests::expect(resolved == local, "Git reads the hosted tip from the local bare fixture");
	}
}

#endif
