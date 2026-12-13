#include "github_application/babysat_preparation_runner.hpp"

#if defined(BPR_AGENT_INTEGRATIONS)
	#include "bpr/adapters/sqlite/local_draft_store.hpp"
	#include "bpr/application/babysat_feedback.hpp"
	#include "bpr/application/diff_line_matcher.hpp"
	#include "bpr/application/review_brief.hpp"
	#include "bpr/application/writing_hooks.hpp"
	#include "bpr/core/agent_report.hpp"
	#include "bpr/core/check_failure.hpp"
	#include "bpr/core/diff_compute.hpp"
	#include "bpr/core/diff_line_matcher.hpp"
	#include "bpr/core/github_model.hpp"
	#include "bpr/core/returning_review.hpp"
	#include "github_application/first_answer_launch.hpp"
	#include "github_application/profile_hosts.hpp"
	#include "github_application/workbench_composition.hpp"

	#include <algorithm>
	#include <array>
	#include <span>
	#include <string_view>
	#include <utility>

namespace bpr::app {
	namespace {
		[[nodiscard]] auto hex(const core::git_commit_oid& aOid) -> std::string { return std::string{ core::canonical_hex(aOid).view() }; }

		[[nodiscard]] auto locator_of(const std::string& aRepository) -> std::optional<core::repository_locator>
		{
			const auto slash = aRepository.find('/');
			if (slash == std::string::npos || slash == 0U || slash + 1U >= aRepository.size()) {
				return std::nullopt;
			}
			return core::repository_locator{ .Owner = aRepository.substr(0U, slash), .Name = aRepository.substr(slash + 1U) };
		}

		/// \brief One changed file as the pressed What changed compares it.
		[[nodiscard]] auto compare_change_file(const application::returning_change_file& aFile, core::diff_line_matcher_port* aMatcher) -> core::returning_change_file
		{
			if (aFile.TooLarge) {
				return { .Path = aFile.Path, .Text = "File " + aFile.Path + " is too large to compare here\n" };
			}
			const auto asSpan = [](const std::optional<std::string>& aSide) -> std::optional<std::span<const std::uint8_t>> {
				return aSide ? std::optional{ std::span<const std::uint8_t>{ reinterpret_cast<const std::uint8_t*>(aSide->data()), aSide->size() } } : std::nullopt;
			};
			const auto options = core::diff_options{ };
			const auto left    = asSpan(aFile.Earlier);
			const auto right   = asSpan(aFile.Current);
			const auto key     = core::returning_comparison(aFile.Path, left, right, options);
			if (!key || aMatcher == nullptr) {
				return { .Path = aFile.Path };
			}
			auto       matching = application::diff_line_matching{ *aMatcher };
			const auto outcome  = core::compute_material_diff({ .Key = *key, .Options = options, .LeftBytes = left, .RightBytes = right, .Limits = core::diff_compute_limits{ } }, matching);
			return { .Path = aFile.Path, .Text = outcome.Result ? core::render_returning_change(aFile.Path, *outcome.Result) : "File " + aFile.Path + " changed and could not be compared\n" };
		}

		[[nodiscard]] auto listed_commits(const application::github_pull_request_snapshot& aSnapshot) -> std::vector<core::listed_commit>
		{
			auto commits = std::vector<core::listed_commit>{ };
			for (const auto& commit : aSnapshot.Commits) {
				auto listed = core::listed_commit{ .Oid = std::string{ commit.Oid.value() }, .Headline = commit.Headline };
				if (commit.Parents) {
					for (const auto& parent : *commit.Parents) {
						listed.Parents.emplace_back(parent.value());
					}
				}
				commits.push_back(std::move(listed));
			}
			return commits;
		}

		/// \brief The commits since the review, as the pressed answer lists
		/// them; the merges' counts and touched paths are a window's reads
		/// and are left out.
		[[nodiscard]] auto commit_listing(const application::github_pull_request_snapshot& aSnapshot, const std::string& aEarlier) -> std::string
		{
			const auto all   = listed_commits(aSnapshot);
			const auto from  = std::ranges::find(all, aEarlier, &core::listed_commit::Oid);
			auto       since = std::vector<core::listed_commit>{ from == all.end() ? all.begin() : std::next(from), all.end() };
			if (since.empty()) {
				return { };
			}
			auto oids  = std::vector<std::string>{ };
			auto files = std::vector<std::string>{ };
			for (const auto& commit : all) {
				oids.push_back(commit.Oid);
			}
			for (const auto& file : aSnapshot.Files) {
				files.push_back(file.Path);
			}
			auto text = core::render_commit_listing(core::fold_commit_listing(since, oids, aSnapshot.PullRequest.BaseRef, files, { }));
			if (text.size() > core::maximum_returning_change_bytes) {
				text.resize(core::maximum_returning_change_bytes);
				while (!text.empty() && (static_cast<unsigned char>(text.back()) & 0xC0U) == 0x80U) {
					text.pop_back();
				}
			}
			return text;
		}

