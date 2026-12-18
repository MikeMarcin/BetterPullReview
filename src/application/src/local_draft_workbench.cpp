#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/application/writing_hooks.hpp"

#include "bpr/application/babysat_feedback.hpp"
#include "bpr/application/babysitting_host.hpp"
#include "bpr/core/agent_grant.hpp"
#include "bpr/core/author_source.hpp"
#include "bpr/core/babysat_author_preparation.hpp"
#include "bpr/core/diff_compute.hpp"
#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/feedback_fix.hpp"
#include "bpr/core/feedback_response.hpp"
#include "bpr/core/feedback_result.hpp"
#include "bpr/core/hex.hpp"
#include "bpr/core/local_draft_change_run.hpp"
#include "bpr/core/local_draft_publication.hpp"
#include "bpr/core/returning_review.hpp"
#include "bpr/core/utf8.hpp"

#include <algorithm>
#include <atomic>
#include <map>
#include <mutex>
#include <random>
#include <set>
#include <utility>

namespace bpr::application {
	namespace {
		/// [[BPR-2550]]. A tour target's host, owner or name and a draft
		/// association's are the same, in any case, as GitHub compares them.
		auto same_name(const std::string_view aLeft, const std::string_view aRight) -> bool
		{
			return std::ranges::equal(aLeft, aRight, [](const char aA, const char aB) {
				const auto lower = [](const char aC) { return aC >= 'A' && aC <= 'Z' ? static_cast<char>(aC - 'A' + 'a') : aC; };
				return lower(aA) == lower(aB);
			});
		}

		/// RFC-BPR-0111. A failed GitHub call, in the author's words.
		[[nodiscard]] auto publication_failure_words(const github_publication_error& aError) -> std::string
		{
			const auto sent = aError.Transmission == github_publication_transmission::indeterminate;
			switch (aError.Failure) {
			case github_publication_failure::unsupported_host: return "This connection cannot create pull requests on this host.";
			case github_publication_failure::refused:
				return "GitHub refused it" + (aError.HttpStatus != 0U ? " (HTTP " + std::to_string(aError.HttpStatus) + ")" : std::string{ }) + ".";
			case github_publication_failure::rate_limited: return "GitHub's rate limit for this account is spent.";
			case github_publication_failure::mismatch:     return "GitHub answered about something else.";
			case github_publication_failure::too_large:    return "The description is larger than GitHub takes.";
			case github_publication_failure::cancelled:    return sent ? "Stopped after sending: it may have reached GitHub." : "Stopped. Nothing was sent.";
			case github_publication_failure::unavailable:  break;
			}
			return sent ? "GitHub did not answer after it was sent: it may have reached GitHub." : "GitHub did not answer. Nothing was sent.";
		}

		/// RFC-BPR-0110. The captured candidate's files as the private store
		/// holds them (or as the capture just made them), never the worktree:
		/// `aFirst` first, then the rest, until `aBudget` bytes of text are
		/// read. With `aOnly`, just those paths.
		[[nodiscard]] auto read_candidate_files(local_draft_store& aStore, const core::local_draft_candidate& aCandidate, const std::span<const std::string> aOnly,
												const std::span<const local_draft_object> aFresh, const std::string_view aFirst, std::size_t aBudget)
			-> std::vector<core::local_file_reading>
		{
			auto order = std::vector<const core::draft_path_change*>{ };
			for (const auto& change : aCandidate.Changes) {
				if (!aOnly.empty() && std::ranges::find(aOnly, change.Path) == aOnly.end()) {
					continue;
				}
				if (change.Path == aFirst) {
					order.insert(order.begin(), &change);
				} else {
					order.push_back(&change);
				}
			}
			auto readings = std::vector<core::local_file_reading>{ };
			for (const auto* change : order) {
				auto reading = core::local_file_reading{ .Path = change->Path, .Deleted = !change->Right };
				if (change->Right && change->Right->Size <= aBudget) {
					auto bytes = std::optional<std::vector<std::uint8_t>>{ };
					if (const auto fresh = std::ranges::find(aFresh, change->Right->Object, &local_draft_object::Object); fresh != aFresh.end()) {
						bytes = fresh->Bytes;
					} else if (auto stored = aStore.object(change->Right->Object); stored && *stored) {
						bytes = std::move(**stored);
					}
					if (bytes) {
						auto text = std::string{ bytes->begin(), bytes->end() };
						if (text.find('\0') == std::string::npos && core::utf8::valid(text)) {
							aBudget -= text.size();
							reading.Text = std::move(text);
						}
					}
				}
				readings.push_back(std::move(reading));
			}
			return readings;
		}

		/// The bytes of a question's reading: enough for any request.
		constexpr std::size_t question_read_budget = 2U * 1024U * 1024U;

		/// A blob's bytes as text: valid UTF-8 with no NUL, or nothing.
		[[nodiscard]] auto text_of(std::vector<std::uint8_t> aBytes) -> std::optional<std::string>
		{
			auto text = std::string{ aBytes.begin(), aBytes.end() };
			if (text.find('\0') != std::string::npos || !core::utf8::valid(text)) {
				return std::nullopt;
			}
			return text;
		}

		/// One path of a commit's tree as text, from the worktree's objects.
		class commit_files
		{
		public:
			commit_files(local_draft_git_port* aGit, const local_draft_repository& aRepository, const std::stop_token aStop)
				: Git(aGit)
				, Repository(aRepository)
				, Stop(aStop)
			{ }

			/// The file's text; `std::nullopt` when unreadable, and an empty
			/// optional inside when the commit has no such path.
			auto read(const std::string& aCommit, const std::string& aPath) -> std::optional<std::optional<std::string>>
			{
				const auto* listing = tree(aCommit);
				if (listing == nullptr) {
					return std::nullopt;
				}
				const auto entry = std::ranges::find(listing->Entries, aPath, &core::git_tree_entry::Path);
				if (entry == listing->Entries.end()) {
					return std::optional<std::string>{ };
				}
				auto bytes = Git->read_blob(Repository, entry->Object, core::maximum_local_draft_file_bytes, Stop);
				if (!bytes) {
					return std::nullopt;
				}
				auto text = text_of(std::move(*bytes));
				return text ? std::optional{ std::move(text) } : std::nullopt;
			}

		private:
			auto tree(const std::string& aCommit) -> const publication_commit_listing*
			{
				if (const auto known = Trees.find(aCommit); known != Trees.end()) {
					return known->second ? &*known->second : nullptr;
				}
				auto&      slot   = Trees[aCommit];
				const auto commit = core::parse_git_commit_oid(aCommit);
				if (Git != nullptr && commit) {
					if (auto listing = Git->list_tree_of(Repository, *commit, Stop)) {
						slot = std::move(*listing);
					}
				}
				return slot ? &*slot : nullptr;
			}

			local_draft_git_port*                                            Git = nullptr;
			const local_draft_repository&                                    Repository;
			std::stop_token                                                  Stop;
			std::map<std::string, std::optional<publication_commit_listing>> Trees;
		};

		/// RFC-BPR-0122 ([[BPR-2106]]). Where each feedback anchor is on the
		/// candidate: the reviewer's lines from the anchor's commit, the
		/// candidate's file from the store (its changes) or its head (the
		/// rest), compared by the core.
		[[nodiscard]] auto place_feedback_anchors(local_draft_store* aStore, std::expected<local_draft_git_port*, publication_git_error> aGit, const local_draft_repository& aRepository,
												  const core::local_draft_candidate& aCandidate, const std::span<const core::feedback_item_anchor> aAnchors, const std::stop_token aStop)
			-> std::vector<core::feedback_placement>
		{
			auto paths = std::vector<std::string>{ };
			for (const auto& anchor : aAnchors) {
				if (std::ranges::find(paths, anchor.Path) == paths.end()) {
					paths.push_back(anchor.Path);
				}
			}
			auto       readings = aStore == nullptr ? std::vector<core::local_file_reading>{ } : read_candidate_files(*aStore, aCandidate, paths, { }, std::string_view{ }, question_read_budget);
			auto       files    = commit_files{ aGit ? *aGit : nullptr, aRepository, aStop };
			const auto head     = std::string{ core::canonical_hex(aCandidate.Head).view() };
			for (const auto& path : paths) {
				if (std::ranges::find(readings, path, &core::local_file_reading::Path) != readings.end()) {
					continue;
				}
				// Unchanged by the candidate: as its head holds it.
				auto reading = core::local_file_reading{ .Path = path };
				if (auto read = files.read(head, path)) {
					reading.Deleted = !read->has_value();
					reading.Text    = std::move(*read);
				}
				readings.push_back(std::move(reading));
			}
			auto placed = std::vector<core::feedback_placement>{ };
			placed.reserve(aAnchors.size());
			for (const auto& anchor : aAnchors) {
				if (aStop.stop_requested()) {
					break;
				}
				auto reviewer = files.read(anchor.Commit, anchor.Path);
				placed.push_back(core::place_feedback(anchor, reviewer ? *reviewer : std::nullopt, aCandidate.Ordinal, *std::ranges::find(readings, anchor.Path, &core::local_file_reading::Path)));
			}
			return placed;
		}
		/// New draft identities come from the composition's seed.
		[[nodiscard]] auto seeded(const std::array<std::uint8_t, 32>& aSeed) -> std::mt19937_64
		{
			auto sequence = std::seed_seq(aSeed.begin(), aSeed.end());
			return std::mt19937_64{ sequence };
		}

		[[nodiscard]] auto recovery_for(const local_draft_discovery& aDiscovery) -> local_draft_recovery
		{
			switch (aDiscovery.Source) {
			case core::source_state::detached:   return local_draft_recovery::detached_head;
			case core::source_state::unborn:     return local_draft_recovery::unborn_branch;
			case core::source_state::unreadable: return local_draft_recovery::unreadable;
			case core::source_state::branch:     break;
			}
			if (aDiscovery.Git) {
				return local_draft_recovery::git;
			}
			if (aDiscovery.ChainRefusal) {
				return local_draft_recovery::remote_chain;
			}
			if (!aDiscovery.TargetTip) {
				return local_draft_recovery::target_unavailable;
			}
			switch (aDiscovery.Comparison.State) {
			case core::comparison_state::ready:              return local_draft_recovery::none;
			case core::comparison_state::target_unavailable: return local_draft_recovery::target_unavailable;
			case core::comparison_state::no_common_base:     return local_draft_recovery::no_common_base;
			case core::comparison_state::several_bases:      return local_draft_recovery::several_bases;
			}
			return local_draft_recovery::git;
		}

		[[nodiscard]] auto recovery_for(const local_draft_open_error& aError) -> local_draft_recovery
		{
			switch (aError.Failure) {
			case local_draft_open_failure::not_git:    return local_draft_recovery::not_git;
			case local_draft_open_failure::repository: return local_draft_recovery::repository;
			case local_draft_open_failure::workspace:
			case local_draft_open_failure::cancelled:  return local_draft_recovery::unreadable;
			}
			return local_draft_recovery::unreadable;
		}

		/// The working files still listed: a file committed since it was
		/// included leaves the selection rather than fail the capture.
		[[nodiscard]] auto still_listed(const std::vector<std::string>& aIncluded, const std::vector<core::working_file>& aWorking) -> std::vector<std::string>
		{
			auto kept = std::vector<std::string>{ };
			for (const auto& path : aIncluded) {
				const auto found = std::ranges::find(aWorking, path, &core::working_file::Path);
				if (found != aWorking.end() && found->Qualification == core::working_qualification::none) {
					kept.push_back(path);
				}
			}
			return kept;
		}

		/// Whether the worktree now proposes something other than the candidate.
		[[nodiscard]] auto differs(const core::local_draft_candidate& aCandidate, const local_draft_discovery& aDiscovery, const std::vector<std::string>& aIncluded) -> bool
		{
			if (!aDiscovery.ready()) {
				return false;
			}
			auto included = aIncluded;
			std::ranges::sort(included);
			if (aCandidate.Head != *aDiscovery.Head || aCandidate.TargetTip != *aDiscovery.TargetTip || aCandidate.Base != *aDiscovery.Comparison.Base || aCandidate.Included != included) {
				return true;
			}
			// An included file edited again since it was captured.
			return std::ranges::any_of(aCandidate.Changes, [&aDiscovery](const core::draft_path_change& aChange) {
				if (!aChange.Right || aChange.Right->Origin != core::draft_material_origin::working) {
					return false;
				}
				const auto found = std::ranges::find(aDiscovery.Working, aChange.Path, &core::working_file::Path);
				return found == aDiscovery.Working.end() || found->Object != aChange.Right->Object;
			});
		}

		[[nodiscard]] auto find_candidate(const core::local_draft& aDraft, const std::uint64_t aOrdinal) -> const core::local_draft_candidate*
		{
			const auto found = std::ranges::find(aDraft.Candidates, aOrdinal, &core::local_draft_candidate::Ordinal);
			return found == aDraft.Candidates.end() ? nullptr : &*found;
		}
	}

	auto name(const local_draft_open_outcome aOutcome) noexcept -> std::string_view
	{
		switch (aOutcome) {
		case local_draft_open_outcome::resumed:       return "resumed";
		case local_draft_open_outcome::created:       return "created";
		case local_draft_open_outcome::choose_target: return "choose_target";
		case local_draft_open_outcome::moved:         return "moved";
		case local_draft_open_outcome::recovery:      return "recovery";
		}
		return "unknown";
	}

	auto name(const local_draft_recovery aRecovery) noexcept -> std::string_view
	{
		switch (aRecovery) {
		case local_draft_recovery::none:               return "none";
		case local_draft_recovery::not_git:            return "not_git";
		case local_draft_recovery::unreadable:         return "unreadable";
		case local_draft_recovery::repository:         return "repository";
		case local_draft_recovery::detached_head:      return "detached_head";
		case local_draft_recovery::unborn_branch:      return "unborn_branch";
		case local_draft_recovery::remote_chain:       return "remote_chain";
		case local_draft_recovery::target_unavailable: return "target_unavailable";
		case local_draft_recovery::no_common_base:     return "no_common_base";
		case local_draft_recovery::several_bases:      return "several_bases";
		case local_draft_recovery::git:                return "git";
		case local_draft_recovery::store:              return "store";
		}
		return "unknown";
	}

	auto open_local_draft(local_draft_store& aStore, workspace_source_port& aSource, local_draft_git_port& aGit, const std::string_view aLocation,
						  const std::optional<std::string>& aContext, core::local_draft_id aNewId, const std::int64_t aNow, const std::stop_token aStop)
		-> std::expected<local_draft_open_result, local_draft_open_error>
	{
		auto drafts = aStore.list();
		if (!drafts) {
			auto discovered = discover_local_draft(aSource, aGit, aLocation, std::nullopt, aStop);
			if (!discovered) {
				return std::unexpected{ discovered.error() };
			}
			return local_draft_open_result{ .Recovery = local_draft_recovery::store, .Discovery = std::move(*discovered), .Store = drafts.error() };
		}
		auto discovered = discover_local_draft(aSource, aGit, aLocation, std::nullopt, aStop);
		if (!discovered) {
			return std::unexpected{ discovered.error() };
		}
		auto  result    = local_draft_open_result{ .Discovery = std::move(*discovered) };
		auto& discovery = result.Discovery;
		if (discovery.Source != core::source_state::branch) {
			result.Recovery = recovery_for(discovery);
			return result;
		}
		const auto resolution = core::resolve_worktree(*drafts, discovery.Root, discovery.Branch);
		if (resolution.Moved) {
			result.Outcome = local_draft_open_outcome::moved;
			result.Draft   = (*drafts)[*resolution.Moved];
			return result;
		}
		const auto note = [&](core::local_draft aDraft) -> std::expected<core::local_draft, local_draft_store_error> {
			if (!aContext || aContext->empty()) {
				return aDraft;
			}
			const auto previous = aDraft.Version;
			auto       noted    = core::add_note(aDraft, previous, *aContext, { }, core::note_origin::harness, aNow);
			if (!noted) {
				return aDraft;
			}
			if (auto written = aStore.put(*noted, previous, { }); !written) {
				return std::unexpected{ written.error() };
			}
			return std::move(*noted);
		};
		if (resolution.Resume) {
			auto draft = (*drafts)[*resolution.Resume];
			// The draft's own target wins over what the remotes suggest.
			if (const auto kept = core::choose_target(discovery.Destinations, draft.Target); kept && kept->Target != (discovery.Target ? discovery.Target->Target : core::local_draft_target{ })) {
				if (auto retargeted = retarget_discovery(aSource, aGit, std::move(discovery), *kept, aStop)) {
					discovery = std::move(*retargeted);
				} else {
					return std::unexpected{ retargeted.error() };
				}
			}
			auto noted = note(std::move(draft));
			if (!noted) {
				result.Store = noted.error();
			}
			result.Outcome = local_draft_open_outcome::resumed;
			result.Draft   = noted ? std::move(*noted) : (*drafts)[*resolution.Resume];
			return result;
		}
		if (discovery.Selection) {
			result.Outcome = local_draft_open_outcome::choose_target;
			return result;
		}
		result.Recovery = recovery_for(discovery);
		if (result.Recovery != local_draft_recovery::none) {
			return result;
		}
		auto capture = capture_local_draft(aSource, aGit, discovery, { }, aNow, aStop);
		if (!capture) {
			result.Capture  = capture.error();
			result.Recovery = local_draft_recovery::git;
			return result;
		}
		auto created = core::create_local_draft(*drafts, std::move(aNewId), worktree_of(discovery), discovery.Branch, *discovery.Target,
												discovery.Chain ? discovery.Chain->Hops : std::vector<core::local_remote_hop>{ }, std::move(capture->Candidate), aNow);
		if (!created) {
			result.Recovery = local_draft_recovery::store;
			result.Store    = local_draft_store_error{ .Failure = created.error() == core::draft_refusal::drafts_full ? local_draft_store_failure::full : local_draft_store_failure::corrupt,
													   .Used    = drafts->size(),
													   .Limit   = core::maximum_local_drafts };
			return result;
		}
		if (auto written = aStore.put(*created, std::nullopt, capture->Objects); !written) {
			result.Recovery = local_draft_recovery::store;
			result.Store    = written.error();
			return result;
		}
		const auto createdId = created->Id;
		auto       noted     = note(std::move(*created));
		if (!noted) {
			result.Store = noted.error();
		}
		result.Outcome = local_draft_open_outcome::created;
		result.Draft   = noted ? std::move(*noted) : std::optional<core::local_draft>{ };
		if (!result.Draft) {
			if (auto stored = aStore.find(createdId); stored) {
				result.Draft = std::move(*stored);
			}
		}
		return result;
	}