		[[nodiscard]] auto thread_identity(const application::github_review_thread_record& aThread) -> std::string { return "review-thread:" + std::string{ aThread.Thread.value() }; }
	} // namespace

	/// \brief One preparation run, from its read to its answer.
	struct babysat_preparation_runner::job final : application::github_epoch_handoff_port,
												   application::epoch_projection_port,
												   application::agent_invocation_projection_port
	{
		enum class phase : std::uint8_t {
			reading,
			ingesting,
			material,
			launching,
			running,
			done,
		};

		/// \brief A conversation's lines then and now, as Was this addressed? reads them.
		struct thread_lines
		{
			std::string                          Identity;
			std::string                          Path;
			std::string                          Baseline;
			std::uint32_t                        ThenFirst = 0U;
			std::uint32_t                        ThenLast  = 0U;
			std::uint32_t                        NowFirst  = 0U;
			std::uint32_t                        NowLast   = 0U;
			bool                                 ThenKnown = false;
			bool                                 NowKnown  = false;
			std::optional<core::returning_lines> Then;
			std::optional<core::returning_lines> Now;
			std::uint32_t                        Pending = 0U;
		};

		job(babysat_preparation_runner_ports aPorts, babysat_preparation_runner_sources& aSources, application::babysat_preparation_launch aLaunch, application::babysat_preparation_completion aCompletion,
			core::application_session_id aReadSession, core::application_session_id aStackSession, std::string& aStopped)
			: Ports(std::move(aPorts))
			, Sources(aSources)
			, Launch(std::move(aLaunch))
			, Completion(std::move(aCompletion))
			, ReadSession(aReadSession)
			, StackSession(aStackSession)
			, Stopped(aStopped)
		{ }

		~job() override
		{
			*Alive = false;
			Stack.reset();
			Epoch.reset();
			Read.reset();
		}

		job(const job&)                    = delete;
		auto operator=(const job&) -> job& = delete;

		/// Starts the read; false when it cannot (no session, no pull request).
		[[nodiscard]] auto start() -> bool
		{
			const auto session = Ports.Host.accepted_profile_session();
			const auto locator = locator_of(Launch.Ref.Repository);
			if (!session || !locator || Launch.Ref.Number <= 0) {
				return stop("no session or no pull request");
			}
			try {
				Epoch = std::make_unique<application::epoch_application_host>(core::epoch_state{ .ApplicationSession = ReadSession }, Ports.Actors, Ports.Catalogs, Ports.Entropy, Ports.Clock,
																			  Ports.EpochEffects, Ports.DecisionLane, *this, application::epoch_host_limits{ }, Ports.Log);
			} catch (...) {
				return stop("no epoch consumer");
			}
			Read = std::make_shared<application::github_window_read_host>(
				core::bpr_window_context{ .Profile = Ports.Profile, .Window = core::bpr_window_id{ ReadSession.value() }, .Generation = core::bpr_window_generation{ 1U } }, ReadSession, Ports.Reads,
				Ports.DecisionLane,
				[this, alive = std::weak_ptr<bool>{ Alive }](const application::github_window_read_update& aUpdate) {
					if (const auto live = alive.lock(); live && *live) {
						observe_read(aUpdate);
					}
				},
				this, nullptr, nullptr, Ports.Log.get());
			if (!Read->adopt(*session)) {
				return stop("session refused");
			}
			Stopped = "reading";
			Read->dispatch(core::open_pull_request_intent{ .Repository = *locator, .Number = core::pull_request_number{ static_cast<std::uint32_t>(Launch.Ref.Number) } });
			if (Phase == phase::reading && !Read->state().PendingPullRequest) {
				return stop("read not started");
			}
			return true;
		}

		void observe_read(const application::github_window_read_update& aUpdate)
		{
			if (Phase == phase::reading && !Read->state().PendingPullRequest && !aUpdate.Transition.AcceptedSnapshot.has_value()) {
				fail("read ended without the pull request");
			}
		}

		void accept(application::accepted_pull_request_handoff aHandoff) override
		{
			if (Phase != phase::reading) {
				return;
			}
			Handoff = clone_without_smart_git(aHandoff);
			Phase   = phase::ingesting;
			Stopped = "ingesting";
			Epoch->accept(std::move(aHandoff));
			gather();
		}

		void invalidate(application::pull_request_authority_invalidation aInvalidation) override
		{
			if (Epoch != nullptr) {
				Epoch->invalidate(std::move(aInvalidation));
			}
			if (Phase != phase::done) {
				fail("the pull request's authority ended");
			}
		}

		void publish(const application::epoch_presentation_update& /*aUpdate*/) override
		{
			if (Phase == phase::ingesting) {
				gather();
			}
		}

		/// Once the head is ingested and compared: the question's material.
		void gather()
		{
			if (Phase != phase::ingesting || !Handoff) {
				return;
			}
			const auto& state = Epoch->state();
			if (state.Status == core::epoch_status::failed || state.Status == core::epoch_status::unavailable || state.Status == core::epoch_status::cancelled) {
				fail("epoch " + std::to_string(static_cast<int>(state.Status)));
				return;
			}
			if (!state.AcceptedRevision || state.AcceptedRevision->Head != Handoff->Head || state.PendingIngestion || !state.AcceptedComparison || !Read->accepted_snapshot()) {
				return;
			}
			// The answer is about the commit it was asked about: a head that
			// moved since is the next update's run.
			if (hex(Handoff->Head) != Launch.Head) {
				fail("the head moved");
				return;
			}
			Phase   = phase::material;
			Stopped = "material";
			switch (Launch.Kind) {
			case core::babysat_preparation_kind::what_changed:      read_what_changed(); return;
			case core::babysat_preparation_kind::was_addressed:     read_thread(); return;
			case core::babysat_preparation_kind::check_failure:     read_check(); return;
			case core::babysat_preparation_kind::evaluate_feedback: read_feedback(); return;
			}
		}

		void read_check()
		{
			auto inputs = std::vector<core::check_failure_input>{ };
			for (auto& failed : application::failed_checks(*Read->accepted_snapshot())) {
				if (failed.Input.Name == Launch.Subject) {
					inputs.push_back(std::move(failed.Input));
				}
			}
			Check = core::bound_check_failures(std::move(inputs), Launch.Head);
			if (!Check) {
				fail("the raised check is no longer failing");
				return;
			}
			launch();
		}

		void read_feedback()
		{
			const auto& snapshot = *Read->accepted_snapshot();
			if (!snapshot.PullRequest.Author || !core::same_login(snapshot.PullRequest.Author->Login, snapshot.Viewer.Login) || snapshot.PullRequest.State != application::github_pull_request_state::open) {
				fail("no longer an open pull request of mine");
				return;
			}
			const auto overview     = application::project_pull_request_overview(snapshot, { });
			auto       source       = application::feedback_source_of(snapshot, Launch.Ref.Host, &overview);
			const auto hooks        = Sources.Hooks ? Sources.Hooks() : core::writing_hook_settings{ };
			auto       instructions = std::string{ application::effective_writing_hook(hooks, core::writing_hook::local_feedback_evaluate) };
			auto       version      = std::string{ application::writing_hook_version_of(core::writing_hook::local_feedback_evaluate) };
			ReadingDraft            = true;
			Ports.LedgerEffects.post([this, alive = std::weak_ptr<bool>{ Alive }, decisions = &Ports.DecisionLane, root = Ports.ApplicationDataRoot, ref = Launch.Ref, feedbackSource = std::move(source), prompt = std::move(instructions), revision = std::move(version)]() mutable {
				auto question = std::optional<application::babysat_feedback_question>{ };
				try {
					if (auto store = adapters::sqlite::open_local_draft_store(root)) {
						question = application::prepare_babysat_feedback(*store, ref, feedbackSource, std::move(prompt), std::move(revision));
					}
				} catch (...) { }
				decisions->post([this, alive, prepared = std::move(question)]() mutable {
					if (const auto live = alive.lock(); live && *live) {
						ReadingDraft = false;
						if (Phase != phase::material) {
							return;
						}
						if (!prepared) {
							fail("no associated candidate or feedback to evaluate");
							return;
						}
						Feedback = std::move(prepared);
						launch();
					}
				});
			});
		}

		/// What changed since my review, as the press reads it, less the files
		/// the update decision found uninteresting.
		void read_what_changed()
		{
			const auto babysat = Sources.Babysat ? Sources.Babysat(Launch.Ref) : std::nullopt;
			const auto earlier = babysat && babysat->Memory.Update ? babysat->Memory.Update->Returning : babysat ? babysat->ReturningHead
																												 : std::string{ };
			const auto oid     = core::parse_git_commit_oid(earlier);
			if (!oid) {
				fail("no returning point");
				return;
			}
			if (babysat && babysat->Memory.Update) {
				for (const auto& file : babysat->Memory.Update->Uninteresting) {
					Uninteresting.push_back(file.Path);
				}
			}
			Earlier              = earlier;
			const auto& snapshot = *Read->accepted_snapshot();
			const auto  head     = Handoff->Head;
			const auto  plan     = core::plan_returning_change(earlier, hex(head), listed_commits(snapshot), snapshot.PullRequest.BaseRef);
			auto        request  = application::returning_change_request{ .WorkbenchAuthority = workbench_authority(*Handoff), .Head = head, .Depth = plan.Depth, .Outside = oid };
			auto        heads    = std::vector<std::pair<std::string, std::string>>{ };
			for (const auto& step : plan.Steps) {
				const auto parent = core::parse_git_commit_oid(step.Parent);
				const auto commit = core::parse_git_commit_oid(step.Commit);
				if (!parent || !commit) {
					fail("a commit since the review is not a commit ID");
					return;
				}
				request.Steps.push_back({ .Parent = *parent, .Commit = *commit });
				heads.emplace_back(step.Commit, step.Headline);
			}
			if (request.Steps.empty()) {
				keep_changes(core::returning_changes{ });
				return;
			}
			if (!plan.Listed) {
				for (const auto& file : snapshot.Files) {
					request.Paths.push_back(file.Path);
					if (file.PreviousPath) {
						request.Paths.push_back(*file.PreviousPath);
					}
				}
			}
			const auto admitted = Epoch->resolve_returning_change(std::move(request), [this, alive = std::weak_ptr<bool>{ Alive }, byCommit = plan.ByCommit, heads](const application::returning_change_observation& aRead) {
				if (const auto live = alive.lock(); !live || !*live || Phase != phase::material) {
					return;
				}
				if (aRead.Status != application::returning_change_status::resolved) {
					fail("the change since the review could not be read (" + std::to_string(static_cast<int>(aRead.Status)) + ")");
					return;
				}
				const auto matcher = core::make_xdiff_line_matcher();
				auto       steps   = std::vector<core::returning_commit_files>{ };
				for (std::size_t index = 0U; index < aRead.Steps.size() && index < heads.size(); ++index) {
					auto& step = steps.emplace_back(core::returning_commit_files{ .Commit = heads[index].first, .Headline = heads[index].second });
					for (const auto& file : aRead.Steps[index].Files) {
						// [[BPR-2562]]: the brief is about the interesting files.
						if (std::ranges::find(Uninteresting, file.Path) == Uninteresting.end()) {
							step.Files.push_back(compare_change_file(file, matcher.get()));
						}
					}
				}
				auto changes = byCommit ? core::bound_returning_commits(std::move(steps)) : core::bound_returning_changes(steps.empty() ? std::vector<core::returning_change_file>{ } : std::move(steps.front().Files));
				changes.FilesOmitted += aRead.FilesOmitted;
				keep_changes(std::move(changes));
			});
			if (!admitted) {
				fail("the change since the review was not admitted");
			}
		}

		void keep_changes(core::returning_changes aChanges)
		{
			const auto& snapshot = *Read->accepted_snapshot();
			const auto  viewer   = snapshot.Viewer.Login;
			auto        basis    = core::returning_basis::seen;
			for (const auto& review : snapshot.Reviews) {
				if (!viewer.empty() && review.Author && review.Author->Login == viewer && review.State != application::github_review_state::pending && review.Commit && review.Commit->value() == Earlier) {
					basis = core::returning_basis::review;
				}
			}
			Returning = core::supplement_returning{
				.Operation    = core::returning_operation::latest_upload,
				.EarlierHead  = Earlier,
				.CurrentHead  = hex(Handoff->Head),
				.Basis        = basis,
				.Changes      = std::move(aChanges.Text),
				.Commits      = commit_listing(snapshot, Earlier),
				.FilesShown   = aChanges.FilesShown,
				.FilesOmitted = aChanges.FilesOmitted,
			};
			launch();
		}

		/// Was this addressed?: the conversation, and its lines at the commit
		/// it started on and at the head, as the press reads them.
		void read_thread()
		{
			const auto& snapshot = *Read->accepted_snapshot();
			const auto  found    = std::ranges::find_if(snapshot.ReviewThreads, [this](const application::github_review_thread_record& aThread) { return thread_identity(aThread) == Launch.Subject; });
			if (found == snapshot.ReviewThreads.end() || found->Path.empty()) {
				fail("the conversation is no longer in the pull request");
				return;
			}
			const auto&                                      thread  = *found;
			const application::github_review_comment_record* opening = nullptr;
			auto                                             said    = std::vector<core::thread_baseline_comment>{ };
			for (const auto& comment : thread.Comments) {
				if (!comment.Deleted && opening == nullptr) {
					opening = &comment;
				}
				said.push_back({ .Deleted = comment.Deleted, .OriginalCommit = comment.Observation.OriginalCommit, .Commit = comment.Observation.Commit });
			}
			if (opening == nullptr) {
				fail("the conversation has no comment");
				return;
			}
			Conversation     = core::bound_conversation(application::read_conversation(thread));
			Lines.Identity   = Launch.Subject;
			Lines.Path       = thread.Path;
			Lines.Baseline   = core::thread_baseline(said);
			const auto last  = opening->OriginalLine ? opening->OriginalLine : thread.OriginalLine;
			const auto first = opening->Observation.OriginalStartLine ? opening->Observation.OriginalStartLine : last;
			if (last) {
				Lines.ThenFirst = *first;
				Lines.ThenLast  = *last;
				Lines.ThenKnown = true;
			}
			if (thread.Line && !thread.Outdated) {
				Lines.NowLast  = *thread.Line;
				Lines.NowFirst = thread.Comments.empty() || !thread.Comments.front().Observation.StartLine ? *thread.Line : *thread.Comments.front().Observation.StartLine;
				Lines.NowKnown = true;
			} else if (last) {
				Lines.NowFirst = *first;
				Lines.NowLast  = *last;
				Lines.NowKnown = true;
			}
			read_lines(true);
			read_lines(false);
			if (Lines.Pending == 0U) {
				keep_thread();
			}
		}

		void read_lines(const bool aThen)
		{
			if (!(aThen ? Lines.ThenKnown : Lines.NowKnown)) {
				return;
			}
			const auto commit = aThen ? core::parse_git_commit_oid(Lines.Baseline) : std::optional{ Handoff->Head };
			if (!commit) {
				return;
			}
			++Lines.Pending;
			auto       request  = application::permalink_source_request{ .WorkbenchAuthority = workbench_authority(*Handoff), .Head = Handoff->Head, .Commit = *commit, .Path = Lines.Path };
			const auto admitted = Epoch->resolve_permalink_source(std::move(request), [this, alive = std::weak_ptr<bool>{ Alive }, aThen, commitHex = hex(*commit)](const application::permalink_source_observation& aRead) {
				if (const auto live = alive.lock(); !live || !*live || Phase != phase::material) {
					return;
				}
				if (aRead.Status == application::permalink_source_status::resolved && aRead.Bytes) {
					(aThen ? Lines.Then : Lines.Now) = core::returning_excerpt(commitHex, Lines.Path, *aRead.Bytes, aThen ? Lines.ThenFirst : Lines.NowFirst, aThen ? Lines.ThenLast : Lines.NowLast);
				}
				if (--Lines.Pending == 0U) {
					keep_thread();
				}
			});
			if (!admitted) {
				--Lines.Pending;
			}
		}

		void keep_thread()
		{
			auto returning = core::supplement_returning{
				.Operation   = core::returning_operation::proposed_fix,
				.EarlierHead = Lines.Baseline,
				.CurrentHead = hex(Handoff->Head),
				.Then        = Lines.Then,
			};
			returning.Now = Lines.Now;
			if (!core::valid(returning)) {
				returning.Then.reset();
				returning.Now.reset();
			}
			Returning = std::move(returning);
			launch();
		}

		/// The stack the run is launched on, lent this read in its own name.
		void launch()
		{
			const auto agent = Sources.Agent ? Sources.Agent() : std::nullopt;
			if (!agent) {
				fail("no agent set up");
				return;
			}
			Agent               = *agent;
			Phase               = phase::launching;
			Stopped             = "launching";
			auto        seed    = Agent->Seed;
			const auto& handoff = *Handoff;
			seed.Ledger         = adapters::sqlite::review_ledger_configuration{
				.StorageRoot = Ports.ApplicationDataRoot,
				.Host        = std::string{ handoff.Hostname.value() },
				.Account     = std::to_string(handoff.Account.value()),
				.Repository  = handoff.Locator.Owner + "/" + handoff.Locator.Name,
				.PullRequest = static_cast<std::int64_t>(handoff.Number.value()),
			};
			seed.Private     = adapters::sqlite::private_review_configuration{ .Ledger = seed.Ledger, .Profile = Ports.Profile, .Host = handoff.Host, .Account = handoff.Account, .Repository = handoff.Repository, .PullRequest = handoff.PullRequest };
			const auto ports = review_agent_stack_ports{
				.Actors          = Ports.Actors,
				.Catalogs        = Ports.Catalogs,
				.Entropy         = Ports.Entropy,
				.Clock           = Ports.Clock,
				.EpochEffects    = Ports.EpochEffects,
				.AgentEffects    = Ports.AgentEffects,
				.LedgerEffects   = Ports.LedgerEffects,
				.DecisionLane    = Ports.DecisionLane,
				.LedgerFile      = Ports.LedgerFile,
				.WorkspaceParent = Ports.WorkspaceParent,
				.NativeSessions  = Ports.NativeSessions,
				.Log             = Ports.Log,
				.Insights        = Ports.Insights,
			};
			auto alive = std::weak_ptr<bool>{ Alive };
			Stack      = review_agent_stack::make(
				StackSession, std::move(seed), ports, *this, [] { },
				[this, alive] {
					Ports.DecisionLane.post([this, alive] {
						if (const auto live = alive.lock(); live && *live) {
							dispatch();
						}
					});
				});
			if (Stack == nullptr) {
				fail("no agent stack");
				return;
			}
			const auto& state = Epoch->state();
			auto        lent  = Ports.Host.lend_background_review_authority(Read, Stack->session(), [this, alive](application::lent_review_authority_end) {
				if (const auto live = alive.lock(); live && *live && Phase != phase::done) {
					fail("the lent authority ended");
				}
			});
			if (!lent) {
				fail("the review could not be lent");
				return;
			}
			const auto binding = core::agent_revision_binding{
				.Host        = state.Authority->Host,
				.Repository  = state.Authority->Repository,
				.PullRequest = state.Authority->PullRequest,
				.BaseOid     = state.AcceptedRevision->Base,
				.HeadOid     = state.AcceptedRevision->Head,
				.LeftEpoch   = state.AcceptedComparison->Left.Identity.Epoch,
				.RightEpoch  = state.AcceptedComparison->Right.Identity.Epoch,
			};
			Stack->lend(std::move(*lent), binding, core::explicit_comparison_selection{ .Left = state.AcceptedComparison->Left.Identity, .Right = state.AcceptedComparison->Right.Identity });
		}

		/// The stack accepted the review: the question is sent, once.
		void dispatch()
		{
			if (Phase != phase::launching || Stack == nullptr || !Agent) {
				return;
			}
			const auto observed = Stack->observed_review();
			if (!observed || !Stack->authorized()) {
				return;
			}
			const auto& [authority, binding] = *observed;
			const auto& snapshot             = *Read->accepted_snapshot();
			const auto  hooks                = Sources.Hooks ? Sources.Hooks() : core::writing_hook_settings{ };
			auto        observation          = application::agent_context_observation{
				.ApplicationSession = StackSession,
				.Binding            = binding,
				.PullRequestUrl     = "https://" + std::string{ Handoff->Hostname.value() } + "/" + Handoff->Locator.Owner + "/" + Handoff->Locator.Name + "/pull/" + std::to_string(Handoff->Number.value()),
				.ChatMessage        = Check ? std::string{ "Why did this check fail?" } : Feedback ? std::string{ "Evaluate feedback" }
					: Launch.Kind == core::babysat_preparation_kind::what_changed                  ? std::string{ "What changed since my review" }
																								   : std::string{ "Was this addressed?" },
				.EntryPoint         = Launch.EntryPoint.value_or(core::agent_entry_point::ask_about_selection),
			};
			observation.CheckFailure = Check;
			observation.Returning    = Returning;
			observation.Conversation = Conversation;
			// The review brief, as a press's: the returning question's own
			// prompt is its instructions, so no review skill rides with it, and
			// a fresh first answer carries no earlier conversation.
			auto brief          = application::read_review_brief(snapshot, std::nullopt);
			brief.CommentFormat = application::suggested_comment_format(hooks);
			if (!brief.CommentFormat) {
				brief.CommentFormat = application::suggested_comment_format(core::writing_hook_settings{ });
			}
			observation.Brief = core::bound_review_brief(std::move(brief));
			if (observation.Brief) {
				observation.Brief->Conversation.clear();
				observation.Brief->ConversationOmitted = 0U;
			}
			const auto& entry      = Agent->Entry;
			auto        invocation = application::agent_invocation_request{
				.ApplicationSession = StackSession,
				.Authority          = authority,
				.Profile            = Agent->Profile,
				.Context            = std::move(observation),
				.RequestedSettings  = Agent->Requested,
			};
			invocation.McpServers    = core::agent_mcp_servers::off;
			invocation.WebSearch     = core::agent_web_search::off;
			invocation.Instructions  = entry.Instructions;
			invocation.SkillDelivery = entry.Skills;
			invocation.Prepared      = true;
			const auto declared      = application::agent_tab_turn_declaration_of(invocation.Context.EntryPoint, std::nullopt);
			const auto own           = std::array{ std::string_view{ invocation.Context.ChatMessage } };
			invocation.WritingStyle  = application::agent_tab_instructions(hooks, application::prompt_feature_audience{ .HumanAudience = true, .PostedComments = true }, declared.Result,
																		   declared.OwnWords ? std::span<const std::string_view>{ own } : std::span<const std::string_view>{ });
			invocation.Path          = core::agent_run_path::agent_tab;
			apply_first_answer_launch(invocation, Agent->Profile, entry.Protocol, hooks);
			if (Check) {
				invocation.WritingOnly = true;
				invocation.SystemInstructions += "\nBegin with exactly one verdict followed by a period. Choose from caused by this change, unrelated, flaky, stale base, cannot tell. This unattended run has no tools. Use only the supplied evidence. For a build reported by an external server, begin with cannot tell and explain which log you could not read.";
			}
			if (Feedback) {
				invocation.WritingOnly            = true;
				invocation.Path                   = core::agent_run_path::address_feedback_run;
				invocation.SystemInstructions     = std::move(Feedback->Request.Instructions);
				invocation.PreparedFeedbackPrompt = std::move(Feedback->Request.Text);
				invocation.WritingStyle           = application::writing_style_for(hooks, true);
			}
			Phase   = phase::running;
			Stopped = "running";
			Stack->dispatch(std::move(invocation));
		}

		// agent_invocation_projection_port: the run's events reach the answer
		// and nothing else.
		void offer(std::span<const core::agent_profile> /*aProfiles*/) override { }
		void refuse(const std::string_view aReason) override
		{
			if (Phase == phase::running || Phase == phase::launching) {
				fail("refused: " + std::string{ aReason });
			}
		}
		void admit(const application::agent_invocation_projection_identity& /*aIdentity*/) override { }
		void start(const application::agent_invocation_projection_identity& /*aIdentity*/, const application::prepared_workspace& /*aWorkspace*/) override { }
		void stream(const application::agent_invocation_projection_identity& /*aIdentity*/, const application::agent_stream_event& aEvent) override
		{
			if (Phase == phase::running && aEvent.Kind == application::agent_stream_kind::text) {
				Answer += aEvent.Text;
			}
		}
		void finish(const application::agent_invocation_projection_identity& /*aIdentity*/, const application::agent_run_result& aResult) override
		{
			if (Phase != phase::running) {
				return;
			}
			auto answer = application::babysat_preparation_answer{ .Cost = aResult.TurnCost };
			if (aResult.Outcome == application::agent_run_outcome::success) {
				if (Answer.empty()) {
					for (const auto& item : aResult.AssistantItems) {
						Answer += item;
					}
				}
				answer.End  = application::babysat_preparation_end::answered;
				answer.Text = std::move(Answer);
				if (Feedback) {
					answer.Feedback = std::move(Feedback->Binding);
				}
			} else if (aResult.ProtocolFailure == application::agent_protocol_failure::usage_limit) {
				answer.End = application::babysat_preparation_end::usage_limited;
			}
			Stopped = std::string{ "finished " } + std::string{ application::name(aResult.Outcome) };
			complete(std::move(answer));
		}
		void present_session_catalog(const application::agent_session_catalog_projection& /*aProjection*/) override { }

		void fail(std::string aWhy)
		{
			Stopped = std::move(aWhy);
			complete({ .End = application::babysat_preparation_end::failed });
		}

		void complete(application::babysat_preparation_answer aAnswer)
		{
			if (Phase == phase::done) {
				return;
			}
			Phase       = phase::done;
			auto answer = std::exchange(Completion, { });
			end();
			if (answer) {
				answer(std::move(aAnswer));
			}
		}

		/// Stops the run's machinery; the job is let go once it is quiet.
		void end()
		{
			Phase      = phase::done;
			Completion = { };
			if (Stack != nullptr) {
				Stack->cancel();
				Stack->shutdown();
			}
			if (Read != nullptr) {
				Read->shutdown();
			}
			if (Epoch != nullptr) {
				Epoch->shutdown();
			}
		}

		[[nodiscard]] auto stop(std::string aWhy) -> bool
		{
			Stopped = std::move(aWhy);
			end();
			return false;
		}

		[[nodiscard]] auto quiescent() const -> bool
		{
			return Phase == phase::done && !ReadingDraft && (Stack == nullptr || Stack->is_quiescent()) && (Read == nullptr || Read->is_quiescent()) && (Epoch == nullptr || Epoch->is_quiescent());
		}

		babysat_preparation_runner_ports                          Ports;
		babysat_preparation_runner_sources&                       Sources;
		application::babysat_preparation_launch                   Launch;
		application::babysat_preparation_completion               Completion;
		core::application_session_id                              ReadSession;
		core::application_session_id                              StackSession;
		std::string&                                              Stopped;
		phase                                                     Phase = phase::reading;
		std::shared_ptr<bool>                                     Alive = std::make_shared<bool>(true);
		std::optional<application::accepted_pull_request_handoff> Handoff;
		std::optional<babysat_preparation_agent_context>          Agent;
		std::string                                               Earlier;
		std::vector<std::string>                                  Uninteresting;
		thread_lines                                              Lines;
		std::optional<core::supplement_returning>                 Returning;
		std::optional<core::supplement_conversation>              Conversation;
		std::optional<core::supplement_check_failure>             Check;
		std::optional<application::babysat_feedback_question>     Feedback;
		bool                                                      ReadingDraft = false;
		std::string                                               Answer;
		// Declared in dependency order: the stack goes first, then the read.
		std::shared_ptr<application::github_window_read_host> Read;
		std::unique_ptr<application::epoch_application_host>  Epoch;
		std::unique_ptr<review_agent_stack>                   Stack;
	};