	auto feedback_threads_of(const github_pull_request_snapshot& aSnapshot) -> std::vector<core::feedback_thread_input>
	{
		auto threads = std::vector<core::feedback_thread_input>{ };
		if (aSnapshot.ReviewThreadsAvailability != application::github_collection_availability::available) {
			return threads;
		}
		for (const auto& thread : aSnapshot.ReviewThreads) {
			auto input = core::feedback_thread_input{ .Id           = std::string{ thread.Thread.value() },
													  .Path         = thread.Path,
													  .Line         = thread.Line,
													  .OriginalLine = thread.OriginalLine,
													  .LeftSide     = thread.DiffSide == application::github_diff_side::left,
													  .FileLevel    = thread.Subject == application::github_review_thread_subject::file,
													  .Resolved     = thread.Resolved,
													  .Outdated     = thread.Outdated };
			if (!thread.Comments.empty()) {
				// The lines the first comment was written on.
				input.OriginalCommit    = thread.Comments.front().Observation.OriginalCommit;
				input.OriginalStartLine = thread.Comments.front().Observation.OriginalStartLine;
			}
			for (const auto& comment : thread.Comments) {
				// [[BPR-2665]] The review each comment was submitted with, so a
				// review whose conversations are all resolved is settled.
				input.Posts.push_back({ .Id      = std::string{ comment.Comment.value() },
										.Author  = comment.Author ? comment.Author->Login : std::string{ },
										.Body    = comment.Body,
										.Deleted = comment.Deleted,
										.Review  = comment.Observation.ReviewNode });
			}
			threads.push_back(std::move(input));
		}
		return threads;
	}
	auto feedback_source_of(const github_pull_request_snapshot& aSnapshot, std::string aHost, const pull_request_overview_projection* aOverview) -> core::feedback_source
	{
		const auto& snapshot = aSnapshot;
		auto        source   = core::feedback_source{
			.Host        = std::move(aHost),
			.Repository  = snapshot.Repository.Owner + "/" + snapshot.Repository.Name,
			.Number      = snapshot.PullRequest.Number.value(),
			.Viewer      = snapshot.Viewer.Login,
			.Head        = std::string{ snapshot.PullRequest.HeadOid.value() },
			.ThreadsRead = snapshot.ReviewThreadsAvailability == application::github_collection_availability::available,
			.Threads     = feedback_threads_of(snapshot),
		};
		for (const auto& review : snapshot.Reviews) {
			const auto kind = review.State == application::github_review_state::changes_requested ? core::feedback_review_kind::changes_requested
				: review.State == application::github_review_state::commented                     ? core::feedback_review_kind::commented
																								  : core::feedback_review_kind::other;
			source.Reviews.push_back({ .Id = std::string{ review.Review.value() }, .Author = review.Author ? review.Author->Login : std::string{ }, .Body = review.Body, .Kind = kind });
		}
		// The checks as the Overview judged them: requiredness from the
		// branch's policy, the commit each ran on.
		if (aOverview != nullptr) {
			for (const auto& row : aOverview->CheckRows) {
				source.Checks.push_back(
					{ .Name = row.Name, .Run = row.Identity, .Commit = row.Commit, .Required = row.Requirement.starts_with("Required"), .Failed = row.Failed });
			}
		}
		return source;
	}
	auto prepare_babysat_feedback(local_draft_store& aStore, const core::pull_request_ref& aRef, const core::feedback_source& aSource, std::string aInstructions, std::string aVersion) -> std::optional<babysat_feedback_question>
	{
		const auto draft = babysat_feedback_draft(aStore, aRef);
		if (!draft || !draft->Association || !core::feedback_belongs_to(aSource, *draft->Association)) {
			return std::nullopt;
		}
		const auto* candidate = core::latest_candidate(*draft);
		auto        brief     = core::brief_feedback_evaluation(aSource, core::select_feedback_items(aSource, draft->Feedback), { });
		if (!candidate || !brief) {
			return std::nullopt;
		}
		const auto files    = read_candidate_files(aStore, *candidate, { }, { }, { }, question_read_budget);
		const auto question = core::local_question{ .Thread = std::string{ core::local_feedback_thread }, .Text = std::move(brief->Question), .Instructions = with_flow_contract(core::flow_prompt::local_feedback_evaluate, std::move(aInstructions)), .Version = std::move(aVersion), .Data = std::move(brief->Data), .AcceptsProposals = false };
		auto       request  = core::compose_local_request(*draft, question, nullptr, files);
		if (!request) {
			return std::nullopt;
		}
		return babysat_feedback_question{ .Request = std::move(*request), .Binding = { .Draft = draft->Id.Value, .Candidate = candidate->Ordinal, .Asked = std::move(brief->Asked) } };
	}

	struct local_draft_workbench::implementation : std::enable_shared_from_this<implementation>
	{
		implementation(std::function<std::unique_ptr<local_draft_store>()> aStore, workspace_source_port& aSource, local_draft_git_factory aGit, effect_executor& aEffects,
					   decision_executor& aDecisions, local_draft_workbench_port& aPort, const std::array<std::uint8_t, 32>& aSeed, std::function<std::int64_t()> aNow,
					   std::shared_ptr<diff_line_matcher_port> aMatcher)
			: StoreFactory{ std::move(aStore) }
			, Source{ aSource }
			, GitFactory{ std::move(aGit) }
			, Effects{ aEffects }
			, Decisions{ aDecisions }
			, Port{ aPort }
			, Now{ std::move(aNow) }
			, Matcher{ std::move(aMatcher) }
			, Random{ seeded(aSeed) }
		{
		}

		/// RFC-BPR-0124 ([[BPR-2112]]). Each effect waits for its running
		/// step to reach the store, including the prefix already completed.
		void write_response(core::feedback_response_record aRecord, std::function<void(bool)> aSaved)
		{
			if (!Projection.Draft || Projection.Draft->FeedbackResponse == aRecord) {
				if (aSaved) {
					aSaved(Projection.Draft.has_value());
				}
				return;
			}
			auto changed = core::record_feedback_response(*Projection.Draft, Projection.Draft->Version, std::move(aRecord), Now());
			if (!changed) {
				if (aSaved) {
					aSaved(false);
				}
				return;
			}
			write(std::move(changed), { }, std::move(aSaved));
		}

		// --- effect lane ---------------------------------------------------

		[[nodiscard]] auto store() -> local_draft_store*
		{
			if (!Store && StoreFactory) {
				Store = StoreFactory();
			}
			return Store.get();
		}

		[[nodiscard]] auto git(const std::stop_token aStop) -> std::expected<local_draft_git_port*, publication_git_error>
		{
			if (!Git) {
				if (!GitFactory) {
					return std::unexpected{ publication_git_error{ .Failure = publication_git_failure::unavailable } };
				}
				auto made = GitFactory(aStop);
				if (!made) {
					return std::unexpected{ made.error() };
				}
				Git = std::move(*made);
			}
			return Git.get();
		}

		[[nodiscard]] auto new_id() -> core::local_draft_id
		{
			auto bytes = std::array<std::uint8_t, 16>{ };
			for (auto& byte : bytes) {
				byte = static_cast<std::uint8_t>(Random() & 0xFFU);
			}
			return { core::lower_hex(bytes) };
		}

		// --- lanes ---------------------------------------------------------

		template <typename TEffect, typename TThen>
		void run(TEffect aEffect, TThen aThen)
		{
			if (Stopped) {
				return;
			}
			auto self       = shared_from_this();
			auto generation = Generation;
			++Pending;
			Projection.Busy = true;
			Effects.post([self, effect = std::move(aEffect), then = std::move(aThen), generation]() mutable {
				auto result = [&] {
					const auto lock = std::scoped_lock{ self->EffectMutex };
					return effect(*self, self->Stop.get_token());
				}();
				self->Decisions.post([host = self, finish = std::move(then), outcome = std::move(result), generation]() mutable {
					--host->Pending;
					if (host->Stopped) {
						return;
					}
					host->Projection.Busy = host->Pending > 0U;
					if (generation != host->Generation) {
						host->publish();
						return;
					}
					finish(*host, std::move(outcome));
				});
			});
		}

		std::vector<core::babysat_preparation_run> PreparedFeedback;

		[[nodiscard]] auto feedback_draft() const -> core::local_draft
		{
			auto draft = *Projection.Draft;
			if (auto evaluation = core::babysat_evaluation(draft, PreparedFeedback)) {
				draft.Evaluation = std::move(evaluation->Evaluation);
			}
			return draft;
		}
		/// [[BPR-2629]]. GitHub's branch was compared with one candidate. A
		/// newer one was not checked, so what that read said (the branch is on
		/// GitHub, the push to run, the refusal) no longer stands.
		void forget_check_of_earlier_candidate()
		{
			auto& view = Projection.Publishing;
			if (!view.Checked || !Projection.Draft) {
				return;
			}
			const auto* const latest = core::latest_candidate(*Projection.Draft);
			if ((latest == nullptr ? std::uint64_t{ 0U } : latest->Ordinal) == CheckedCandidate) {
				return;
			}
			view.Checked = false;
			view.Branch  = core::hosted_branch_state::unobserved;
			view.Push.reset();
			view.Refusal.reset();
			view.Existing.reset();
			view.Failure.clear();
		}

		void publish()
		{
			if (!Stopped) {
				forget_check_of_earlier_candidate();
				Projection.AgentAvailable  = AgentRunner && AgentLane != nullptr;
				Projection.ChecksAvailable = Projection.AgentAvailable && CheckCopies != nullptr;
				project_workflow();
				if (Projection.Draft && !PreparedFeedback.empty()) {
					if (auto evaluation = core::babysat_evaluation(*Projection.Draft, PreparedFeedback)) {
						auto shown              = Projection;
						shown.Draft->Evaluation = std::move(evaluation->Evaluation);
						shown.PreparedFeedback  = std::move(evaluation->Run);
						Port.publish(shown);
						return;
					}
				}
				Port.publish(Projection);
			}
		}

		// --- decision lane ------------------------------------------------

		void refresh_home()
		{
			auto self = shared_from_this();
			++HomePending;
			Effects.post([self] {
				auto home = local_draft_home_projection{ };
				{
					const auto lock   = std::scoped_lock{ self->EffectMutex };
					auto*      stored = self->store();
					auto       drafts = stored == nullptr ? local_draft_store_result<std::vector<core::local_draft>>{ std::unexpected{ local_draft_store_error{ } } } : stored->list();
					if (!drafts) {
						home.Unavailable = true;
					} else {
						for (const auto index : core::drafts_in_preparation(*drafts)) {
							const auto& draft = (*drafts)[index];
							home.InPreparation.push_back({ .Id         = draft.Id,
														   .Title      = draft.Title,
														   .Repository = draft.Target.Target.Repository.Owner + "/" + draft.Target.Target.Repository.Name,
														   .Branch     = draft.Branch,
														   .Updated    = draft.Updated,
														   .Shown      = core::decide_preparation_row(draft) });
						}
						// [[BPR-2550]]. The pull requests' own tours kept here,
						// read only when a draft is associated with one.
						auto tours   = std::unique_ptr<review_tour_store>{ };
						auto targets = std::vector<tour_saved_target>{ };
						if (self->PullRequestTours && std::ranges::any_of(*drafts, [](const core::local_draft& aDraft) { return aDraft.Association.has_value(); })) {
							tours = self->PullRequestTours();
							if (tours) {
								auto listed = tours->targets(self->Stop.get_token());
								targets     = listed ? std::move(*listed) : std::vector<tour_saved_target>{ };
							}
						}
						for (const auto& draft : *drafts) {
							if (draft.Association) {
								const auto& association = *draft.Association;
								auto        standings   = std::vector<core::pull_request_tour_standing>{ };
								for (const auto& target : targets) {
									if (target.Number.value() != association.Number || !same_name(target.Hostname, association.Host) || !same_name(target.Repository.Owner, association.Owner)
										|| !same_name(target.Repository.Name, association.Name)) {
										continue;
									}
									if (auto loaded = tours->load(target.Owner, target.Draft, self->Stop.get_token()); loaded && *loaded) {
										standings.push_back(core::tour_standing(**loaded));
									}
								}
								home.Marks.push_back({ .Id             = draft.Id,
													   .Host           = association.Host,
													   .Owner          = association.Owner,
													   .Name           = association.Name,
													   .Number         = association.Number,
													   .Location       = draft.Worktree.Location,
													   .Branch         = draft.Branch,
													   .Unpublished    = core::decide_draft_unpublished(draft, standings),
													   .AssociatedOnly = core::draft_associated_only(draft) });
							}
						}
					}
				}
				self->Decisions.post([host = self, rows = std::move(home)]() mutable {
					--host->HomePending;
					if (host->Stopped) {
						return;
					}
					host->Home = std::move(rows);
					host->Port.publish(host->Home);
				});
			});
		}

		/// Shows what one open or resume found.
		void show(local_draft_open_result aResult)
		{
			PendingHistory.reset();
			auto& view    = Projection;
			view.Stage    = local_draft_stage::open;
			view.Outcome  = aResult.Outcome;
			view.Recovery = aResult.Recovery;
			view.Store    = aResult.Store;
			view.Capture  = aResult.Capture;
			view.Git      = aResult.Discovery.Git;
			view.Location = aResult.Discovery.Root.Location.empty() ? view.Location : aResult.Discovery.Root.Location;
			view.Draft    = std::move(aResult.Draft);
			view.File.reset();
			observe(std::move(aResult.Discovery));
			const auto* latest = view.Draft ? core::latest_candidate(*view.Draft) : nullptr;
			view.Shown         = latest == nullptr ? 0U : latest->Ordinal;
			view.Included      = latest == nullptr ? std::vector<std::string>{ } : still_listed(latest->Included, view.Working);
			update_refresh();
			Projection.Publishing.AccountAvailable = account().has_value();
			project_plan();
			publish();
			open_first_file();
			refresh_home();
			settle_after_restart();
		}

		/// Takes a new observation of the worktree into the view.
		void observe(local_draft_discovery aDiscovery)
		{
			auto& view              = Projection;
			view.Branch             = aDiscovery.Branch;
			view.Source             = aDiscovery.Source;
			view.Target             = aDiscovery.Target;
			view.Chain              = aDiscovery.Chain ? aDiscovery.Chain->Hops : std::vector<core::local_remote_hop>{ };
			view.ChainRefusal       = aDiscovery.ChainRefusal;
			view.Selection          = aDiscovery.Selection;
			view.Head               = aDiscovery.Head;
			view.TargetTip          = aDiscovery.TargetTip;
			view.Comparison         = aDiscovery.Comparison;
			view.Working            = aDiscovery.Working;
			view.ScanIncomplete     = aDiscovery.ScanIncomplete;
			view.FilteredUncompared = aDiscovery.FilteredUncompared;
			view.Match              = view.Draft ? core::match_worktree(*view.Draft, aDiscovery.Root, aDiscovery.Branch) : core::worktree_match::same;
			Discovery               = std::move(aDiscovery);
		}

		void update_refresh()
		{
			auto&       view    = Projection;
			const auto* latest  = view.Draft ? core::latest_candidate(*view.Draft) : nullptr;
			view.RefreshOffered = latest != nullptr && Discovery && view.Match == core::worktree_match::same && differs(*latest, *Discovery, view.Included);
		}

		void open_first_file()
		{
			const auto* shown = shown_candidate();
			if (shown != nullptr && !shown->Changes.empty()) {
				open_file(shown->Changes.front().Path);
			}
		}

		[[nodiscard]] auto shown_candidate() const -> const core::local_draft_candidate*
		{
			return Projection.Draft ? find_candidate(*Projection.Draft, Projection.Shown) : nullptr;
		}

		void open_location(std::string aLocation, std::optional<std::string> aContext)
		{
			++Generation;
			Projection = { };
			// [[BPR-2634]]. Another draft's request is out of force.
			Suggestions.Pending.reset();
			Projection.Stage    = local_draft_stage::opening;
			Projection.Location = aLocation;
			Discovery.reset();
			publish();
			run(
				[location = std::move(aLocation), context = std::move(aContext)](implementation& aSelf, const std::stop_token aStop)
					-> std::expected<local_draft_open_result, local_draft_open_error> {
					auto* stored = aSelf.store();
					auto  reader = aSelf.git(aStop);
					if (stored == nullptr || !reader) {
						auto failure = local_draft_open_result{ .Recovery = stored == nullptr ? local_draft_recovery::store : local_draft_recovery::git };
						if (stored == nullptr) {
							failure.Store = local_draft_store_error{ };
						}
						if (!reader) {
							failure.Discovery.Git = reader.error();
						}
						return failure;
					}
					return open_local_draft(*stored, aSelf.Source, **reader, location, context, aSelf.new_id(), aSelf.Now(), aStop);
				},
				[](implementation& aSelf, std::expected<local_draft_open_result, local_draft_open_error> aResult) {
					if (!aResult) {
						aSelf.Projection.Stage    = local_draft_stage::open;
						aSelf.Projection.Recovery = recovery_for(aResult.error());
						aSelf.publish();
						return;
					}
					aSelf.show(std::move(*aResult));
				});
		}