	babysat_preparation_runner::babysat_preparation_runner(babysat_preparation_runner_sources aSources)
		: Sources(std::move(aSources))
	{ }

	babysat_preparation_runner::~babysat_preparation_runner()
	{
		*Alive = false;
		shutdown();
	}

	void babysat_preparation_runner::prepare(application::babysat_preparation_launch aLaunch, application::babysat_preparation_completion aCompletion)
	{
		reap();
		const auto ports = Sources.Ports ? Sources.Ports() : std::nullopt;
		if (Closing || Active != nullptr || !ports || (aLaunch.Kind != core::babysat_preparation_kind::evaluate_feedback && !aLaunch.EntryPoint) || !aCompletion) {
			Stopped = Closing ? "closing" : Active != nullptr ? "a run is still going"
				: !ports                                      ? "the profile is not composed"
															  : "no pressed control";
			if (aCompletion) {
				aCompletion({ .End = application::babysat_preparation_end::failed });
			}
			return;
		}
		// Above every window's session, a review agent runtime's and the
		// update reader's.
		LastSession += 2U;
		const auto readSession  = core::application_session_id{ (std::uint64_t{ 1U } << 42U) + LastSession };
		const auto stackSession = core::application_session_id{ (std::uint64_t{ 1U } << 42U) + LastSession + 1U };
		auto       completion   = [this, alive = std::weak_ptr<bool>{ Alive }, done = std::move(aCompletion)](application::babysat_preparation_answer aAnswer) {
			if (const auto live = alive.lock(); live && *live && Active != nullptr) {
				Retiring.push_back(std::move(Active));
			}
			done(std::move(aAnswer));
		};
		Active = std::make_unique<job>(*ports, Sources, std::move(aLaunch), std::move(completion), readSession, stackSession, Stopped);
		if (!Active->start()) {
			auto failed = std::exchange(Active->Completion, { });
			Retiring.push_back(std::move(Active));
			if (failed) {
				failed({ .End = application::babysat_preparation_end::failed });
			}
		}
	}

	void babysat_preparation_runner::cancel(const std::uint64_t aRun)
	{
		if (Active != nullptr && Active->Launch.Run == aRun) {
			Active->Stopped = "cancelled";
			Active->end();
			Retiring.push_back(std::move(Active));
		}
		reap();
	}

	void babysat_preparation_runner::shutdown()
	{
		if (Closing) {
			return;
		}
		Closing = true;
		if (Active != nullptr) {
			Active->end();
			Retiring.push_back(std::move(Active));
		}
		reap();
	}

	auto babysat_preparation_runner::is_quiescent() const -> bool
	{
		return Active == nullptr && std::ranges::all_of(Retiring, [](const std::unique_ptr<job>& aJob) { return aJob->quiescent(); });
	}

	void babysat_preparation_runner::retry_cleanup()
	{
		for (const auto& retiring : Retiring) {
			if (retiring->Stack != nullptr) {
				retiring->Stack->retry_cleanup();
			}
		}
		reap();
	}

	auto babysat_preparation_runner::stopped() const -> const std::string& { return Stopped; }

	void babysat_preparation_runner::reap()
	{
		std::erase_if(Retiring, [](const std::unique_ptr<job>& aJob) { return aJob->quiescent(); });
	}
} // namespace bpr::app
#endif