		void resume(core::local_draft_id aId, std::optional<local_draft_discovery> aObserved)
		{
			++Generation;
			Projection = { };
			Suggestions.Pending.reset();
			Projection.Stage = local_draft_stage::opening;
			Discovery.reset();
			publish();
			run(
				[id = std::move(aId), observed = std::move(aObserved)](implementation& aSelf, const std::stop_token aStop) mutable -> local_draft_open_result {
					auto  result = local_draft_open_result{ .Outcome = local_draft_open_outcome::resumed };
					auto* stored = aSelf.store();
					if (stored == nullptr) {
						result.Recovery = local_draft_recovery::store;
						result.Store    = local_draft_store_error{ };
						return result;
					}
					auto draft = stored->find(id);
					if (!draft) {
						result.Recovery = local_draft_recovery::store;
						result.Store    = draft.error();
						return result;
					}
					result.Draft = *draft;
					// [[BPR-2593]]. The worktree was just read for this draft
					// (accepting it as a pull request's): not read again. Its
					// comparison is for the draft's target, which it keeps as
					// reading it again with that target would.
					if (observed && worktree_of(*observed) == draft->Worktree && observed->Target && observed->Target->Target == draft->Target.Target) {
						result.Discovery        = std::move(*observed);
						result.Discovery.Target = draft->Target;
						result.Discovery.Selection.reset();
						return result;
					}
					auto reader = aSelf.git(aStop);
					if (!reader) {
						result.Discovery.Git = reader.error();
						return result;
					}
					auto discovered = discover_local_draft(aSelf.Source, **reader, draft->Worktree.Location, draft->Target, aStop);
					if (discovered) {
						result.Discovery = std::move(*discovered);
					} else {
						result.Discovery.Root.Location = draft->Worktree.Location;
					}
					return result;
				},
				[](implementation& aSelf, local_draft_open_result aResult) {
					const auto missing = aResult.Draft && aResult.Discovery.Root.Repository == std::nullopt;
					aSelf.show(std::move(aResult));
					aSelf.Projection.WorktreeMissing = missing;
					if (missing) {
						aSelf.Projection.Match = core::worktree_match::other;
					}
					aSelf.update_refresh();
					aSelf.publish();
				});
		}

		/// Writes a changed draft: the version read is the one replaced. A
		/// lost race re-reads and shows the stored draft.
		void write(std::expected<core::local_draft, core::draft_refusal> aChanged, std::vector<local_draft_object> aObjects = { }, std::function<void(bool)> aSaved = { })
		{
			if (!aChanged || !Projection.Draft) {
				publish();
				return;
			}
			const auto previous = Projection.Draft->Version;
			run(
				[draft = std::move(*aChanged), previous, objects = std::move(aObjects)](implementation& aSelf, std::stop_token)
					-> std::pair<local_draft_store_result<void>, std::optional<core::local_draft>> {
					auto* stored = aSelf.store();
					if (stored == nullptr) {
						return { std::unexpected{ local_draft_store_error{ } }, std::nullopt };
					}
					auto written = stored->put(draft, previous, objects);
					if (written) {
						return { written, draft };
					}
					auto current = stored->find(draft.Id);
					return { written, current ? std::optional{ std::move(*current) } : std::nullopt };
				},
				[saved = std::move(aSaved)](implementation& aSelf, std::pair<local_draft_store_result<void>, std::optional<core::local_draft>> aResult) {
					const auto kept = aResult.first.has_value();
					aSelf.stored(std::move(aResult));
					if (saved) {
						saved(kept);
					}
				});
		}

		/// What a write left in the store, shown.
		void stored(std::pair<local_draft_store_result<void>, std::optional<core::local_draft>> aResult)
		{
			Projection.Reread = !aResult.first && aResult.first.error().Failure == local_draft_store_failure::stale;
			Projection.Store  = aResult.first ? std::nullopt : std::optional{ aResult.first.error() };
			if (aResult.second) {
				Projection.Draft = std::move(aResult.second);
				if (const auto* latest = core::latest_candidate(*Projection.Draft); latest != nullptr && aResult.first) {
					if (Projection.Shown != latest->Ordinal) {
						Projection.Shown = latest->Ordinal;
						Projection.File.reset();
					}
				}
			}
			update_refresh();
			project_plan();
			publish();
			if (!Projection.File) {
				open_first_file();
			}
			refresh_home();
		}

		// --- RFC-BPR-0112: optional workflows -------------------------------

		[[nodiscard]] auto profile_workflow(const std::string_view aId) const -> const core::local_workflow*
		{
			const auto found = std::ranges::find_if(WorkflowProfile.Workflows, [aId](const core::local_workflow& aWorkflow) { return aWorkflow.Workflow.PortableId == aId; });
			return found == WorkflowProfile.Workflows.end() ? nullptr : &*found;
		}

		/// The Workflow area from the draft and the profile's bindings.
		void project_workflow()
		{
			auto& view    = Projection.Workflow;
			auto  refusal = view.Refusal;
			auto  failure = std::move(view.Failure);
			view          = local_draft_workflow_view{ .Refusal = refusal, .Failure = std::move(failure) };
			for (const auto& workflow : WorkflowProfile.Workflows) {
				view.Available.push_back({ .Id = workflow.Workflow.PortableId, .Name = workflow.Workflow.Name, .Origin = workflow.Workflow.Origin });
			}
			if (!Projection.Draft || !Projection.Draft->Workflow) {
				return;
			}
			const auto& selected = *Projection.Draft->Workflow;
			const auto* local    = profile_workflow(selected.Workflow.PortableId);
			view.UpdateAvailable = local != nullptr && core::workflow_revision(local->Workflow) != selected.Revision;
			for (const auto& action : selected.Workflow.Actions) {
				auto        item    = local_draft_workflow_action_view{ .Action = action };
				const auto* program = local == nullptr ? nullptr : core::bound_program(*local, action.Id);
				const auto* agent   = local == nullptr ? nullptr : core::bound_agent(*local, action.Id);
				item.AgentName      = agent == nullptr ? std::string{ } : agent->AgentName;
				if (local == nullptr) {
					item.Prerequisite = action.Binding == core::workflow_binding::agent ? core::workflow_prerequisite::agent_missing : core::workflow_prerequisite::program_unbound;
				} else {
					item.Prerequisite = core::action_prerequisite(*local, action, program != nullptr && std::ranges::contains(WorkflowProfile.Programs, program->Program),
																  agent != nullptr && std::ranges::contains(WorkflowProfile.Agents, agent->AgentName));
				}
				if (const auto* record = core::find_record(selected, action.Id); record != nullptr) {
					item.Record = *record;
					if (record->Invocation != 0U && Exchange != nullptr && action.Binding == core::workflow_binding::command) {
						const auto paths  = Exchange->locate(Projection.Draft->Id.Value, record->Invocation);
						item.RequestPath  = paths.Request;
						item.ResponsePath = paths.Response;
						if (program != nullptr) {
							item.Command     = core::workflow_command(program->Program, action.Arguments, paths.Request, paths.Response);
							item.CommandLine = core::shell_line(item.Command);
						}
					}
				}
				view.Actions.push_back(std::move(item));
			}
			view.Checks = core::required_checks(*Projection.Draft);
		}

		void reload_workflows()
		{
			if (!WorkflowSource) {
				return;
			}
			auto self = shared_from_this();
			++WorkflowPending;
			Effects.post([self, source = WorkflowSource] {
				auto profile = source();
				self->Decisions.post([host = self, read = std::move(profile)]() mutable {
					--host->WorkflowPending;
					if (host->Stopped) {
						return;
					}
					host->WorkflowProfile = std::move(read);
					host->publish();
				});
			});
		}

		/// Writes a workflow transition and, for a handoff, the action's request file.
		void commit_workflow(std::expected<core::local_draft, core::workflow_refusal> aChanged, std::string aRequest = { })
		{
			if (!Projection.Draft) {
				return;
			}
			if (!aChanged) {
				Projection.Workflow.Refusal = aChanged.error();
				publish();
				return;
			}
			Projection.Workflow.Refusal.reset();
			Projection.Workflow.Failure.clear();
			struct written
			{
				std::pair<local_draft_store_result<void>, std::optional<core::local_draft>> Stored;
				bool                                                                        RequestFailed = false;
			};
			const auto previous = Projection.Draft->Version;
			run(
				[draft = std::move(*aChanged), previous, action = std::move(aRequest)](implementation& aSelf, std::stop_token) -> written {
					auto* stored = aSelf.store();
					if (stored == nullptr) {
						return { .Stored = { std::unexpected{ local_draft_store_error{ } }, std::nullopt } };
					}
					auto put = stored->put(draft, previous, { });
					if (!put) {
						auto current = stored->find(draft.Id);
						return { .Stored = { put, current ? std::optional{ std::move(*current) } : std::nullopt } };
					}
					auto out = written{ .Stored = { put, draft } };
					if (!action.empty()) {
						const auto* record = core::find_record(*draft.Workflow, action);
						const auto  bytes  = core::encode_workflow_request(draft, action);
						out.RequestFailed  = aSelf.Exchange == nullptr || record == nullptr || !bytes
							|| !aSelf.Exchange->write_request(aSelf.Exchange->locate(draft.Id.Value, record->Invocation), *bytes);
					}
					return out;
				},
				[](implementation& aSelf, written aResult) {
					if (aResult.RequestFailed) {
						aSelf.Projection.Workflow.Failure = "The request file could not be written; hand the action off again.";
					}
					aSelf.stored(std::move(aResult.Stored));
				});
		}

		void read_answer(std::string aAction)
		{
			const auto* record = Projection.Draft && Projection.Draft->Workflow ? core::find_record(*Projection.Draft->Workflow, aAction) : nullptr;
			if (record == nullptr || record->Invocation == 0U || Exchange == nullptr) {
				Projection.Workflow.Refusal = core::workflow_refusal::state;
				publish();
				return;
			}
			const auto paths = Exchange->locate(Projection.Draft->Id.Value, record->Invocation);
			run([paths](implementation& aSelf, std::stop_token) { return aSelf.Exchange->read_response(paths, core::maximum_workflow_response_bytes); },
				[paths](implementation& aSelf, std::optional<std::string> aBytes) {
					if (!aSelf.Projection.Draft) {
						return;
					}
					if (!aBytes) {
						aSelf.Projection.Workflow.Failure = "No answer yet at " + paths.Response + ".";
						aSelf.publish();
						return;
					}
					auto response = core::decode_workflow_response(*aBytes);
					if (!response) {
						aSelf.Projection.Workflow.Failure = std::string{ core::describe(response.error()) };
						aSelf.publish();
						return;
					}
					aSelf.commit_workflow(core::admit_workflow_response(*aSelf.Projection.Draft, aSelf.Projection.Draft->Version, *response, aSelf.Now()));
				});
		}

		/// An agent action's answer, recorded on its action as the agent's
		/// own report; its proposals are the conversation's.
		[[nodiscard]] auto settle_agent_action(core::local_draft aDraft, const std::string& aAction, const bool aAnswered, const std::string& aWords) -> core::local_draft
		{
			const auto* record = aDraft.Workflow ? core::find_record(*aDraft.Workflow, aAction) : nullptr;
			if (aAction.empty() || record == nullptr) {
				return aDraft;
			}
			const auto response = core::workflow_response{ .Invocation = record->Invocation,
														   .Draft      = aDraft.Id.Value,
														   .Action     = aAction,
														   .Outcome    = aAnswered ? core::workflow_outcome::completed : core::workflow_outcome::failed,
														   .Message    = aWords.substr(0U, std::min(aWords.size(), std::size_t{ 2048U })) };
			auto       admitted = core::admit_workflow_response(aDraft, aDraft.Version, response, Now());
			return admitted ? std::move(*admitted) : std::move(aDraft);
		}

		void choose_target(core::local_draft_target aTarget)
		{
			if (!Discovery) {
				return;
			}
			const auto chosen = core::choose_target_explicitly(Discovery->Destinations, aTarget);
			if (!chosen) {
				return;
			}
			run(
				[discovery = *Discovery, target = *chosen, draft = Projection.Draft](implementation& aSelf, const std::stop_token aStop) mutable
					-> std::expected<local_draft_open_result, local_draft_open_error> {
					auto reader = aSelf.git(aStop);
					if (!reader) {
						auto failure          = local_draft_open_result{ .Recovery = local_draft_recovery::git, .Draft = std::move(draft) };
						failure.Discovery.Git = reader.error();
						return failure;
					}
					auto retargeted = retarget_discovery(aSelf.Source, **reader, std::move(discovery), target, aStop);
					if (!retargeted) {
						return std::unexpected{ retargeted.error() };
					}
					auto  result = local_draft_open_result{ .Outcome = draft ? local_draft_open_outcome::resumed : local_draft_open_outcome::created, .Discovery = std::move(*retargeted) };
					auto* stored = aSelf.store();
					if (stored == nullptr) {
						result.Recovery = local_draft_recovery::store;
						result.Store    = local_draft_store_error{ };
						result.Draft    = std::move(draft);
						return result;
					}
					if (draft) {
						auto changed = core::retarget_draft(*draft, draft->Version, target, result.Discovery.Chain ? result.Discovery.Chain->Hops : std::vector<core::local_remote_hop>{ },
															aSelf.Now());
						if (changed) {
							if (auto written = stored->put(*changed, draft->Version, { }); written) {
								draft = std::move(*changed);
							} else {
								result.Store = written.error();
							}
						}
						result.Draft = std::move(draft);
						return result;
					}
					result.Recovery = recovery_for(result.Discovery);
					if (result.Recovery != local_draft_recovery::none) {
						result.Outcome = local_draft_open_outcome::recovery;
						return result;
					}
					auto capture = capture_local_draft(aSelf.Source, **reader, result.Discovery, { }, aSelf.Now(), aStop);
					if (!capture) {
						result.Outcome  = local_draft_open_outcome::recovery;
						result.Recovery = local_draft_recovery::git;
						result.Capture  = capture.error();
						return result;
					}
					auto drafts  = stored->list();
					auto created = core::create_local_draft(drafts ? *drafts : std::vector<core::local_draft>{ }, aSelf.new_id(), worktree_of(result.Discovery), result.Discovery.Branch,
															target, result.Discovery.Chain ? result.Discovery.Chain->Hops : std::vector<core::local_remote_hop>{ },
															std::move(capture->Candidate), aSelf.Now());
					if (!created) {
						result.Outcome  = local_draft_open_outcome::recovery;
						result.Recovery = local_draft_recovery::store;
						result.Store    = local_draft_store_error{ .Failure = local_draft_store_failure::full, .Used = drafts ? drafts->size() : 0U, .Limit = core::maximum_local_drafts };
						return result;
					}
					if (auto written = stored->put(*created, std::nullopt, capture->Objects); !written) {
						result.Outcome  = local_draft_open_outcome::recovery;
						result.Recovery = local_draft_recovery::store;
						result.Store    = written.error();
						return result;
					}
					result.Draft = std::move(*created);
					return result;
				},
				[](implementation& aSelf, std::expected<local_draft_open_result, local_draft_open_error> aResult) {
					if (!aResult) {
						aSelf.Projection.Recovery = recovery_for(aResult.error());
						aSelf.publish();
						return;
					}
					aSelf.show(std::move(*aResult));
				});
		}

		void include(std::string aPath, const bool aIncluded)
		{
			auto& included = Projection.Included;
			std::erase(included, aPath);
			if (aIncluded) {
				const auto found = std::ranges::find(Projection.Working, aPath, &core::working_file::Path);
				if (found == Projection.Working.end() || found->Qualification != core::working_qualification::none) {
					publish();
					return;
				}
				included.push_back(std::move(aPath));
				std::ranges::sort(included);
			}
			update_refresh();
			publish();
		}

		void observe_saved(std::string aPath)
		{
			if (!Projection.Draft) {
				return;
			}
			run(
				[location = Projection.Draft->Worktree.Location, target = Projection.Draft->Target](implementation& aSelf, const std::stop_token aStop) -> std::optional<local_draft_discovery> {
					auto reader = aSelf.git(aStop);
					if (!reader) {
						return std::nullopt;
					}
					auto discovered = discover_local_draft(aSelf.Source, **reader, location, target, aStop);
					if (!discovered) {
						return std::nullopt;
					}
					return std::move(*discovered);
				},
				[path = std::move(aPath)](implementation& aSelf, std::optional<local_draft_discovery> aDiscovery) {
					auto& view = aSelf.Projection;
					if (aDiscovery && view.Draft) {
						// Only the observation and the selection move: the
						// candidates, notes, evidence and tour stay as they are.
						aSelf.observe(std::move(*aDiscovery));
						view.Included    = still_listed(view.Included, view.Working);
						const auto found = std::ranges::find(view.Working, path, &core::working_file::Path);
						if (found != view.Working.end() && found->Qualification == core::working_qualification::none && std::ranges::find(view.Included, path) == view.Included.end()) {
							view.Included.push_back(path);
							std::ranges::sort(view.Included);
						}
						aSelf.update_refresh();
					}
					aSelf.publish();
				});
		}

		/// [[BPR-2674]]. The worktree was read again by the author's own Git,
		/// at `aHead`. A head the latest capture is not at is read here once,
		/// and the core decides whether it is captured or offered.
		void follow(const std::optional<core::git_commit_oid>& aHead)
		{
			const auto* const latest = Projection.Draft ? core::latest_candidate(*Projection.Draft) : nullptr;
			if (latest == nullptr || !aHead || Projection.Stage != local_draft_stage::open || Projection.WorktreeMissing) {
				return;
			}
			// A question with an agent, or another read of this draft, ends
			// first; whoever saw it end asks again.
			// A history operation's result waits for the author's own Refresh,
			// which records it against the head it replaced ([[BPR-2070]]).
			if (Projection.Asking || Projection.Busy || PendingHistory) {
				return;
			}
			const auto key = std::pair{ latest->Ordinal, *aHead };
			if ((*aHead == latest->Head && !Followed) || Followed == std::optional{ key }) {
				return;
			}
			// Back at the capture's head (a commit undone): read once more,
			// so the offer goes, and then nothing until the head moves again.
			Followed = *aHead == latest->Head ? std::nullopt : std::optional{ key };
			refresh(false);
		}

		void refresh(const bool aPressed = true)
		{
			if (!Projection.Draft) {
				return;
			}
			// One read at a time: the author's press waits for a read that
			// follows the worktree, so neither finds the draft moved by the other.
			const auto following = Following == std::optional{ Generation };
			if (following) {
				if (aPressed) {
					PressedWaiting = Generation;
				}
				return;
			}
			if (!aPressed) {
				Following = Generation;
			}
			struct refreshed
			{
				local_draft_open_result Result;
				/// A successor was captured and stored.
				bool Captured = false;
			};
			// The file in front stays in front across a successor that still changes it.
			auto shownPath = Projection.File ? Projection.File->Path : std::string{ };
			run(
				[draft = *Projection.Draft, included = Projection.Included, history = aPressed ? std::exchange(PendingHistory, std::nullopt) : PendingHistory, engaged = Projection.Asking,
				 aPressed](implementation& aSelf, const std::stop_token aStop) -> refreshed {
					auto  out    = refreshed{ .Result = local_draft_open_result{ .Outcome = local_draft_open_outcome::resumed, .Draft = draft } };
					auto& result = out.Result;
					auto  reader = aSelf.git(aStop);
					auto* stored = aSelf.store();
					if (!reader || stored == nullptr) {
						result.Recovery = !reader ? local_draft_recovery::git : local_draft_recovery::store;
						if (!reader) {
							result.Discovery.Git = reader.error();
						}
						return out;
					}
					auto discovered = discover_local_draft(aSelf.Source, **reader, draft.Worktree.Location, draft.Target, aStop);
					if (!discovered) {
						result.Discovery.Root.Location = draft.Worktree.Location;
						result.Recovery                = recovery_for(discovered.error());
						return out;
					}
					result.Discovery = std::move(*discovered);
					// Another branch, worktree or location records nothing.
					if (core::match_worktree(draft, result.Discovery.Root, result.Discovery.Branch) != core::worktree_match::same) {
						return out;
					}
					result.Recovery = recovery_for(result.Discovery);
					if (result.Recovery != local_draft_recovery::none) {
						return out;
					}
					const auto kept = still_listed(included, result.Discovery.Working);
					// [[BPR-2674]]. The core decides whether this read is
					// captured: the author's Refresh always, a pull request's
					// worktree without a press, and otherwise it is offered.
					const auto* const latest = core::latest_candidate(draft);
					const auto        follow = core::decide_candidate_follow({ .OnGitHub        = core::draft_on_github(draft),
																			   .SameWorktree    = true,
																			   .Differs         = latest == nullptr || differs(*latest, result.Discovery, kept),
																			   .WorkingSelected = !kept.empty(),
																			   .Engaged         = engaged,
																			   .Pressed         = aPressed });
					// A press with nothing new to capture keeps what it has: the
					// window's Refresh is pressed often, and a draft holds few captures.
					if (follow != core::candidate_follow::capture && !(aPressed && history)) {
						return out;
					}
					auto capture = capture_local_draft(aSelf.Source, **reader, result.Discovery, kept, aSelf.Now(), aStop);
					if (!capture) {
						result.Capture = capture.error();
						return out;
					}
					// The author may have selected working files since the run.
					// Explicit additions always belong to a successor.
					const auto applyHistory = history && kept.empty();
					auto       next         = applyHistory ? core::capture_history(draft, *history, std::move(capture->Candidate), aSelf.Now()) : core::add_candidate(draft, draft.Version, std::move(capture->Candidate), aSelf.Now());
					if (!next) {
						if (applyHistory && next.error() == core::draft_refusal::stale) {
							result.Store = local_draft_store_error{ .Failure = local_draft_store_failure::stale };
						}
						if (next.error() == core::draft_refusal::candidates_full) {
							result.Store = local_draft_store_error{ .Failure = local_draft_store_failure::full, .Used = draft.Candidates.size(), .Limit = core::maximum_local_draft_candidates };
						}
						return out;
					}
					// RFC-BPR-0110: every stop's lines on the successor, from its
					// captured bytes; the stops' own bindings never move.
					if ((!applyHistory || !history->SameMaterial) && !next->Preparation.Tour.Stops.empty()) {
						auto paths = std::vector<std::string>{ };
						for (const auto& stop : next->Preparation.Tour.Stops) {
							paths.push_back(stop.Source.Path);
						}
						const auto readings = read_candidate_files(*stored, next->Candidates.back(), paths, capture->Objects, { }, core::maximum_local_draft_candidate_bytes);
						*next               = core::carry_local_tour(*next, readings);
					}
					if (auto written = stored->put(*next, draft.Version, capture->Objects); !written) {
						result.Store = written.error();
						if (auto current = stored->find(draft.Id)) {
							result.Draft = std::move(*current);
						}
						return out;
					}
					result.Draft = std::move(*next);
					out.Captured = true;
					return out;
				},
				[aPressed, front = std::move(shownPath)](implementation& aSelf, refreshed aDone) {
					auto& aResult = aDone.Result;
					auto& view    = aSelf.Projection;
					if (!aPressed) {
						aSelf.Following.reset();
					}
					// A read that captured nothing and was not the author's
					// press leaves the draft, the capture shown and the
					// selection as they are: only the observation moves.
					if (!aPressed && !aDone.Captured) {
						if (view.Draft && aResult.Draft && view.Draft->Id == aResult.Draft->Id && aResult.Discovery.Root.Repository) {
							view.Git = aResult.Discovery.Git;
							aSelf.observe(std::move(aResult.Discovery));
							view.Included = still_listed(view.Included, view.Working);
							aSelf.update_refresh();
						}
						aSelf.publish();
						if (std::exchange(aSelf.PressedWaiting, std::nullopt) == std::optional{ aSelf.Generation }) {
							aSelf.refresh(true);
						}
						return;
					}
					if (aDone.Captured) {
						aSelf.PendingHistory.reset();
						aSelf.Followed.reset();
					}
					// A press that waited for this read is answered by it.
					aSelf.PressedWaiting.reset();
					view.Reread    = aResult.Store && aResult.Store->Failure == local_draft_store_failure::stale;
					view.Store     = aResult.Store;
					view.Capture   = aResult.Capture;
					view.Recovery  = aResult.Recovery;
					view.Git       = aResult.Discovery.Git;
					const auto old = view.Shown;
					view.Draft     = std::move(aResult.Draft);
					aSelf.observe(std::move(aResult.Discovery));
					const auto* latest = view.Draft ? core::latest_candidate(*view.Draft) : nullptr;
					view.Shown         = latest == nullptr ? 0U : latest->Ordinal;
					if (latest != nullptr) {
						view.Included = still_listed(latest->Included, view.Working);
					}
					aSelf.update_refresh();
					if (old != view.Shown) {
						view.File.reset();
					}
					aSelf.publish();
					if (!view.File) {
						// [[BPR-2674]]. The file that was in front, when the
						// successor still changes it: an open diff is read
						// again where the author is, not swapped for the first.
						const auto still = latest != nullptr && !front.empty() && std::ranges::find(latest->Changes, front, &core::draft_path_change::Path) != latest->Changes.end();
						if (still) {
							aSelf.open_file(front);
						} else {
							aSelf.open_first_file();
						}
					}
					aSelf.refresh_home();
				});
		}

		void open_file(std::string aPath)
		{
			const auto* shown = shown_candidate();
			if (shown == nullptr) {
				return;
			}
			const auto change = std::ranges::find(shown->Changes, aPath, &core::draft_path_change::Path);
			if (change == shown->Changes.end()) {
				return;
			}
			Projection.File = local_draft_file_view{ .Path = aPath, .Change = change->Change, .Status = review_material_status::failure };
			publish();
			run(
				[wanted = *change, draft = Projection.Draft->Id, ordinal = shown->Ordinal, sequence = ++PresentSequence](implementation& aSelf, const std::stop_token aStop) -> local_draft_file_view {
					auto  view   = local_draft_file_view{ .Path = wanted.Path, .Change = wanted.Change };
					auto* stored = aSelf.store();
					if (stored == nullptr) {
						return view;
					}
					const auto side = [&](const std::optional<core::draft_side>& aSide) -> std::optional<std::vector<std::uint8_t>> {
						if (!aSide) {
							return std::vector<std::uint8_t>{ };
						}
						auto bytes = stored->object(aSide->Object);
						if (!bytes) {
							return std::nullopt;
						}
						return std::move(*bytes);
					};
					const auto left  = side(wanted.Left);
					const auto right = side(wanted.Right);
					if (!left || !right) {
						view.Status = review_material_status::missing;
						return view;
					}
					const auto options = core::diff_options{ };
					const auto key     = core::local_draft_file_comparison(draft, ordinal, wanted.Path, wanted.Left ? std::optional{ wanted.Left->Object } : std::nullopt,
																		   wanted.Right ? std::optional{ wanted.Right->Object } : std::nullopt, options);
					if (!key || !aSelf.Matcher) {
						view.Status = review_material_status::failure;
						return view;
					}
					auto check    = stop_token_check{ aStop };
					auto matching = abandonable_diff_line_matching{ aSelf.Matcher, aStop };
					auto run      = core::compute_material_diff(
						{ .Key        = *key,
						  .Options    = options,
						  .LeftBytes  = wanted.Left ? std::optional{ std::span<const std::uint8_t>{ *left } } : std::nullopt,
						  .RightBytes = wanted.Right ? std::optional{ std::span<const std::uint8_t>{ *right } } : std::nullopt,
						  .Limits     = core::diff_compute_limits{ } },
						core::diff_compute_control{ .Stop = &check }, matching);
					if (!run.Outcome.has_value() || aStop.stop_requested()) {
						view.Status = review_material_status::cancelled;
						return view;
					}
					view.Reason = run.Outcome->Reason;
					if (run.Outcome->Result) {
						view.Rows = core::diff_rows(*run.Outcome->Result);
					}
					// The window's diff viewer shows the same two sides.
					const auto subject = draft.Value + "#candidate-" + std::to_string(ordinal);
					if (auto presented = present_local_comparison(subject, wanted.Path, wanted.Left ? std::optional{ std::span<const std::uint8_t>{ *left } } : std::nullopt,
																  wanted.Right ? std::optional{ std::span<const std::uint8_t>{ *right } } : std::nullopt, aSelf.Matcher, sequence, aStop)) {
						view.Presented = std::make_shared<const local_presentation>(std::move(*presented));
					}
					view.Status = review_material_status::available;
					return view;
				},
				[](implementation& aSelf, local_draft_file_view aView) {
					if (aSelf.Projection.File && aSelf.Projection.File->Path == aView.Path) {
						aSelf.Projection.File = std::move(aView);
						aSelf.publish();
					}
				});
		}

		void rebind()
		{
			if (!Projection.Draft || Projection.Outcome != local_draft_open_outcome::moved || !Discovery) {
				return;
			}
			auto changed = core::rebind_draft(*Projection.Draft, Projection.Draft->Version, Discovery->Root.Location, Now());
			if (!changed) {
				return;
			}
			const auto id = changed->Id;
			run(
				[draft = std::move(*changed), previous = Projection.Draft->Version](implementation& aSelf, std::stop_token) -> local_draft_store_result<void> {
					auto* stored = aSelf.store();
					return stored == nullptr ? local_draft_store_result<void>{ std::unexpected{ local_draft_store_error{ } } } : stored->put(draft, previous, { });
				},
				[id](implementation& aSelf, local_draft_store_result<void> aWritten) {
					if (!aWritten) {
						aSelf.Projection.Store = aWritten.error();
						aSelf.publish();
						return;
					}
					aSelf.resume(id, std::nullopt);
				});
		}

		void discard()
		{
			if (!Projection.Draft) {
				return;
			}
			run(
				[id = Projection.Draft->Id](implementation& aSelf, std::stop_token) -> local_draft_store_result<void> {
					auto* stored  = aSelf.store();
					auto  removed = stored == nullptr ? local_draft_store_result<void>{ std::unexpected{ local_draft_store_error{ } } } : stored->remove(id);
					// RFC-BPR-0120. Its check copies go with it.
					if (removed && aSelf.CheckCopies != nullptr) {
						aSelf.CheckCopies->prune(id.Value, std::nullopt);
					}
					return removed;
				},
				[](implementation& aSelf, local_draft_store_result<void> aRemoved) {
					if (!aRemoved && aRemoved.error().Failure != local_draft_store_failure::missing) {
						aSelf.Projection.Store = aRemoved.error();
						aSelf.publish();
						return;
					}
					aSelf.close();
					aSelf.refresh_home();
				});
		}

		// --- RFC-BPR-0110: the description, the tour, conversations ---------

		void prepare(core::preparation_result<core::local_draft> aChanged)
		{
			if (!Projection.Draft) {
				return;
			}
			if (!aChanged) {
				Projection.PreparationRefusal = aChanged.error();
				publish();
				return;
			}
			Projection.PreparationRefusal.reset();
			write(std::expected<core::local_draft, core::draft_refusal>{ std::move(*aChanged) });
		}

		/// Reads one path of the latest candidate, then applies `aEdit` to the
		/// draft as it is then.
		template <typename TEdit>
		void with_reading(std::string aPath, TEdit aEdit)
		{
			const auto* latest = Projection.Draft ? core::latest_candidate(*Projection.Draft) : nullptr;
			if (latest == nullptr) {
				return;
			}
			run(
				[candidate = *latest, path = std::move(aPath)](implementation& aSelf, std::stop_token) -> core::local_file_reading {
					auto* stored = aSelf.store();
					if (stored == nullptr) {
						return { .Path = path };
					}
					auto only     = std::array{ path };
					auto readings = read_candidate_files(*stored, candidate, only, { }, path, core::maximum_local_draft_file_bytes);
					return readings.empty() ? core::local_file_reading{ .Path = path } : std::move(readings.front());
				},
				[edit = std::move(aEdit)](implementation& aSelf, core::local_file_reading aReading) mutable {
					if (aSelf.Projection.Draft) {
						aSelf.prepare(edit(*aSelf.Projection.Draft, aReading));
					}
				});
		}

		void ask(local_draft_question aQuestion)
		{
			const auto* latest = Projection.Draft ? core::latest_candidate(*Projection.Draft) : nullptr;
			if (latest == nullptr || Projection.Asking || !AgentRunner || AgentLane == nullptr || aQuestion.Text.empty()) {
				return;
			}
			// [[BPR-2634]]. An ask for suggestions is one request of the core's:
			// it is in force until its run ends, and only its answer is taken.
			if (aQuestion.Suggestion) {
				auto begun = core::begin_feedback_suggestions(Suggestions, *aQuestion.Suggestion, aQuestion.Evaluation);
				if (!begun) {
					return;
				}
				aQuestion.SuggestionRequest = begun->Id;
				aQuestion.Evaluation        = begun->Asked;
				Projection.Suggesting       = std::move(*begun);
			}
			Projection.Asking       = true;
			Projection.AskingThread = aQuestion.Thread;
			Projection.AskingText   = aQuestion.Text;
			Projection.AskFailure.clear();
			AskStop = std::stop_source{ };
			struct prepared
			{
				std::optional<core::local_request>        Request;
				std::vector<core::local_file_reading>     Files;
				std::optional<core::local_source_binding> Lines;
			};
			const auto first = !aQuestion.LinesPath.empty() ? aQuestion.LinesPath : std::string{ };
			// [[BPR-2138]], RFC-BPR-0101 (owner, 2026-11-12). The draft's
			// discussion is a resumed session; its first description is a
			// fresh run, unless a session it would leave out is already open.
			const auto* open       = core::current_conversation(*Projection.Draft, aQuestion.Thread, aQuestion.Agent);
			const auto  describing = aQuestion.Subject == core::local_subject::title || aQuestion.Subject == core::local_subject::description;
			const auto  fresh      = describing && Projection.Draft->Preparation.Description.Body.empty() && (open == nullptr || open->Handle.empty());
			// RFC-BPR-0123 ([[BPR-2108]]). Evaluate feedback runs on its own
			// path, resumed like the discussion: Iterate… is a further turn.
			const auto path   = fresh                                                                                     ? core::agent_run_path::local_description_first_draft
				: !aQuestion.Evaluation.empty() || !aQuestion.FeedbackCheck.empty() || !aQuestion.FeedbackReplies.empty() ? core::agent_run_path::address_feedback_run
																														  : core::agent_run_path::local_draft_discussion;
			const auto handle = fresh || open == nullptr ? std::string{ } : open->Handle;
			// [[BPR-2154]]. A discussion question is numbered: it runs on a
			// kept connection of that number, so a message can be steered
			// into it while it works. A fresh run is never kept.
			const auto number    = fresh ? std::uint64_t{ 0U } : ++AskRuns;
			Projection.AskingRun = number;
			Projection.AskingSteered.clear();
			Projection.AnsweredRun = 0U;
			Projection.AnsweredSteers.clear();
			publish();
			run(
				[draft = *Projection.Draft, candidate = *latest, question = aQuestion, first, fresh](implementation& aSelf, std::stop_token) -> prepared {
					auto  out    = prepared{ };
					auto* stored = aSelf.store();
					if (stored == nullptr) {
						return out;
					}
					auto preferred = first;
					if (preferred.empty() && question.Stop != 0U) {
						if (const auto stop = std::ranges::find(draft.Preparation.Tour.Stops, question.Stop, &core::local_tour_stop::Id); stop != draft.Preparation.Tour.Stops.end()) {
							preferred = stop->Source.Path;
						}
					}
					out.Files  = read_candidate_files(*stored, candidate, { }, { }, preferred, question_read_budget);
					auto local = core::local_question{ .Subject          = question.Subject,
													   .Thread           = question.Thread,
													   .Stop             = question.Stop,
													   .Text             = question.Text,
													   .Instructions     = question.Instructions,
													   .Version          = question.Version,
													   .Data             = question.Data,
													   .AcceptsProposals = question.AcceptsProposals };
					if (!question.LinesPath.empty()) {
						const auto file = std::ranges::find(out.Files, question.LinesPath, &core::local_file_reading::Path);
						if (file != out.Files.end() && file->Text) {
							if (auto excerpt = core::local_excerpt(*file->Text, question.FirstLine, question.LastLine)) {
								out.Lines   = core::local_source_binding{ .Candidate = candidate.Ordinal,
																		  .Path      = question.LinesPath,
																		  .FirstLine = question.FirstLine,
																		  .LastLine  = question.LastLine,
																		  .Excerpt   = std::move(*excerpt) };
								local.Lines = out.Lines;
							}
						}
					}
					out.Request = core::compose_local_request(draft, local, fresh ? nullptr : core::current_conversation(draft, question.Thread, question.Agent), out.Files);
					return out;
				},
				// Both lanes read their own copy: argument order is unspecified.
				[question = aQuestion, ordinal = latest->Ordinal, path, handle, number](implementation& aSelf, prepared aPrepared) mutable {
					auto& view = aSelf.Projection;
					if (!aPrepared.Request) {
						static_cast<void>(aSelf.end_suggestions(question));
						view.Asking      = false;
						view.AskingRun   = 0U;
						view.AnsweredRun = number;
						view.AskFailure  = "This question and its instructions are longer than one request can carry.";
						aSelf.publish();
						return;
					}
					view.Coverage = local_draft_request_coverage{ .FilesSent  = aPrepared.Request->FilesSent,
																  .FilesTotal = aPrepared.Request->FilesTotal,
																  .Replayed   = aPrepared.Request->Replayed,
																  .Omitted    = aPrepared.Request->Omitted };
					aSelf.publish();
					auto owner = aSelf.shared_from_this();
					auto made  = local_draft_agent_run{ .Agent        = question.Agent,
														.AgentName    = question.AgentName,
														.Profile      = question.Profile,
														.Prompt       = std::move(aPrepared.Request->Text),
														.Instructions = std::move(aPrepared.Request->Instructions),
														.Path         = path,
														.Handle       = aPrepared.Request->Resumed ? handle : std::string{ },
														.Draft        = view.Draft ? view.Draft->Id.Value : std::string{ },
														.Run          = number,
														.Delivery     = question.Delivery };
					// [[BPR-2154]] (look queue-tour-v002). A message steered
					// into the question shows on its turn as it goes in, not
					// once the answer comes.
					made.Steered = [owner, number](core::agent_steered_message aMessage) {
						owner->Decisions.post([host = owner, number, message = std::move(aMessage)]() mutable {
							auto& asking = host->Projection;
							if (host->Stopped || !asking.Asking || asking.AskingRun != number || asking.AskingSteered.size() >= core::maximum_steers_per_run) {
								return;
							}
							asking.AskingSteered.push_back(std::move(message));
							host->publish();
						});
					};
					++aSelf.AgentPending;
					aSelf.AgentLane->post([owner, asked = aSelf.Generation, ordinal, launch = std::move(made), sent = std::move(question), read = std::move(aPrepared.Files),
										   runner = aSelf.AgentRunner, stop = aSelf.AskStop.get_token()]() mutable {
						auto reply = runner(launch, stop);
						owner->Decisions.post([host = owner, asked, ordinal, answer = std::move(reply), posed = std::move(sent), files = std::move(read), ran = launch.Path,
											   resumed = launch.Handle, numbered = launch.Run]() mutable {
							--host->AgentPending;
							if (host->Stopped) {
								return;
							}
							host->answered(asked, ordinal, std::move(posed), std::move(files), std::move(answer), ran, resumed, numbered);
						});
					});
				});
		}

		/// [[BPR-2634]]. Ends the request a question's run was for and takes
		/// it off the projection. None for any other question, or for a
		/// request that is no longer the one in force.
		[[nodiscard]] auto end_suggestions(const local_draft_question& aQuestion) -> std::optional<core::feedback_suggestion_request>
		{
			if (aQuestion.SuggestionRequest == 0U) {
				return std::nullopt;
			}
			auto ended            = core::end_feedback_suggestions(Suggestions, aQuestion.SuggestionRequest);
			Projection.Suggesting = Suggestions.Pending;
			return ended ? std::optional{ std::move(*ended) } : std::nullopt;
		}

		void answered(const std::uint64_t aGeneration, const std::uint64_t aOrdinal, local_draft_question aQuestion, std::vector<core::local_file_reading> aFiles,
					  local_draft_agent_answer aAnswer, const core::agent_run_path aPath, const std::string& aResumed, const std::uint64_t aRun)
		{
			auto& view  = Projection;
			view.Asking = false;
			view.AskingThread.clear();
			view.AskingText.clear();
			// [[BPR-2154]]. Whatever became of the answer, the messages
			// steered into its run are settled by how the run ended.
			view.AskingRun = 0U;
			view.AskingSteered.clear();
			view.AnsweredRun    = aRun;
			view.AnsweredSteers = aAnswer.Steered;
			const auto action   = std::exchange(PendingAgentAction, std::string{ });
			// [[BPR-2634]]. The run's request ends with it, answered or not.
			const auto suggested = end_suggestions(aQuestion);
			if (aGeneration != Generation || !view.Draft) {
				publish();
				return;
			}
			const auto* latest = core::latest_candidate(*view.Draft);
			if (latest == nullptr || latest->Ordinal != aOrdinal) {
				view.AskFailure = "The draft was refreshed while the agent answered. Ask again on this candidate.";
				publish();
				return;
			}
			if (!aAnswer.Answered && !action.empty()) {
				view.AskFailure = aAnswer.Failure.empty() ? std::string{ "The agent did not answer." } : aAnswer.Failure;
				prepare(settle_agent_action(*view.Draft, action, false, view.AskFailure));
				return;
			}
			if (!aAnswer.Answered) {
				view.AskFailure = aAnswer.Failure.empty() ? std::string{ "The agent did not answer." } : aAnswer.Failure;
				// [[BPR-2138]]. A session that could not be resumed is let go:
				// the next question starts one from this conversation's turns.
				if (const auto* open = core::current_conversation(*view.Draft, aQuestion.Thread, aQuestion.Agent); !aResumed.empty() && open != nullptr && open->Handle == aResumed) {
					if (auto cleared = core::record_handle(*view.Draft, view.Draft->Version, open->Id, { }, Now())) {
						view.AskFailure += " Ask again to start a new session from this conversation.";
						prepare(std::move(*cleared));
						return;
					}
				}
				publish();
				return;
			}
			const auto now   = Now();
			auto       asked = core::append_turn(*view.Draft, view.Draft->Version, aQuestion.Thread, aQuestion.Agent, aQuestion.AgentName,
												 core::local_turn{ .Author = true, .Subject = aQuestion.Subject, .Text = aQuestion.Text, .Brief = aQuestion.Brief }, now);
			if (!asked) {
				prepare(std::unexpected{ asked.error() });
				return;
			}
			auto [draft, conversation] = std::move(*asked);
			// [[BPR-2154]]. What was steered in is the author's too, in the
			// order it went, before the answer that read it.
			for (const auto& steered : aAnswer.Steered) {
				if (steered.Disposition == core::agent_steer_disposition::unsent || steered.Disposition == core::agent_steer_disposition::refused) {
					continue;
				}
				auto added = core::append_turn(draft, draft.Version, aQuestion.Thread, aQuestion.Agent, aQuestion.AgentName,
											   core::local_turn{ .Author = true, .Subject = aQuestion.Subject, .Text = steered.Text, .SteeredAfter = steered.AfterSteps }, now);
				if (!added) {
					break;
				}
				draft = std::move(added->first);
			}
			// RFC-BPR-0123 ([[BPR-2108]]). Evaluate feedback: the verdicts are
			// kept as the draft's evaluation, the prose as the agent's turn.
			auto evaluated = std::optional<core::feedback_evaluation_answer>{ };
			if (!aQuestion.Evaluation.empty()) {
				evaluated = core::read_feedback_evaluation(aAnswer.Text, aQuestion.Evaluation);
			}
			// RFC-BPR-0123 ([[BPR-2109]]). Check the fix: each claim is kept on
			// its item's report, the prose as the agent's turn.
			auto claims = std::optional<core::feedback_check_answer>{ };
			if (!aQuestion.FeedbackCheck.empty()) {
				claims = core::read_feedback_check(aAnswer.Text, aQuestion.FeedbackCheck);
			}
			// RFC-BPR-0123 ([[BPR-2110]]). Draft replies: the replies go to the
			// pull request's own drafts through the projection, the prose is
			// the agent's turn.
			auto replies = std::optional<core::feedback_reply_answer>{ };
			if (!aQuestion.FeedbackReplies.empty()) {
				replies                = core::read_feedback_replies(aAnswer.Text, aQuestion.FeedbackReplies);
				view.DraftedReplies    = replies->Replies;
				view.DraftedCommit     = replies->Commit;
				view.DraftedRepliesRun = aRun;
			}
			const auto parsed    = core::parse_local_answer(evaluated     ? std::string_view{ evaluated->Prose }
																: claims  ? std::string_view{ claims->Prose }
																: replies ? std::string_view{ replies->Prose }
																		  : std::string_view{ aAnswer.Text });
			auto       proposals = std::vector<std::uint64_t>{ };
			if (!parsed.Proposals.empty()) {
				auto recorded = core::record_proposals(draft, draft.Version, conversation, aOrdinal, parsed.Proposals, aFiles, aQuestion.AgentName, aQuestion.Version, now);
				if (recorded) {
					draft     = std::move(recorded->first);
					proposals = std::move(recorded->second);
				}
			}
			auto reply = core::append_turn(draft, draft.Version, aQuestion.Thread, aQuestion.Agent, aQuestion.AgentName,
										   core::local_turn{ .Author     = false,
															 .Subject    = aQuestion.Subject,
															 .Text       = parsed.Prose.size() > core::maximum_local_turn_bytes ? parsed.Prose.substr(0U, core::maximum_local_turn_bytes) : parsed.Prose,
															 .Proposals  = std::move(proposals),
															 .CostMicros = aAnswer.CostMicros },
										   now);
			if (!reply) {
				prepare(std::unexpected{ reply.error() });
				return;
			}
			if (!action.empty()) {
				reply->first = settle_agent_action(std::move(reply->first), action, true, parsed.Prose);
			}
			if (evaluated && aQuestion.Suggestion) {
				// [[BPR-2634]]. The suggestions join the evaluation: the items
				// asked about take the answer's, every other item keeps its own.
				if (suggested) {
					if (auto kept = core::record_feedback_suggestions(reply->first, reply->first.Version, *suggested, evaluated->Proposals, aOrdinal, aQuestion.Agent,
																	  std::string_view{ aQuestion.AgentName }.substr(0U, core::maximum_feedback_agent_name_bytes), now)) {
						reply->first = std::move(*kept);
					}
				}
			} else if (evaluated) {
				const auto round = reply->first.Evaluation ? reply->first.Evaluation->Round + 1U : std::uint64_t{ 1U };
				auto       kept  = core::record_feedback_evaluation(reply->first, reply->first.Version,
																	core::feedback_evaluation{ .Round     = round,
																							   .Candidate = aOrdinal,
																							   .Agent     = aQuestion.Agent,
																							   .AgentName = aQuestion.AgentName.substr(0U, core::maximum_feedback_agent_name_bytes),
																							   .Asked     = aQuestion.Evaluation,
																							   .Proposals = std::move(evaluated->Proposals),
																							   .At        = now },
																	now, aQuestion.EvaluationWords);
				if (kept) {
					reply->first = std::move(*kept);
				}
			}
			if (claims && !claims->Items.empty()) {
				if (auto claimed = core::record_feedback_check(reply->first, reply->first.Version, claims->Items, aOrdinal, now); claimed) {
					reply->first = std::move(*claimed);
				}
			}
			// RFC-BPR-0145 ([[BPR-2572]]). The replies as the agent drafted
			// them, so one I edit is told from one it wrote.
			if (replies && !replies->Replies.empty()) {
				if (auto drafted = core::record_feedback_replies(reply->first, reply->first.Version, replies->Replies, now); drafted) {
					reply->first = std::move(*drafted);
				}
			}
			// RFC-BPR-0115 ([[BPR-2069]]). Check the fix: the claim the answer
			// leads with is kept on the Local comment as the agent's claim. It
			// resolves nothing; only the author does.
			if (aQuestion.CheckNote != 0U) {
				if (const auto claim = core::read_addressed_claim(parsed.Prose)) {
					if (auto checked = core::record_note_check(reply->first, reply->first.Version, aQuestion.CheckNote, aOrdinal, *claim, now)) {
						reply->first = std::move(*checked);
					}
				}
			}
			// [[BPR-2138]]. The discussion's session, kept to resume next turn.
			if (core::session_mode_of(aPath) == core::agent_session_mode::resumed && !aAnswer.Handle.empty()) {
				const auto* kept = core::current_conversation(reply->first, aQuestion.Thread, aQuestion.Agent);
				if (kept != nullptr && kept->Handle != aAnswer.Handle) {
					if (auto recorded = core::record_handle(reply->first, reply->first.Version, kept->Id, std::move(aAnswer.Handle), now)) {
						prepare(std::move(*recorded));
						return;
					}
				}
			}
			prepare(std::move(reply->first));
		}

		// --- RFC-BPR-0120: a check ------------------------------------------------

		struct check_copy_made
		{
			std::optional<local_check_copy> Copy;
			std::string                     Failure;
			/// The candidate's changed paths, for the plan's request.
			std::vector<std::string> Paths;
		};

		/// Effect lane. The candidate's check copy, made from its own bytes
		/// (its head's tree from the objects, the included working files from
		/// the store), or the one made before; the draft's other copies go,
		/// none being in use while this one is made.
		auto make_check_copy(const core::local_draft& aDraft, const core::local_draft_candidate& aCandidate, const std::uint64_t aLimit, const std::stop_token aStop) -> check_copy_made
		{
			auto out = check_copy_made{ };
			for (const auto& change : aCandidate.Changes) {
				out.Paths.push_back(change.Path);
			}
			const auto copy = CheckCopies->locate(aDraft.Id.Value, aCandidate.Ordinal);
			CheckCopies->prune(aDraft.Id.Value, aCandidate.Ordinal);
			if (CheckCopies->ready(copy)) {
				out.Copy = copy;
				return out;
			}
			auto* const stored = store();
			auto        reader = git(aStop);
			if (!Discovery || stored == nullptr || !reader) {
				out.Failure = "The candidate's files could not be read, so no check copy was made.";
				return out;
			}
			const auto repository = Discovery->repository();
			auto       listing    = (*reader)->list_tree_of(repository, aCandidate.Head, aStop);
			if (!listing) {
				out.Failure = "The candidate's committed files could not be read, so no check copy was made.";
				return out;
			}
			if (!CheckCopies->begin(copy)) {
				out.Failure = "The check copy's folder could not be made.";
				return out;
			}
			const auto limit    = aLimit;
			const auto included = std::set<std::string>{ aCandidate.Included.begin(), aCandidate.Included.end() };
			auto       total    = std::uint64_t{ 0U };
			const auto tooLarge = "This candidate is larger than the scratch folder limit allows for a check copy. Raise the limit in Settings › Agents & context.";
			for (const auto& entry : listing->Entries) {
				// Regular files only: links and submodules are not copied.
				const auto kind = entry.Mode & 0170000U;
				if (included.contains(entry.Path) || kind != 0100000U) {
					continue;
				}
				if (aStop.stop_requested()) {
					out.Failure = "Stopped.";
					return out;
				}
				auto bytes = (*reader)->read_blob(repository, entry.Object, limit - std::min(total, limit), aStop);
				if (!bytes) {
					out.Failure = bytes.error().Failure == publication_git_failure::bounds ? tooLarge : "A committed file of the candidate could not be read, so no check copy was made.";
					return out;
				}
				total += bytes->size();
				if (total > limit || !CheckCopies->put(copy, entry.Path, *bytes, (entry.Mode & 0111U) != 0U)) {
					out.Failure = total > limit ? tooLarge : "A file of the candidate could not be written to its check copy.";
					return out;
				}
			}
			for (const auto& change : aCandidate.Changes) {
				if (!included.contains(change.Path) || !change.Right) {
					continue;
				}
				auto bytes = stored->object(change.Right->Object);
				if (!bytes || !*bytes) {
					out.Failure = "An included working file's captured bytes are not kept, so no check copy was made.";
					return out;
				}
				total += (*bytes)->size();
				if (total > limit || !CheckCopies->put(copy, change.Path, **bytes, (change.Right->Mode & 0111U) != 0U)) {
					out.Failure = total > limit ? tooLarge : "A file of the candidate could not be written to its check copy.";
					return out;
				}
			}
			if (!CheckCopies->seal(copy)) {
				out.Failure = "The check copy could not be finished.";
				return out;
			}
			out.Copy = copy;
			return out;
		}

		/// Decision lane: the scratch folder limit as set now.
		[[nodiscard]] auto check_limit() const -> std::uint64_t { return CheckLimit ? CheckLimit() : core::maximum_agent_scratch_bytes; }

		void begin_check(const local_check_mode aMode, std::string aAsked)
		{
			Projection.Asking       = true;
			Projection.Checking     = aMode;
			Projection.AskingThread = std::string{ core::local_change_thread };
			Projection.AskingText   = std::move(aAsked);
			Projection.AskFailure.clear();
			AskStop = std::stop_source{ };
			publish();
		}

		void end_check(std::string aFailure = { })
		{
			Projection.Asking   = false;
			Projection.Checking = local_check_mode::none;
			Projection.AskingThread.clear();
			Projection.AskingText.clear();
			Projection.AskFailure = std::move(aFailure);
			Port.publish_check_activity(std::nullopt);
		}

		/// Sends one plan or run on the agent lane; `aThen` hears its answer
		/// on the decision lane while this draft is still the one open.
		template <typename TThen>
		void launch_check(local_draft_agent_run aRun, TThen aThen)
		{
			auto owner = shared_from_this();
			++AgentPending;
			aRun.Progress = [owner](const core::agent_turn_activity& aActivity) {
				owner->Decisions.post([host = owner, activity = aActivity] {
					if (!host->Stopped && host->Projection.Checking != local_check_mode::none) {
						host->Port.publish_check_activity(activity);
					}
				});
			};
			AgentLane->post([owner, asked = Generation, launch = std::move(aRun), runner = AgentRunner, stop = AskStop.get_token(), next = std::move(aThen)]() mutable {
				auto reply = runner(launch, stop);
				owner->Decisions.post([host = owner, asked, answer = std::move(reply), finish = std::move(next)]() mutable {
					--host->AgentPending;
					if (host->Stopped) {
						return;
					}
					if (asked != host->Generation || !host->Projection.Draft) {
						host->end_check();
						host->publish();
						return;
					}
					finish(*host, std::move(answer));
				});
			});
		}

		void plan_check(local_check_question aQuestion)
		{
			const auto* latest = Projection.Draft ? core::latest_candidate(*Projection.Draft) : nullptr;
			if (latest == nullptr || Projection.Asking || !AgentRunner || AgentLane == nullptr || CheckCopies == nullptr || aQuestion.Agent.empty()) {
				return;
			}
			begin_check(local_check_mode::plan, core::check_plan_question(aQuestion.Words));
			run([draft = *Projection.Draft, candidate = *latest, limit = check_limit()](implementation& aSelf, const std::stop_token aStop) { return aSelf.make_check_copy(draft, candidate, limit, aStop); },
				[question = std::move(aQuestion), ordinal = latest->Ordinal](implementation& aSelf, check_copy_made aMade) mutable {
					if (!aMade.Copy) {
						aSelf.end_check(std::move(aMade.Failure));
						aSelf.publish();
						return;
					}
					const auto title   = aSelf.Projection.Draft ? aSelf.Projection.Draft->Title : std::string{ };
					auto       request = core::compose_check_plan_request(title, ordinal, aMade.Paths, question.Words, question.Instructions, question.Version);
					auto       launch  = local_draft_agent_run{ .Agent        = question.Agent,
																.AgentName    = question.AgentName,
																.Profile      = question.Profile,
																.Prompt       = std::move(request.Text),
																.Instructions = std::move(request.Instructions),
																.Path         = core::agent_run_path::assistance_first_answer,
																.Draft        = aSelf.Projection.Draft ? aSelf.Projection.Draft->Id.Value : std::string{ },
																.Delivery     = question.Delivery,
																.Check        = local_check_mode::plan,
																.Folder       = aMade.Copy->Copy.string() };
					aSelf.launch_check(std::move(launch), [posed = std::move(question), ordinal](implementation& aHost, local_draft_agent_answer aAnswer) { aHost.planned(posed, ordinal, std::move(aAnswer)); });
				});
		}

		void planned(const local_check_question& aQuestion, const std::uint64_t aOrdinal, local_draft_agent_answer aAnswer)
		{
			if (!aAnswer.Answered) {
				end_check(aAnswer.Stopped ? std::string{ "Stopped. No plan was made." } : aAnswer.Failure.empty() ? std::string{ "The agent did not answer." }
																												  : aAnswer.Failure);
				publish();
				return;
			}
			end_check();
			auto       read  = core::read_check_plan(aAnswer.Text, aOrdinal);
			const auto now   = Now();
			auto       asked = core::append_turn(*Projection.Draft, Projection.Draft->Version, core::local_change_thread, aQuestion.Agent, aQuestion.AgentName,
												 core::local_turn{ .Author = true, .Text = core::check_plan_question(aQuestion.Words) }, now);
			if (!asked) {
				prepare(std::unexpected{ asked.error() });
				return;
			}
			auto prose = read.Prose.empty() ? std::string{ "Here is the plan." } : std::move(read.Prose);
			if (prose.size() > core::maximum_local_turn_bytes) {
				prose.resize(core::maximum_local_turn_bytes);
			}
			auto reply = core::append_turn(asked->first, asked->first.Version, core::local_change_thread, aQuestion.Agent, aQuestion.AgentName,
										   core::local_turn{ .Author     = false,
															 .Text       = std::move(prose),
															 .CostMicros = aAnswer.CostMicros,
															 .Check      = read.Plan ? std::optional{ core::local_check{ .Plan = std::move(read.Plan) } } : std::nullopt },
										   now);
			if (!reply) {
				prepare(std::unexpected{ reply.error() });
				return;
			}
			// The plan was a fresh run: the next question replays it.
			if (const auto* kept = core::current_conversation(reply->first, core::local_change_thread, aQuestion.Agent); kept != nullptr && !kept->Handle.empty()) {
				if (auto cleared = core::record_handle(reply->first, reply->first.Version, kept->Id, { }, now)) {
					prepare(std::move(*cleared));
					return;
				}
			}
			prepare(std::move(reply->first));
		}

		/// The plan a card at `aTurn` of `aConversation` holds: a plan card's,
		/// or, for Run again, the plan a report ran.
		[[nodiscard]] auto check_plan_at(const std::uint64_t aConversation, const std::size_t aTurn, const bool aAgain) const -> std::optional<core::local_check_plan>
		{
			if (!Projection.Draft) {
				return std::nullopt;
			}
			const auto& conversations = Projection.Draft->Preparation.Conversations;
			const auto  found         = std::ranges::find(conversations, aConversation, &core::local_conversation::Id);
			if (found == conversations.end() || aTurn >= found->Turns.size() || !found->Turns[aTurn].Check) {
				return std::nullopt;
			}
			const auto& check = *found->Turns[aTurn].Check;
			if (aAgain) {
				if (!check.Report) {
					return std::nullopt;
				}
				auto plan  = check.Report->Plan;
				plan.State = core::local_check_state::planned;
				return plan;
			}
			return check.Plan;
		}

		void run_check(const std::uint64_t aConversation, const std::size_t aTurn, local_check_question aQuestion, const bool aAgain)
		{
			const auto* latest = Projection.Draft ? core::latest_candidate(*Projection.Draft) : nullptr;
			auto        found  = check_plan_at(aConversation, aTurn, aAgain);
			if (!found || !AgentRunner || AgentLane == nullptr || CheckCopies == nullptr || aQuestion.Agent.empty()) {
				return;
			}
			const auto grants = core::grants_for(Projection.Draft->Preparation.CheckGrants, aQuestion.Agent);
			const auto block  = core::decide_check_run(*found, { .Grants = grants, .Running = Projection.Asking, .Candidate = latest != nullptr });
			if (block != core::local_check_block::none) {
				Projection.AskFailure = core::check_block_words(block);
				publish();
				return;
			}
			if (!aAgain) {
				prepare(core::settle_check_plan(*Projection.Draft, Projection.Draft->Version, aConversation, aTurn, core::local_check_state::ran, Now()));
			}
			const auto ordinal = latest->Ordinal;
			begin_check(local_check_mode::run, core::check_run_question(ordinal, aAgain));
			run([draft = *Projection.Draft, candidate = *latest, limit = check_limit()](implementation& aSelf, const std::stop_token aStop) { return aSelf.make_check_copy(draft, candidate, limit, aStop); },
				[question = std::move(aQuestion), ordinal, plan = std::move(*found), aConversation, aAgain, grants](implementation& aSelf, check_copy_made aMade) mutable {
					if (!aMade.Copy) {
						aSelf.end_check(std::move(aMade.Failure));
						aSelf.publish();
						return;
					}
					const auto title   = aSelf.Projection.Draft ? aSelf.Projection.Draft->Title : std::string{ };
					auto       request = core::compose_check_run_request(title, ordinal, aMade.Paths, plan, question.Instructions, question.Version);
					auto       launch  = local_draft_agent_run{ .Agent           = question.Agent,
																.AgentName       = question.AgentName,
																.Profile         = question.Profile,
																.Prompt          = std::move(request.Text),
																.Instructions    = std::move(request.Instructions),
																.Path            = core::agent_run_path::assistance_first_answer,
																.Draft           = aSelf.Projection.Draft ? aSelf.Projection.Draft->Id.Value : std::string{ },
																.Delivery        = question.Delivery,
																.Check           = local_check_mode::run,
																.Folder          = aMade.Copy->Copy.string(),
																.Scratch         = grants.Scratch ? aMade.Copy->Scratch.string() : std::string{ },
																.Builds          = grants.Builds,
																.ScratchLimitMiB = static_cast<std::uint32_t>(aSelf.check_limit() / (1024U * 1024U)) };
					aSelf.launch_check(std::move(launch), [posed = std::move(question), ordinal, ran = std::move(plan), aConversation, aAgain, copy = *aMade.Copy](implementation& aHost, local_draft_agent_answer aAnswer) mutable {
						aHost.ran(posed, ordinal, ran, aConversation, aAgain, copy, std::move(aAnswer));
					});
				});
		}

		void ran(const local_check_question& aQuestion, const std::uint64_t aOrdinal, const core::local_check_plan& aPlan, const std::uint64_t aConversation, const bool aAgain,
				 const local_check_copy& aCopy, local_draft_agent_answer aAnswer)
		{
			// What the run changed in its copy is read on the effect lane.
			run([copy = aCopy](implementation& aSelf, std::stop_token) { return aSelf.CheckCopies->changed(copy); },
				[question = aQuestion, aOrdinal, plan = aPlan, aConversation, aAgain, answer = std::move(aAnswer)](implementation& aSelf, std::vector<std::string> aChanged) mutable {
					aSelf.end_check();
					const auto observed = core::local_check_observation{ .Commands = std::move(answer.Commands), .Changed = std::move(aChanged), .Stopped = answer.Stopped, .Unanswered = !answer.Answered };
					auto       read     = core::read_check_report(answer.Answered ? answer.Text : std::string{ }, plan, aOrdinal, observed);
					auto       prose    = !read.Prose.empty() ? std::move(read.Prose)
						: answer.Stopped                      ? std::string{ "Stopped." }
						: answer.Answered                     ? std::string{ "The check ended." }
															  : (answer.Failure.empty() ? std::string{ "The agent did not answer." } : answer.Failure);
					if (prose.size() > core::maximum_local_turn_bytes) {
						prose.resize(core::maximum_local_turn_bytes);
					}
					auto& draft = *aSelf.Projection.Draft;
					aSelf.prepare(core::append_check_turns(draft, draft.Version, aConversation, { .Text = core::check_run_question(aOrdinal, aAgain) },
														   { .Text = std::move(prose), .CostMicros = answer.CostMicros, .Check = core::local_check{ .Report = std::move(read.Report) } },
														   aSelf.Now()));
					// A copy no check uses on an older candidate goes.
					if (const auto* latest = core::latest_candidate(draft); latest != nullptr && latest->Ordinal != aOrdinal) {
						aSelf.run([id = draft.Id.Value, keep = latest->Ordinal](implementation& aHost, std::stop_token) {
							aHost.CheckCopies->prune(id, keep);
							return true; },
								  [](implementation&, bool) { });
					}
				});
		}

		// --- RFC-BPR-0111: Create draft PR… ------------------------------------

		/// The store, one call at a time under the effect lane's lock, for
		/// the publication lane: GitHub is never called under the lock.
		class locked_store final : public local_draft_store
		{
		public:
			explicit locked_store(implementation& aSelf)
				: Self{ aSelf }
			{
			}
			auto list() -> local_draft_store_result<std::vector<core::local_draft>> override
			{
				const auto lock = std::scoped_lock{ Self.EffectMutex };
				auto*      held = Self.store();
				return held == nullptr ? std::unexpected{ local_draft_store_error{ } } : held->list();
			}
			auto find(const core::local_draft_id& aId) -> local_draft_store_result<core::local_draft> override
			{
				const auto lock = std::scoped_lock{ Self.EffectMutex };
				auto*      held = Self.store();
				return held == nullptr ? local_draft_store_result<core::local_draft>{ std::unexpected{ local_draft_store_error{ } } } : held->find(aId);
			}
			auto put(const core::local_draft& aDraft, std::optional<std::uint64_t> aPrevious, std::span<const local_draft_object> aObjects) -> local_draft_store_result<void> override
			{
				const auto lock = std::scoped_lock{ Self.EffectMutex };
				auto*      held = Self.store();
				return held == nullptr ? local_draft_store_result<void>{ std::unexpected{ local_draft_store_error{ } } } : held->put(aDraft, aPrevious, aObjects);
			}
			auto remove(const core::local_draft_id& aId) -> local_draft_store_result<void> override
			{
				const auto lock = std::scoped_lock{ Self.EffectMutex };
				auto*      held = Self.store();
				return held == nullptr ? local_draft_store_result<void>{ std::unexpected{ local_draft_store_error{ } } } : held->remove(aId);
			}
			auto object(const core::git_entry_oid& aObject) -> local_draft_store_result<std::optional<std::vector<std::uint8_t>>> override
			{
				const auto lock = std::scoped_lock{ Self.EffectMutex };
				auto*      held = Self.store();
				return held == nullptr ? local_draft_store_result<std::optional<std::vector<std::uint8_t>>>{ std::unexpected{ local_draft_store_error{ } } } : held->object(aObject);
			}

		private:
			implementation& Self;
		};

		[[nodiscard]] auto account() const -> std::optional<github_publication_account> { return Account ? Account() : std::nullopt; }

		/// The recorded plan in words, and the digest Create confirms.
		void project_plan()
		{
			auto& view = Projection.Publishing;
			view.Preview.clear();
			view.Digest.clear();
			view.Linked.clear();
			if (Projection.Draft && Projection.Draft->Publication) {
				const auto& publication = *Projection.Draft->Publication;
				view.Preview            = core::render_local_publication_preview(publication.Plan);
				view.Digest             = publication.Journal.Digest;
				if (publication.Journal.Link) {
					view.Linked = publication.Journal.Link->Url;
				}
			}
		}

		template <typename TEffect>
		void publishing(TEffect aEffect, const bool aCreating)
		{
			if (PublishLane == nullptr || !Projection.Draft || Projection.Publishing.Checking || Projection.Publishing.Creating) {
				return;
			}
			auto& view                                  = Projection.Publishing;
			(aCreating ? view.Creating : view.Checking) = true;
			view.Failure.clear();
			publish();
			auto self = shared_from_this();
			++PublishPending;
			const auto* const latest = core::latest_candidate(*Projection.Draft);
			PublishLane->post([self, effect = std::move(aEffect), draft = *Projection.Draft, candidate = latest == nullptr ? std::uint64_t{ 0U } : latest->Ordinal, generation = Generation,
							   stop = PublishStop.get_token()]() mutable {
				auto store = locked_store{ *self };
				auto step  = effect(store, draft, self->Now(), stop);
				self->Decisions.post([host = self, result = std::move(step), candidate, generation]() mutable {
					--host->PublishPending;
					if (host->Stopped) {
						return;
					}
					host->published(generation, candidate, std::move(result));
				});
			});
		}

		void published(const std::uint64_t aGeneration, const std::uint64_t aCandidate, local_publication_step aStep)
		{
			auto& view    = Projection.Publishing;
			view.Checking = false;
			view.Creating = false;
			if (aGeneration != Generation) {
				publish();
				return;
			}
			CheckedCandidate            = aCandidate;
			view.Checked                = true;
			view.Branch                 = aStep.Branch;
			view.Push                   = std::move(aStep.Push);
			view.Refusal                = aStep.Refusal;
			view.Existing               = std::move(aStep.Existing);
			view.AccountAvailable       = account().has_value();
			view.Failure                = aStep.Provider ? publication_failure_words(*aStep.Provider) : std::string{ };
			Projection.Workflow.Refusal = aStep.Workflow;
			if (aStep.Store) {
				Projection.Store  = aStep.Store;
				Projection.Reread = aStep.Store->Failure == local_draft_store_failure::stale;
			}
			if (aStep.Draft) {
				Projection.Draft = std::move(aStep.Draft);
			}
			project_plan();
			publish();
			refresh_home();
		}

		void check_publication(const bool aTour)
		{
			// [[BPR-2507]]. A draft on GitHub already is not checked for
			// creation: the pull request exists, so no provider is asked and
			// no "cannot create pull requests on this host" can come back.
			if (Projection.Draft && core::draft_on_github(*Projection.Draft)) {
				return;
			}
			auto signedIn = account();
			publishing(
				[chosen = std::move(signedIn), aTour](local_draft_store& aStore, const core::local_draft& aDraft, const std::int64_t aNow, std::stop_token aStop) {
					return check_local_publication(aStore, aDraft, chosen ? &*chosen : nullptr, aTour, aNow, aStop);
				},
				false);
		}

		void create_pull_request(std::string aDigest)
		{
			auto signedIn = account();
			if (!signedIn) {
				Projection.Publishing.AccountAvailable = false;
				Projection.Publishing.Refusal          = core::local_publication_refusal::no_account;
				publish();
				return;
			}
			// The recorded creation reaches the page before GitHub answers, so
			// an edit made meanwhile writes over the version on disk.
			auto reported = [self = shared_from_this(), generation = Generation](const core::local_draft& aStored) {
				self->Decisions.post([host = self, generation, stored = aStored]() mutable {
					if (host->Stopped || generation != host->Generation || !host->Projection.Draft || host->Projection.Draft->Id != stored.Id
						|| host->Projection.Draft->Version >= stored.Version) {
						return;
					}
					host->Projection.Draft = std::move(stored);
					host->project_plan();
					host->publish();
				});
			};
			publishing(
				[chosen = std::move(*signedIn), digest = std::move(aDigest), progress = std::move(reported)](local_draft_store& aStore, const core::local_draft& aDraft, const std::int64_t aNow,
																											 std::stop_token aStop) {
					return create_local_pull_request(aStore, aDraft, chosen, digest, aNow, aStop, progress);
				},
				true);
		}

		void recover_publication()
		{
			auto signedIn = account();
			if (!signedIn) {
				return;
			}
			publishing([chosen = std::move(*signedIn)](local_draft_store& aStore, const core::local_draft& aDraft, const std::int64_t aNow,
													   std::stop_token aStop) { return recover_local_publication(aStore, aDraft, chosen, aNow, aStop); },
					   true);
		}

		void associate_pull_request(const std::uint64_t aNumber)
		{
			auto signedIn = account();
			if (!signedIn) {
				return;
			}
			publishing([chosen = std::move(*signedIn), aNumber](local_draft_store& aStore, const core::local_draft& aDraft, const std::int64_t aNow,
																std::stop_token aStop) { return associate_local_pull_request(aStore, aDraft, chosen, aNumber, aNow, aStop); },
					   true);
		}

		/// After a restart or a reopen: a creation recorded and never answered
		/// is uncertain, and no confirmation survives.
		void settle_after_restart()
		{
			if (!Projection.Draft || !Projection.Draft->Publication || PublishPending != 0U) {
				return;
			}
			const auto phase = Projection.Draft->Publication->Journal.Phase;
			if (phase == core::local_publication_phase::creating || phase == core::local_publication_phase::authorized) {
				write(core::restart_local_publication(*Projection.Draft));
			}
		}

		void close()
		{
			AskStop.request_stop();
			++Generation;
			Projection = { };
			// [[BPR-2634]]. A closed draft's request is out of force; its
			// identity is never minted again, so its late answer is stale.
			Suggestions.Pending.reset();
			PendingHistory.reset();
			Discovery.reset();
			publish();
		}

		std::function<std::unique_ptr<local_draft_store>()> StoreFactory;
		workspace_source_port&                              Source;
		local_draft_git_factory                             GitFactory;
		effect_executor&                                    Effects;
		decision_executor&                                  Decisions;
		local_draft_workbench_port&                         Port;
		std::function<std::int64_t()>                       Now;
		std::shared_ptr<diff_line_matcher_port>             Matcher;
		/// Orders the presentations this draft hands the window.
		std::uint64_t PresentSequence = 0U;

		/// Effect lane only, under `EffectMutex`.
		std::mutex                            EffectMutex;
		std::unique_ptr<local_draft_store>    Store;
		std::unique_ptr<local_draft_git_port> Git;
		/// [[BPR-2550]]. Opens the pull requests' own tour store; may be empty.
		std::function<std::unique_ptr<review_tour_store>()> PullRequestTours;
		std::mt19937_64                                     Random;
		std::stop_source                                    Stop;
		/// RFC-BPR-0110. The agent runs: composed by the application, off both lanes.
		local_draft_agent_runner AgentRunner;
		effect_executor*         AgentLane = nullptr;
		std::stop_source         AskStop;
		/// [[BPR-2154]]. The discussion questions asked, for their numbers.
		std::uint64_t              AskRuns = 0U;
		std::atomic<std::uint64_t> AgentPending{ 0U };
		/// [[BPR-2634]]. The suggestions' requests: the core mints each one's
		/// identity and says which answer is taken.
		core::feedback_suggestion_state Suggestions;
		/// RFC-BPR-0111. Create draft PR…: the account, asked on the decision
		/// lane, and the lane GitHub is called on.
		std::function<std::optional<github_publication_account>()> Account;
		effect_executor*                                           PublishLane = nullptr;
		std::stop_source                                           PublishStop;
		std::atomic<std::uint64_t>                                 PublishPending{ 0U };
		/// RFC-BPR-0112. The profile's workflows, read on the effect lane, and
		/// the exchange files (used on the effect lane only).
		local_draft_workflow_source  WorkflowSource;
		workflow_exchange_port*      Exchange = nullptr;
		local_draft_workflow_profile WorkflowProfile;
		std::atomic<std::uint64_t>   WorkflowPending{ 0U };
		/// The agent action whose question is with the agent (decision lane).
		std::string PendingAgentAction;

		/// RFC-BPR-0120. The check copies; effect lane only.
		local_check_copy_port*         CheckCopies = nullptr;
		std::function<std::uint64_t()> CheckLimit;

		/// Decision lane.
		local_draft_workbench_projection     Projection;
		local_draft_home_projection          Home;
		std::optional<local_draft_discovery> Discovery;
		std::optional<core::history_result>  PendingHistory;
		/// [[BPR-2674]]. The capture and the head the worktree was last read
		/// for without a press, so one head is read once.
		std::optional<std::pair<std::uint64_t, core::git_commit_oid>> Followed;
		/// The generation whose following read is in flight, and the one the
		/// author pressed Refresh in while it was.
		std::optional<std::uint64_t> Following;
		std::optional<std::uint64_t> PressedWaiting;
		std::uint64_t                Generation = 0;
		/// [[BPR-2629]]. The candidate `Publishing`'s read of GitHub was about, by ordinal.
		std::uint64_t              CheckedCandidate = 0U;
		std::atomic<std::uint64_t> Pending{ 0U };
		/// Home's reads, which never make the page busy.
		std::atomic<std::uint64_t> HomePending{ 0U };
		bool                       Stopped = false;
	};

	local_draft_workbench::local_draft_workbench(std::function<std::unique_ptr<local_draft_store>()> aStore, workspace_source_port& aSource, local_draft_git_factory aGit,
												 effect_executor& aEffects, decision_executor& aDecisions, local_draft_workbench_port& aPort, const std::array<std::uint8_t, 32>& aSeed,
												 std::function<std::int64_t()> aNow, std::shared_ptr<diff_line_matcher_port> aMatcher)
		: Implementation{ std::make_shared<implementation>(std::move(aStore), aSource, std::move(aGit), aEffects, aDecisions, aPort, aSeed, std::move(aNow), std::move(aMatcher)) }
	{
	}

	local_draft_workbench::~local_draft_workbench()
	{
		shutdown();
	}

	void local_draft_workbench::refresh_home()
	{
		Implementation->refresh_home();
	}

	void local_draft_workbench::set_pull_request_tours(std::function<std::unique_ptr<review_tour_store>()> aStore)
	{
		auto&      self       = *Implementation;
		const auto lock       = std::scoped_lock{ self.EffectMutex };
		self.PullRequestTours = std::move(aStore);
	}

	void local_draft_workbench::open_location(std::string aLocation, std::optional<std::string> aContext)
	{
		Implementation->open_location(std::move(aLocation), std::move(aContext));
	}

	void local_draft_workbench::resume(core::local_draft_id aId, std::optional<local_draft_discovery> aObserved)
	{
		Implementation->resume(std::move(aId), std::move(aObserved));
	}

	void local_draft_workbench::choose_target(core::local_draft_target aTarget)
	{
		Implementation->choose_target(std::move(aTarget));
	}

	void local_draft_workbench::include(std::string aPath, const bool aIncluded)
	{
		Implementation->include(std::move(aPath), aIncluded);
	}

	void local_draft_workbench::observe_saved(std::string aPath)
	{
		Implementation->observe_saved(std::move(aPath));
	}

	void local_draft_workbench::refresh()
	{
		Implementation->refresh();
	}

	void local_draft_workbench::follow(const std::optional<core::git_commit_oid>& aHead)
	{
		Implementation->follow(aHead);
	}

	void local_draft_workbench::show_candidate(const std::uint64_t aOrdinal)
	{
		auto& self = *Implementation;
		if (!self.Projection.Draft || find_candidate(*self.Projection.Draft, aOrdinal) == nullptr || self.Projection.Shown == aOrdinal) {
			return;
		}
		self.Projection.Shown = aOrdinal;
		self.Projection.File.reset();
		self.update_refresh();
		self.publish();
		self.open_first_file();
	}

	void local_draft_workbench::open_file(std::string aPath)
	{
		Implementation->open_file(std::move(aPath));
	}

	void local_draft_workbench::add_note(std::string aText, std::string aPath)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.write(core::add_note(*self.Projection.Draft, self.Projection.Draft->Version, std::move(aText), std::move(aPath), core::note_origin::author, self.Now()));
		}
	}

	void local_draft_workbench::record_change_turns(std::string aAgent, std::string aAgentName, std::string aQuestion, std::string aAnswer, std::string aHandle,
													const std::optional<std::uint64_t> aCost, const std::uint64_t aFixedNote, std::vector<core::feedback_fix_item> aFeedbackFix, std::optional<std::string> aFeedbackWords, std::optional<core::history_result> aHistory, const core::feedback_observed_files& aFeedbackFiles)
	{
		auto& self = *Implementation;
		if (!self.Projection.Draft || aAgent.empty()) {
			return;
		}
		const auto bound = [](std::string aText) {
			if (aText.size() > core::maximum_local_turn_bytes) {
				aText.resize(core::maximum_local_turn_bytes);
			}
			return aText;
		};
		const auto now   = self.Now();
		auto       asked = core::append_turn(*self.Projection.Draft, self.Projection.Draft->Version, core::local_changes_thread, aAgent, aAgentName,
											 core::local_turn{ .Author = true, .Text = bound(std::move(aQuestion)) }, now);
		if (!asked) {
			self.prepare(std::unexpected{ asked.error() });
			return;
		}
		auto answered = core::append_turn(asked->first, asked->first.Version, core::local_changes_thread, aAgent, aAgentName,
										  core::local_turn{ .Author = false, .Text = bound(std::move(aAnswer)), .CostMicros = aCost }, now);
		if (!answered) {
			self.prepare(std::unexpected{ answered.error() });
			return;
		}
		auto draft = std::move(answered->first);
		if (aFixedNote != 0U) {
			if (auto fixed = core::record_note_fix(draft, draft.Version, aFixedNote, now); fixed) {
				draft = std::move(*fixed);
			}
		}
		// RFC-BPR-0123 ([[BPR-2109]]). The feedback fix's report, as the
		// agent's claim; a later candidate holds the fix.
		if (!aFeedbackFix.empty()) {
			const auto* const latest = core::latest_candidate(draft);
			if (auto fixed = core::record_feedback_fix(draft, draft.Version, aFeedbackFix, latest != nullptr ? latest->Ordinal : 0U, aAgent, aAgentName, now, aFeedbackWords ? std::optional<std::string_view>{ *aFeedbackWords } : std::nullopt, aFeedbackFiles); fixed) {
				draft = std::move(*fixed);
			}
		}
		if (aHistory && aHistory->After) {
			if (!aHandle.empty()) {
				auto handled = core::record_handle(draft, draft.Version, answered->second, std::move(aHandle), now);
				if (!handled) {
					self.prepare(std::unexpected{ handled.error() });
					return;
				}
				draft = std::move(*handled);
			}
			// Keep the earlier head in the conversation first. Re-discover
			// only this draft. Keep the current candidate until Refresh.
			self.write(std::move(draft), { }, [&self, id = self.Projection.Draft->Id, history = std::move(aHistory)](bool aSaved) mutable {
				if (aSaved && self.Projection.Draft && self.Projection.Draft->Id == id) {
					self.PendingHistory = std::move(history);
					self.observe_saved({ });
				}
			});
			return;
		}
		if (!aHandle.empty()) {
			self.prepare(core::record_handle(draft, draft.Version, answered->second, std::move(aHandle), now));
			return;
		}
		self.prepare(std::move(draft));
	}

	void local_draft_workbench::reverted_feedback_file(const std::string& aPath)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			if (auto changed = core::revert_feedback_file(*self.Projection.Draft, aPath, self.Now())) {
				self.write(std::move(*changed));
			}
		}
	}

	void local_draft_workbench::remove_note(const std::uint64_t aNote)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.write(core::remove_note(*self.Projection.Draft, self.Projection.Draft->Version, aNote, self.Now()));
		}
	}

	auto local_draft_workbench::keep_local(std::vector<core::local_comment_input> aInputs) -> std::expected<std::size_t, core::draft_refusal>
	{
		auto& self = *Implementation;
		if (!self.Projection.Draft) {
			return std::unexpected{ core::draft_refusal::invalid };
		}
		auto kept = core::keep_local_comments(*self.Projection.Draft, self.Projection.Draft->Version, std::move(aInputs), self.Now());
		if (!kept) {
			return std::unexpected{ kept.error() };
		}
		const auto made = kept->second.size();
		if (made != 0U) {
			self.write(std::move(kept->first));
		}
		return made;
	}

	auto local_draft_workbench::unkeep_local(std::vector<core::local_note_source> aSources) -> std::expected<std::size_t, core::draft_refusal>
	{
		auto& self = *Implementation;
		if (!self.Projection.Draft) {
			return std::unexpected{ core::draft_refusal::invalid };
		}
		auto removed = core::unkeep_local_comments(*self.Projection.Draft, self.Projection.Draft->Version, aSources, self.Now());
		if (!removed) {
			return std::unexpected{ removed.error() };
		}
		const auto count = removed->second;
		if (count != 0U) {
			self.write(std::move(removed->first));
		}
		return count;
	}

	void local_draft_workbench::resolve_note(const std::uint64_t aNote, const bool aResolved)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.write(core::resolve_note(*self.Projection.Draft, self.Projection.Draft->Version, aNote, aResolved, self.Now()));
		}
	}

	void local_draft_workbench::set_feedback_disposition(std::string aItem, const std::optional<core::feedback_disposition> aDisposition, std::string aSeen)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.write(core::set_feedback_disposition(*self.Projection.Draft, self.Projection.Draft->Version, std::move(aItem), aDisposition, std::move(aSeen), self.Now()));
		}
	}

	void local_draft_workbench::set_prepared_feedback(std::vector<core::babysat_preparation_run> aAnswers)
	{
		auto& self = *Implementation;
		if (self.PreparedFeedback != aAnswers) {
			self.PreparedFeedback = std::move(aAnswers);
			if (self.Projection.Draft) {
				self.publish();
			}
		}
	}

	auto local_draft_workbench::accept_feedback(const core::feedback_list& aList, std::vector<std::string> aItems) -> std::size_t
	{
		auto& self = *Implementation;
		if (!self.Projection.Draft) {
			return 0U;
		}
		auto accepted = core::accept_feedback_proposals(self.feedback_draft(), self.Projection.Draft->Version, aList, aItems, self.Now());
		if (!accepted) {
			self.write(std::unexpected{ accepted.error() });
			return 0U;
		}
		const auto count = accepted->second;
		if (count != 0U) {
			// A press keeps the dispositions it accepted. Remaining
			// proposals still belong to their discardable run.
			accepted->first.Evaluation = self.Projection.Draft->Evaluation;
			self.write(std::move(accepted->first));
		}
		return count;
	}

	void local_draft_workbench::answer_feedback(std::string aItem, std::string aText)
	{
		auto& self = *Implementation;
		if (!self.Projection.Draft) {
			return;
		}
		auto answered = core::set_feedback_answer(self.feedback_draft(), self.Projection.Draft->Version, aItem, aText, self.Now());
		if (!answered) {
			self.write(std::unexpected{ answered.error() });
			return;
		}
		if (answered->Version != self.Projection.Draft->Version) {
			self.write(std::move(*answered));
		}
	}

	void local_draft_workbench::record_feedback_response(core::feedback_response_record aRecord, std::function<void(bool)> aSaved)
	{
		Implementation->write_response(std::move(aRecord), std::move(aSaved));
	}

	void local_draft_workbench::place_feedback(std::vector<core::feedback_item_anchor> aAnchors)
	{
		auto&       self   = *Implementation;
		const auto* latest = self.Projection.Draft ? core::latest_candidate(*self.Projection.Draft) : nullptr;
		if (latest == nullptr || !self.Discovery) {
			return;
		}
		self.Projection.FeedbackAnchors = aAnchors;
		self.run(
			[anchors = std::move(aAnchors), candidate = *latest, repository = self.Discovery->repository()](implementation& aSelf, const std::stop_token aStop) {
				return place_feedback_anchors(aSelf.store(), aSelf.git(aStop), repository, candidate, anchors, aStop);
			},
			[asked = self.Projection.FeedbackAnchors, ordinal = latest->Ordinal](implementation& aSelf, std::vector<core::feedback_placement> aPlaced) {
				// A later question or candidate answers for itself.
				const auto* now = aSelf.Projection.Draft ? core::latest_candidate(*aSelf.Projection.Draft) : nullptr;
				if (aSelf.Projection.FeedbackAnchors == asked && now != nullptr && now->Ordinal == ordinal) {
					aSelf.Projection.FeedbackPlacements = std::move(aPlaced);
				}
				aSelf.publish();
			});
	}

	void local_draft_workbench::rename(std::string aTitle)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft && aTitle != self.Projection.Draft->Title) {
			self.write(core::rename_draft(*self.Projection.Draft, self.Projection.Draft->Version, std::move(aTitle), self.Now()));
		}
	}

	void local_draft_workbench::save_description(std::string aTitle, std::string aBody)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.prepare(core::edit_description(*self.Projection.Draft, self.Projection.Draft->Version, std::move(aTitle), std::move(aBody), self.Now()));
		}
	}

	void local_draft_workbench::transfer_to_description(std::string aPassage)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.prepare(core::transfer_to_description(*self.Projection.Draft, self.Projection.Draft->Version, aPassage, self.Now()));
		}
	}

	void local_draft_workbench::add_stop(std::string aPath, const std::uint32_t aFirst, const std::uint32_t aLast, std::string aTitle, std::string aText)
	{
		auto& self = *Implementation;
		self.with_reading(std::move(aPath), [aFirst, aLast, title = std::move(aTitle), text = std::move(aText), now = self.Now()](const core::local_draft& aDraft, const core::local_file_reading& aFile) mutable {
			return core::add_local_stop(aDraft, aDraft.Version, std::move(title), std::move(text), aFile, core::diff_side::right, aFirst, aLast, now);
		});
	}

	void local_draft_workbench::save_stop(const std::uint64_t aStop, std::string aTitle, std::string aText, std::string aPath, const std::uint32_t aFirst, const std::uint32_t aLast)
	{
		auto& self = *Implementation;
		if (!self.Projection.Draft) {
			return;
		}
		if (aPath.empty()) {
			self.prepare(core::save_local_stop(*self.Projection.Draft, self.Projection.Draft->Version, aStop, std::move(aTitle), std::move(aText), std::nullopt, core::diff_side::right, 0U,
											   0U, self.Now()));
			return;
		}
		self.with_reading(std::move(aPath), [aStop, aFirst, aLast, title = std::move(aTitle), text = std::move(aText), now = self.Now()](const core::local_draft& aDraft, const core::local_file_reading& aFile) mutable {
			return core::save_local_stop(aDraft, aDraft.Version, aStop, std::move(title), std::move(text), aFile, core::diff_side::right, aFirst, aLast, now);
		});
	}

	void local_draft_workbench::edit_stop(const std::uint64_t aStop, std::string aTitle, std::string aText, std::string aPath, const std::uint32_t aFirst, const std::uint32_t aLast)
	{
		auto& self = *Implementation;
		if (!self.Projection.Draft) {
			return;
		}
		if (aPath.empty()) {
			self.prepare(core::edit_local_stop(*self.Projection.Draft, self.Projection.Draft->Version, aStop, std::move(aTitle), std::move(aText), std::nullopt, core::diff_side::right, 0U,
											   0U, self.Now()));
			return;
		}
		self.with_reading(std::move(aPath), [aStop, aFirst, aLast, title = std::move(aTitle), text = std::move(aText), now = self.Now()](const core::local_draft& aDraft, const core::local_file_reading& aFile) mutable {
			return core::edit_local_stop(aDraft, aDraft.Version, aStop, std::move(title), std::move(text), aFile, core::diff_side::right, aFirst, aLast, now);
		});
	}

	void local_draft_workbench::unaccept_stop(const std::uint64_t aStop)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.prepare(core::unaccept_local_stop(*self.Projection.Draft, self.Projection.Draft->Version, aStop, self.Now()));
		}
	}

	void local_draft_workbench::accept_stop(const std::uint64_t aStop)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.prepare(core::accept_local_stop(*self.Projection.Draft, self.Projection.Draft->Version, aStop, self.Now()));
		}
	}

	void local_draft_workbench::remove_stop(const std::uint64_t aStop)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.prepare(core::remove_local_stop(*self.Projection.Draft, self.Projection.Draft->Version, aStop, self.Now()));
		}
	}

	void local_draft_workbench::move_stop(const std::uint64_t aStop, const std::size_t aIndex)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.prepare(core::move_local_stop(*self.Projection.Draft, self.Projection.Draft->Version, aStop, aIndex, self.Now()));
		}
	}

	void local_draft_workbench::decide_proposal(const std::uint64_t aProposal, const bool aAccept)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.prepare(aAccept ? core::accept_proposal(*self.Projection.Draft, self.Projection.Draft->Version, aProposal, self.Now())
								 : core::reject_proposal(*self.Projection.Draft, self.Projection.Draft->Version, aProposal, self.Now()));
		}
	}

	void local_draft_workbench::set_agent(local_draft_agent_runner aRunner, effect_executor* const aLane)
	{
		auto& self                     = *Implementation;
		self.AgentRunner               = std::move(aRunner);
		self.AgentLane                 = aLane;
		self.Projection.AgentAvailable = self.AgentRunner && aLane != nullptr;
		self.publish();
	}

	void local_draft_workbench::ask(local_draft_question aQuestion)
	{
		Implementation->ask(std::move(aQuestion));
	}

	void local_draft_workbench::stop_asking()
	{
		Implementation->AskStop.request_stop();
	}

	void local_draft_workbench::new_session(const std::uint64_t aConversation)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.prepare(core::end_conversation(*self.Projection.Draft, self.Projection.Draft->Version, aConversation, self.Now()));
		}
	}

	void local_draft_workbench::set_check_copies(local_check_copy_port* const aCopies, std::function<std::uint64_t()> aLimitBytes)
	{
		Implementation->CheckCopies = aCopies;
		Implementation->CheckLimit  = std::move(aLimitBytes);
		Implementation->publish();
	}

	void local_draft_workbench::plan_check(local_check_question aQuestion)
	{
		Implementation->plan_check(std::move(aQuestion));
	}

	void local_draft_workbench::run_check(const std::uint64_t aConversation, const std::size_t aTurn, local_check_question aQuestion, const bool aAgain)
	{
		Implementation->run_check(aConversation, aTurn, std::move(aQuestion), aAgain);
	}

	void local_draft_workbench::discard_check(const std::uint64_t aConversation, const std::size_t aTurn)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.prepare(core::settle_check_plan(*self.Projection.Draft, self.Projection.Draft->Version, aConversation, aTurn, core::local_check_state::discarded, self.Now()));
		}
	}

	void local_draft_workbench::set_check_grants(core::local_check_grants aGrants)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.prepare(core::remember_check_grants(*self.Projection.Draft, self.Projection.Draft->Version, std::move(aGrants), self.Now()));
		}
	}

	void local_draft_workbench::set_publishing(std::function<std::optional<github_publication_account>()> aAccount, effect_executor* const aLane)
	{
		auto& self                                  = *Implementation;
		self.Account                                = std::move(aAccount);
		self.PublishLane                            = aLane;
		self.Projection.Publishing.AccountAvailable = self.account().has_value();
		self.publish();
	}

	void local_draft_workbench::check_publication(const bool aTour)
	{
		Implementation->check_publication(aTour);
	}

	void local_draft_workbench::create_pull_request(std::string aDigest)
	{
		Implementation->create_pull_request(std::move(aDigest));
	}

	void local_draft_workbench::recover_publication()
	{
		Implementation->recover_publication();
	}

	void local_draft_workbench::associate_pull_request(const std::uint64_t aNumber)
	{
		Implementation->associate_pull_request(aNumber);
	}

	void local_draft_workbench::cancel_publication()
	{
		auto& self = *Implementation;
		if (self.Projection.Draft && !self.Projection.Publishing.Creating) {
			auto changed = core::cancel_local_publication(*self.Projection.Draft, self.Projection.Draft->Version, self.Now());
			if (changed) {
				self.write(std::move(*changed));
			}
		}
	}

	void local_draft_workbench::set_workflows(local_draft_workflow_source aSource, workflow_exchange_port* const aExchange)
	{
		Implementation->WorkflowSource = std::move(aSource);
		Implementation->Exchange       = aExchange;
		Implementation->reload_workflows();
	}

	void local_draft_workbench::reload_workflows()
	{
		Implementation->reload_workflows();
	}

	void local_draft_workbench::select_workflow(std::optional<std::string> aId)
	{
		auto& self = *Implementation;
		if (!self.Projection.Draft) {
			return;
		}
		const auto* local = aId ? self.profile_workflow(*aId) : nullptr;
		if (aId && local == nullptr) {
			self.commit_workflow(std::unexpected{ core::workflow_refusal::unknown });
			return;
		}
		self.commit_workflow(core::select_workflow(*self.Projection.Draft, self.Projection.Draft->Version, local == nullptr ? std::nullopt : std::optional{ local->Workflow }, self.Now()));
	}

	void local_draft_workbench::accept_workflow_update()
	{
		auto& self = *Implementation;
		if (!self.Projection.Draft || !self.Projection.Draft->Workflow) {
			return;
		}
		const auto* local = self.profile_workflow(self.Projection.Draft->Workflow->Workflow.PortableId);
		if (local == nullptr) {
			self.commit_workflow(std::unexpected{ core::workflow_refusal::unknown });
			return;
		}
		self.commit_workflow(core::accept_workflow_update(*self.Projection.Draft, self.Projection.Draft->Version, local->Workflow, self.Now()));
	}

	void local_draft_workbench::choose_publisher(const core::workflow_publisher aPublisher)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.commit_workflow(core::choose_publisher(*self.Projection.Draft, self.Projection.Draft->Version, aPublisher, self.Now()));
		}
	}

	void local_draft_workbench::hand_off(std::string aAction, std::string aAnswer)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			auto changed = core::begin_action(*self.Projection.Draft, self.Projection.Draft->Version, aAction, std::move(aAnswer), self.Now());
			self.commit_workflow(std::move(changed), std::move(aAction));
		}
	}

	void local_draft_workbench::ask_for_action(std::string aAction, local_draft_question aQuestion)
	{
		auto& self = *Implementation;
		if (!self.Projection.Draft || !self.Projection.Draft->Workflow || self.Projection.Asking || !self.AgentRunner) {
			return;
		}
		const auto* action = core::find_action(*self.Projection.Draft->Workflow, aAction);
		if (action == nullptr || action->Binding != core::workflow_binding::agent) {
			self.commit_workflow(std::unexpected{ core::workflow_refusal::unknown });
			return;
		}
		auto changed = core::begin_action(*self.Projection.Draft, self.Projection.Draft->Version, aAction, { }, self.Now());
		if (!changed) {
			self.commit_workflow(std::move(changed));
			return;
		}
		const auto& guidance = self.Projection.Draft->Workflow->Workflow.Guidance;
		aQuestion.Thread     = std::string{ core::local_change_thread };
		aQuestion.Subject    = core::local_subject::whole_change;
		aQuestion.Text       = guidance.empty() ? action->Prompt : guidance + "\n\n" + action->Prompt;
		self.commit_workflow(std::move(changed));
		self.PendingAgentAction = std::move(aAction);
		self.ask(std::move(aQuestion));
		if (!self.Projection.Asking) {
			self.PendingAgentAction.clear();
		}
	}

	void local_draft_workbench::read_answer(std::string aAction)
	{
		Implementation->read_answer(std::move(aAction));
	}

	void local_draft_workbench::mark_lost(std::string aAction)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.commit_workflow(core::mark_action_lost(*self.Projection.Draft, self.Projection.Draft->Version, aAction, self.Now()));
		}
	}

	void local_draft_workbench::hand_off_publication(std::string aAction, std::string aDigest)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			auto changed = core::hand_off_publication(*self.Projection.Draft, self.Projection.Draft->Version, aAction, aDigest, self.Now());
			self.commit_workflow(std::move(changed), std::move(aAction));
		}
	}

	void local_draft_workbench::reconcile_publication(std::string aAction)
	{
		auto& self     = *Implementation;
		auto  signedIn = self.account();
		if (!signedIn) {
			self.Projection.Publishing.AccountAvailable = false;
			self.publish();
			return;
		}
		self.publishing(
			[chosen = std::move(*signedIn), action = std::move(aAction)](local_draft_store& aStore, const core::local_draft& aDraft, const std::int64_t aNow, std::stop_token aStop) {
				return reconcile_external_local_publication(aStore, aDraft, chosen, action, aNow, aStop);
			},
			true);
	}

	void local_draft_workbench::hand_off_follow_up(std::string aAction)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			auto changed = core::hand_off_follow_up(*self.Projection.Draft, self.Projection.Draft->Version, aAction, self.Now());
			self.commit_workflow(std::move(changed), std::move(aAction));
		}
	}

	void local_draft_workbench::reconcile_follow_up(std::string aAction)
	{
		auto& self = *Implementation;
		if (self.Projection.Draft) {
			self.commit_workflow(core::reconcile_follow_up(*self.Projection.Draft, self.Projection.Draft->Version, aAction, self.Now()));
		}
	}

	void local_draft_workbench::carry_tour(core::local_draft_id aDraft, core::review_tour aTarget, std::function<void(core::local_tour_carry)> aDone)
	{
		auto& self = *Implementation;
		self.run(
			[draft = std::move(aDraft), target = std::move(aTarget)](implementation& aSelf, std::stop_token) -> std::optional<core::local_tour_carry> {
				auto* stored = aSelf.store();
				if (stored == nullptr) {
					return std::nullopt;
				}
				auto found = stored->find(draft);
				if (!found) {
					return std::nullopt;
				}
				const auto* latest = core::latest_candidate(*found);
				auto        result = core::local_publication_result{ .Number = found->Association ? found->Association->Number : 0U, .Head = target.Head, .Base = target.Base };
				if (found->Association) {
					result.Host  = found->Association->Host;
					result.Owner = found->Association->Owner;
					result.Name  = found->Association->Name;
				}
				// The pushed bytes are the candidate's only when the candidate
				// is the head's own commit with nothing uncommitted in it.
				if (latest != nullptr && latest->Head == target.Head && latest->Included.empty()) {
					auto paths = std::vector<std::string>{ };
					for (const auto& stop : found->Preparation.Tour.Stops) {
						if (std::ranges::find(paths, stop.Source.Path) == paths.end()) {
							paths.push_back(stop.Source.Path);
						}
					}
					result.Files = read_candidate_files(*stored, *latest, paths, { }, { }, core::maximum_local_draft_candidate_bytes);
				}
				return core::carry_local_tour_to_pull_request(*found, result, target);
			},
			[done = std::move(aDone)](implementation& aSelf, std::optional<core::local_tour_carry> aCarry) {
				aSelf.publish();
				if (aCarry && done) {
					done(std::move(*aCarry));
				}
			});
	}

	void local_draft_workbench::plan_tour_publication(core::review_tour aTarget, std::function<void(core::local_tour_publication_plan)> aDone)
	{
		auto& self = *Implementation;
		if (!self.Projection.Draft || !self.Discovery) {
			return;
		}
		// Taken on the decision lane: the open draft and its worktree's
		// repository as they are now.
		auto shown  = *self.Projection.Draft;
		auto source = self.Discovery->repository();
		self.run(
			[draft = std::move(shown), repository = std::move(source), target = std::move(aTarget)](implementation& aSelf, std::stop_token aStop) -> std::optional<core::local_tour_publication_plan> {
				auto atHead = core::local_publication_result{ .Number = draft.Association ? draft.Association->Number : 0U, .Head = target.Head, .Base = target.Base };
				if (draft.Association) {
					atHead.Host  = draft.Association->Host;
					atHead.Owner = draft.Association->Owner;
					atHead.Name  = draft.Association->Name;
				}
				// The head's own tree, from the worktree's commits: what is
				// pushed, never the working files.
				auto read    = false;
				auto reader  = aSelf.git(aStop);
				auto listing = reader ? (*reader)->list_tree_of(repository, target.Head, aStop) : std::unexpected{ reader.error() };
				if (listing) {
					read = true;
					for (const auto& stop : draft.Preparation.Tour.Stops) {
						const auto& path = stop.Source.Path;
						if (std::ranges::find(atHead.Files, path, &core::local_file_reading::Path) != atHead.Files.end()) {
							continue;
						}
						auto       reading = core::local_file_reading{ .Path = path, .Deleted = true };
						const auto entry   = std::ranges::find(listing->Entries, path, &core::git_tree_entry::Path);
						if (entry != listing->Entries.end()) {
							reading.Deleted = false;
							if (auto bytes = (*reader)->read_blob(repository, entry->Object, core::maximum_local_draft_file_bytes, aStop)) {
								auto text = std::string{ bytes->begin(), bytes->end() };
								if (text.find('\0') == std::string::npos && core::utf8::valid(text)) {
									reading.Text = std::move(text);
								}
							}
						}
						atHead.Files.push_back(std::move(reading));
					}
				}
				return core::plan_local_tour_publication(draft, atHead, read, target);
			},
			[done = std::move(aDone)](implementation& aSelf, std::optional<core::local_tour_publication_plan> aPlan) {
				aSelf.publish();
				if (aPlan && done) {
					done(std::move(*aPlan));
				}
			});
	}

	void local_draft_workbench::rebind()
	{
		Implementation->rebind();
	}

	void local_draft_workbench::discard()
	{
		Implementation->discard();
	}

	void local_draft_workbench::close()
	{
		Implementation->close();
	}

	auto local_draft_workbench::projection() const noexcept -> const local_draft_workbench_projection&
	{
		return Implementation->Projection;
	}

	auto local_draft_workbench::home() const noexcept -> const local_draft_home_projection&
	{
		return Implementation->Home;
	}

	void local_draft_workbench::shutdown()
	{
		if (Implementation && !Implementation->Stopped) {
			Implementation->Stopped = true;
			Implementation->Stop.request_stop();
			Implementation->AskStop.request_stop();
			Implementation->PublishStop.request_stop();
		}
	}

	auto local_draft_workbench::is_quiescent() const noexcept -> bool
	{
		return Implementation->Pending == 0U && Implementation->HomePending == 0U && Implementation->AgentPending == 0U && Implementation->PublishPending == 0U
			&& Implementation->WorkflowPending == 0U;
	}
}
