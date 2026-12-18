#include "bpr/application/local_draft_change_host.hpp"

#include "bpr/core/feedback_fix.hpp"
#include "bpr/core/feedback_result.hpp"

#include <algorithm>
#include <atomic>
#include <mutex>
#include <ranges>
#include <span>
#include <stop_token>
#include <utility>

namespace bpr::application {
	namespace {
		using bytes = std::vector<std::uint8_t>;

		/// A file's bytes as a record or an observation reads them: absent,
		/// its bytes, or not readable (a link, a folder, past the bound).
		struct read_side
		{
			std::optional<bytes> Bytes;
			bool                 Known = true;
		};

		/// [[BPR-2664]]. Why Git's read failed, after the sentence that says
		/// what could not be read: the actual reason, never only "could not".
		[[nodiscard]] auto said(const author_git_error& aError) -> std::string
		{
			switch (aError.Failure) {
			case author_git_failure::timeout:     return " Git did not answer in time.";
			case author_git_failure::cancelled:   return " The read was stopped.";
			case author_git_failure::bounds:      return " Git's answer was larger than can be read.";
			case author_git_failure::unavailable:
			case author_git_failure::start:       return " Git could not be started.";
			case author_git_failure::malformed:   return " Git's answer could not be understood.";
			case author_git_failure::failed:      break;
			}
			auto message = aError.Message.substr(0U, aError.Message.find('\n'));
			if (message.size() > 300U) {
				message.resize(300U);
			}
			return message.empty() ? std::string{ " Git failed." } : " Git said: " + message;
		}

		[[nodiscard]] auto read_disk(worktree_file_port& aFiles, const std::string& aRoot, const std::string& aPath) -> read_side
		{
			auto file = aFiles.read(aRoot, aPath, core::maximum_recorded_file_bytes);
			if (!file) {
				return { .Known = false };
			}
			if (!file->Exists) {
				return { };
			}
			if (!file->Regular || file->Link) {
				return { .Known = false };
			}
			return { .Bytes = std::move(file->Bytes) };
		}

		/// What recording the worktree found.
		struct recording
		{
			std::optional<core::recorded_worktree> Record;
			std::optional<core::git_commit_oid>    TrackingTip;
			std::string                            Failure;
		};

		/// What observing the worktree after a run found.
		struct observation
		{
			std::vector<core::run_change> Changes;
			core::change_run_ref_report   Report;
			std::string                   Failure;
			/// [[BPR-2602]]. The run left a clean merge (`core::update_settled`).
			bool                                Settled = false;
			std::optional<core::history_result> History;
		};

		/// [[BPR-2070]]. Facts from Git, even when the agent claims success.
		[[nodiscard]] auto observe_history(author_git_port& aGit, const std::string& aRoot, core::change_run_kind aKind,
										   const core::history_target& aTarget, const core::local_worktree_status& aStatus) -> core::history_observation
		{
			auto busy = aGit.history_in_progress(aRoot, { });
			if (!busy || !aStatus.Head) {
				return { };
			}
			if (!busy->empty()) {
				return { .InProgress = std::move(*busy) };
			}
			const auto head = *aStatus.Head;
			if (aKind == core::change_run_kind::squash) {
				auto previous = aGit.count_commits(aRoot, aTarget.Head, aTarget.Base, { });
				auto current  = aGit.count_commits(aRoot, head, aTarget.Base, { });
				auto missing  = aGit.count_commits(aRoot, aTarget.Base, head, { });
				auto files    = aGit.changed_between(aRoot, aTarget.Head, head, { });
				if (!previous || !current || !files || !missing || *missing != 0U) {
					return { };
				}
				return { .Complete = true, .Identical = files->empty(), .Before = *previous, .After = *current };
			}
			auto tip = aGit.ref_tip(aRoot, "refs/remotes/" + aTarget.Remote + "/" + aTarget.Target, { });
			if (!tip || !*tip) {
				return { };
			}
			auto missing = aGit.count_commits(aRoot, **tip, head, { });
			if (!missing || *missing != 0U) {
				return { };
			}
			if (aKind == core::change_run_kind::merge_target) {
				const auto lost = aGit.count_commits(aRoot, aTarget.Head, head, { });
				if (!lost || *lost != 0U) {
					return { };
				}
			}
			auto ours   = aGit.changed_between(aRoot, aTarget.Base, aTarget.Head, { });
			auto theirs = aGit.changed_between(aRoot, aTarget.Base, **tip, { });
			if (!ours || !theirs) {
				return { };
			}
			return { .Complete = true, .DraftPaths = std::move(*ours), .TargetPaths = std::move(*theirs), .TargetTip = **tip };
		}

		/// What a Revert did.
		struct reverting
		{
			std::string                         Path;
			std::optional<core::revert_refusal> Refusal;
			std::string                         Failure;
		};
	}

	auto name(const local_change_stage aStage) noexcept -> std::string_view
	{
		switch (aStage) {
		case local_change_stage::idle:       return "idle";
		case local_change_stage::granting:   return "granting";
		case local_change_stage::confirming: return "confirming";
		case local_change_stage::recording:  return "recording";
		case local_change_stage::running:    return "running";
		case local_change_stage::observing:  return "observing";
		}
		return "idle";
	}

	auto running(const local_change_projection& aProjection) noexcept -> bool
	{
		return aProjection.Stage == local_change_stage::recording || aProjection.Stage == local_change_stage::running || aProjection.Stage == local_change_stage::observing;
	}

	struct local_draft_change_host::implementation : std::enable_shared_from_this<implementation>
	{
		implementation(author_git_port& aGit, worktree_file_port& aFiles, std::shared_ptr<diff_line_matcher_port> aMatcher, effect_executor& aEffects, decision_executor& aDecisions,
					   local_change_port& aPort, local_change_grants aGrants)
			: Git{ aGit }
			, Files{ aFiles }
			, Matcher{ std::move(aMatcher) }
			, Effects{ aEffects }
			, Decisions{ aDecisions }
			, Port{ aPort }
			, Grants{ std::move(aGrants) }
		{
		}

		author_git_port&                        Git;
		worktree_file_port&                     Files;
		std::shared_ptr<diff_line_matcher_port> Matcher;
		effect_executor&                        Effects;
		decision_executor&                      Decisions;
		local_change_port&                      Port;
		local_change_grants                     Grants;
		local_draft_agent_runner                Runner;
		effect_executor*                        AgentLane = nullptr;
		local_change_facts                      Facts;
		local_change_recheck                    Recheck;

		local_change_projection    Projection;
		std::uint64_t              Generation = 0U;
		bool                       Stopped    = false;
		std::mutex                 EffectMutex;
		std::stop_source           Stop;
		std::atomic_size_t         Outstanding{ 0U };
		std::atomic<std::uint64_t> PresentSequence{ 0U };
		/// The press waiting on a question, and the agent it goes to.
		std::optional<local_change_ask>        Ask;
		local_change_agent                     Agent;
		bool                                   RewriteAsked = false;
		std::optional<core::recorded_worktree> Recorded;
		/// RFC-BPR-0145 ([[BPR-2572]]). The last run's changes, as they were
		/// when a run that leaves hand edits was pressed.
		std::vector<core::run_change> Earlier;

		void publish()
		{
			++Projection.Revision;
			Port.publish(Projection);
		}

		/// [[BPR-2664]]. What the run would have been asked, for a run that
		/// never reached the agent.
		[[nodiscard]] auto request_of(const local_change_ask& aAsk, const local_change_agent& aAgent) const -> core::change_run_request
		{
			return core::compose_change_run_request({ .Kind             = aAsk.Kind,
													  .Title            = Projection.Subject.Title,
													  .SourceBranch     = Projection.Subject.SourceBranch,
													  .Words            = aAsk.Words,
													  .Subject          = aAsk.Subject,
													  .Path             = aAsk.Path,
													  .FirstLine        = aAsk.FirstLine,
													  .LastLine         = aAsk.LastLine,
													  .Builds           = aAgent.Builds,
													  .PullRequest      = aAsk.PullRequest,
													  .TargetRepository = aAsk.TargetRepository,
													  .TargetRef        = aAsk.TargetRef,
													  .ExpectedHead     = aAsk.ExpectedHead,
													  .Guidance         = aAsk.Guidance,
													  .Data             = aAsk.Data });
		}

		/// [[BPR-2664]]. A run that was asked and did not start: shown as
		/// such, with the reason, and kept as a turn of the draft's changes
		/// where an agent was chosen. Before, only `Failure` was set, and
		/// nothing showed it.
		void refuse(const local_change_ask& aAsk, const local_change_agent& aAgent, std::string aFailure)
		{
			const auto kind     = aAsk.Kind;
			auto       question = request_of(aAsk, aAgent).Question;
			auto       turn     = local_change_turn{ .Agent      = aAgent.Agent,
													 .AgentName  = aAgent.AgentName,
													 .Question   = question,
													 .Answer     = "BetterPullReview did not start this run. " + aFailure,
													 .Kind       = kind,
													 .Note       = aAsk.Note,
													 .NotStarted = true };
			settle(std::move(aFailure));
			Projection.Kind     = kind;
			Projection.Refused  = kind;
			Projection.Question = std::move(question);
			Projection.Answer.clear();
			Projection.Ended.reset();
			Projection.Changes.clear();
			Projection.Report.clear();
			Projection.Unasked = false;
			if (!turn.Agent.empty()) {
				Port.record(turn);
			}
			publish();
		}

		void settle(std::string aFailure = { })
		{
			Projection.Stage = local_change_stage::idle;
			Projection.GrantQuestion.clear();
			Projection.ConfirmQuestion.clear();
			Projection.Activity.reset();
			Projection.Failure = std::move(aFailure);
			Ask.reset();
			Recorded.reset();
		}

		/// Runs `aEffect` on `aLane` (the effect lane by default), then
		/// `aThen` on the decision lane while the same draft is open.
		template <typename TEffect, typename TThen>
		void run(TEffect aEffect, TThen aThen, effect_executor* const aLane = nullptr)
		{
			if (Stopped || !Projection.Active) {
				return;
			}
			auto self  = shared_from_this();
			auto bound = Projection.Subject;
			++Outstanding;
			(aLane != nullptr ? *aLane : Effects).post([self, effect = std::move(aEffect), then = std::move(aThen), generation = Generation, subject = std::move(bound), token = Stop.get_token()]() mutable {
				auto result = [&] {
					if (self->Stopped) {
						return decltype(effect(*self, subject, token)){ };
					}
					return effect(*self, subject, token);
				}();
				self->Decisions.post([host = self, finish = std::move(then), outcome = std::move(result), generation]() mutable {
					--host->Outstanding;
					if (host->Stopped || generation != host->Generation) {
						return;
					}
					finish(*host, std::move(outcome));
				});
			});
		}

		[[nodiscard]] auto agent_ready() const -> bool { return static_cast<bool>(Runner) && AgentLane != nullptr; }

		void start(local_change_ask aAsk, local_change_agent aAgent)
		{
			if (!Projection.Active || Projection.Stage != local_change_stage::idle) {
				if (running(Projection)) {
					Projection.Failure = std::string{ core::change_run_exclusion_words };
					publish();
				}
				return;
			}
			auto facts    = Facts ? Facts() : core::change_run_facts{ };
			facts.Agent   = facts.Agent && agent_ready() && !aAgent.Agent.empty();
			facts.Running = facts.Running || running(Projection);
			if (const auto block = core::decide_change_run(aAsk.Kind, facts); block != core::change_run_block::none) {
				// [[BPR-2664]]. Said as a run that did not start, where it is read.
				refuse(aAsk, aAgent, core::change_run_block_words(block, Projection.Subject.SourceBranch));
				return;
			}
			Projection.Failure.clear();
			Projection.Refused.reset();
			Projection.RevertPath.clear();
			Projection.RevertRefusal.clear();
			if (core::history_run(aAsk.Kind) && aAsk.Kind != core::change_run_kind::update_from_target && (!aAsk.History || aAsk.History->Head != facts.CandidateHead || aAsk.History->Remote.empty() || aAsk.History->Target.empty())) {
				Projection.Failure = "Refresh the draft to confirm the branch and target before changing history.";
				publish();
				return;
			}
			if (aAsk.History) {
				if (!core::history_run(aAsk.Kind) || aAsk.Kind == core::change_run_kind::update_from_target) {
					Projection.Failure = "This operation cannot rewrite a draft.";
					publish();
					return;
				}
				aAsk.Subject          = core::canonical_hex(aAsk.History->Base).view();
				aAsk.ExpectedHead     = core::canonical_hex(aAsk.History->Head).view();
				aAsk.TargetRepository = aAsk.History->Remote;
				aAsk.TargetRef        = aAsk.History->Target;
			}
			Projection.Kind = aAsk.Kind;
			Earlier         = aAsk.LeaveHandEdits ? Projection.Changes : std::vector<core::run_change>{ };
			Ask             = std::move(aAsk);
			Agent           = std::move(aAgent);
			// [[BPR-2663]]. Whose turn the session shows.
			Projection.AgentName = Agent.AgentName.empty() ? Agent.Agent : Agent.AgentName;
			// The first change run for this draft and agent asks.
			if (!Grants.Granted || !Grants.Granted(Projection.Subject.Draft, Agent.Agent)) {
				Projection.Stage         = local_change_stage::granting;
				Projection.GrantQuestion = core::worktree_grant_question(Agent.AgentName.empty() ? Agent.Agent : Agent.AgentName, Projection.Subject.Worktree, Agent.Builds);
				publish();
				return;
			}
			begin();
		}

		/// [[BPR-2664]]. A feedback fix is decided once more from what is read
		/// again now (GitHub's branch), so a pull request that moved since the
		/// window last looked does not take a run it cannot push.
		void begin()
		{
			if (!Ask || Ask->Kind != core::change_run_kind::fix_feedback || !Recheck) {
				record();
				return;
			}
			Projection.Stage = local_change_stage::recording;
			Projection.Ended.reset();
			Projection.Answer.clear();
			publish();
			auto owner = shared_from_this();
			Recheck([owner, generation = Generation] {
				owner->Decisions.post([host = owner, generation] {
					if (host->Stopped || generation != host->Generation || host->Projection.Stage != local_change_stage::recording || !host->Ask) {
						return;
					}
					auto facts    = host->Facts ? host->Facts() : core::change_run_facts{ };
					facts.Agent   = facts.Agent && host->agent_ready();
					facts.Running = false;
					if (const auto block = core::decide_change_run(host->Ask->Kind, facts); block != core::change_run_block::none) {
						const auto ask   = *host->Ask;
						const auto agent = host->Agent;
						host->refuse(ask, agent, core::change_run_block_words(block, host->Projection.Subject.SourceBranch));
						return;
					}
					host->record();
				});
			});
		}

		void answer_grant(const bool aAllow)
		{
			if (Projection.Stage != local_change_stage::granting || !Ask) {
				return;
			}
			if (!aAllow) {
				// Declining starts nothing.
				settle();
				publish();
				return;
			}
			if (Grants.Remember) {
				Grants.Remember(Projection.Subject.Draft, Agent.Agent, true);
			}
			Projection.GrantQuestion.clear();
			begin();
		}

		/// Records the branch, its head, every branch and tag and the bytes
		/// of every uncommitted file, on the effect lane.
		void record(const bool aConfirmed = false)
		{
			Projection.Stage = local_change_stage::recording;
			Projection.Changes.clear();
			Projection.Left.clear();
			Projection.Report.clear();
			Projection.PreviousHead.reset();
			Projection.Unasked = false;
			Projection.Settled = false;
			Projection.Answer.clear();
			Projection.Ended.reset();
			Projection.Refused.reset();
			Projection.Shown.clear();
			Projection.Presented.reset();
			publish();
			run(
				[history = Ask->History, kind = Ask->Kind](implementation& aSelf, const local_change_subject& aSubject, const std::stop_token aStop) -> recording {
					const auto lock   = std::scoped_lock{ aSelf.EffectMutex };
					auto       status = aSelf.Git.status(aSubject.Worktree, aStop);
					if (!status) {
						// [[BPR-2664]]. Git's own reason, where it gave one.
						return { .Failure = "The worktree could not be read, so nothing ran." + said(status.error()) };
					}
					auto tracking = std::optional<core::git_commit_oid>{ };
					if (history) {
						if (core::rewrites_commits(kind)) {
							const auto& branch = history->HostedBranch.empty() ? aSubject.SourceBranch : history->HostedBranch;
							const auto  tip    = aSelf.Git.ref_tip(aSubject.Worktree, "refs/remotes/" + history->Remote + "/" + branch, aStop);
							if (!tip) {
								return { .Failure = "Git could not check the last observed hosted branch. Nothing ran." };
							}
							tracking = *tip;
						}
						const auto busy = aSelf.Git.history_in_progress(aSubject.Worktree, aStop);
						if (!busy || !busy->empty()) {
							return { .Failure = busy ? *busy : "Git could not check for a merge or rebase. Nothing ran." };
						}
						const auto tracked = !status->Staged.empty() || std::ranges::any_of(status->Unstaged, [](const auto& aFile) { return aFile.Status != core::local_file_status::untracked; });
						const auto block   = core::decide_change_run(kind, { .Branch = status->Branch, .SourceBranch = aSubject.SourceBranch, .TrackedChanges = tracked, .Head = status->Head, .CandidateHead = history->Head });
						if (block != core::change_run_block::none) {
							return { .Failure = core::change_run_block_words(block, aSubject.SourceBranch) };
						}
					}
					auto refs = aSelf.Git.refs(aSubject.Worktree, aStop);
					if (!refs) {
						return { .Failure = refs.error().Failure == author_git_failure::bounds
											   ? "The worktree has more than " + std::to_string(core::maximum_read_refs) + " branches and tags, more than a run can read, so nothing ran."
											   : "The worktree's branches and tags could not be read, so nothing ran." + said(refs.error()) };
					}
					auto attempts = std::vector<core::capture_attempt>{ };
					for (auto& path : core::uncommitted_paths(*status)) {
						auto side = read_disk(aSelf.Files, aSubject.Worktree, path);
						attempts.push_back({ .Path = std::move(path), .Bytes = std::move(side.Bytes), .Captured = side.Known });
					}
					auto record = core::record_worktree(status->Branch, status->Head, std::move(*refs), std::move(attempts));
					if (!record) {
						return { .Failure = "The worktree has more than " + std::to_string(core::maximum_read_refs) + " branches and tags, more than a run can record, so nothing ran." };
					}
					return { .Record = std::move(record), .TrackingTip = tracking };
				},
				[aConfirmed](implementation& aSelf, recording aRecording) {
					if (!aRecording.Record) {
						const auto ask   = *aSelf.Ask;
						const auto agent = aSelf.Agent;
						aSelf.refuse(ask, agent, aRecording.Failure.empty() ? std::string{ "The worktree could not be recorded, so nothing ran." } : std::move(aRecording.Failure));
						return;
					}
					const auto warning = aSelf.Ask->History ? core::history_question(aSelf.Ask->Kind, *aSelf.Ask->History, aRecording.TrackingTip) : std::string{ };
					const auto changed = aConfirmed && (aSelf.Recorded->Uncaptured != aRecording.Record->Uncaptured || (!warning.empty() && !aSelf.RewriteAsked));
					aSelf.Recorded     = std::move(aRecording.Record);
					aSelf.RewriteAsked = !warning.empty();
					if (aSelf.Ask->History && (!aConfirmed || changed)) {
						if (!warning.empty()) {
							aSelf.Projection.Stage           = local_change_stage::confirming;
							aSelf.Projection.ConfirmQuestion = warning;
							if (!aSelf.Recorded->Uncaptured.empty()) {
								aSelf.Projection.ConfirmQuestion += "\n\n" + core::uncaptured_question(aSelf.Recorded->Uncaptured);
							}
							aSelf.publish();
							return;
						}
					}
					if (!aSelf.Recorded->Uncaptured.empty() && (!aConfirmed || changed)) {
						aSelf.Projection.Stage           = local_change_stage::confirming;
						aSelf.Projection.ConfirmQuestion = core::uncaptured_question(aSelf.Recorded->Uncaptured);
						aSelf.publish();
						return;
					}
					aSelf.launch();
				});
		}

		void answer_confirm(const bool aGo)
		{
			if (Projection.Stage != local_change_stage::confirming || !Ask || !Recorded) {
				return;
			}
			if (!aGo) {
				settle();
				publish();
				return;
			}
			Projection.ConfirmQuestion.clear();
			if (Ask->History) {
				// The author may have changed the worktree while deciding.
				record(true);
				return;
			}
			launch();
		}

		void launch()
		{
			if (!agent_ready() || !Ask || !Recorded) {
				if (Ask) {
					const auto ask   = *Ask;
					const auto agent = Agent;
					refuse(ask, agent, "No agent can be asked now.");
					return;
				}
				settle("No agent can be asked now.");
				publish();
				return;
			}
			// RFC-BPR-0145 ([[BPR-2572]]). What I edited by hand since the last
			// run, and did not choose, the run is told to leave.
			if (Ask->LeaveHandEdits) {
				auto left = core::hand_edited(Earlier, *Recorded);
				std::erase_if(left, [this](const std::string& aPath) { return std::ranges::find(Ask->Chosen, aPath) != Ask->Chosen.end(); });
				Ask->Data += core::feedback_leave_data(left);
				Projection.Left = std::move(left);
			}
			Earlier.clear();
			const auto request = request_of(*Ask, Agent);
			if (Ask->History) {
				const auto facts = Facts ? Facts() : core::change_run_facts{ };
				if (!Grants.Granted || !Grants.Granted(Projection.Subject.Draft, Agent.Agent) || core::decide_change_run(Ask->Kind, facts) != core::change_run_block::none || facts.CandidateHead != Ask->History->Head) {
					const auto ask   = *Ask;
					const auto agent = Agent;
					refuse(ask, agent, "The draft changed before the run could start. Refresh and try again.");
					return;
				}
			}
			Projection.Stage    = local_change_stage::running;
			Projection.Question = request.Question;
			Projection.Activity.reset();
			publish();
			auto owner       = shared_from_this();
			auto planned     = local_draft_agent_run{ .Agent        = Agent.Agent,
													  .AgentName    = Agent.AgentName,
													  .Profile      = Agent.Profile,
													  .Prompt       = request.Text,
													  .Instructions = request.Instructions,
													  .Path         = core::agent_run_path::self_review_loop,
													  .Handle       = Agent.Handle,
													  .Draft        = Projection.Subject.Draft,
													  .Delivery     = Agent.Delivery,
													  .Folder       = Projection.Subject.Worktree,
													  .Builds       = Agent.Builds,
													  .Change       = true,
													  // [[BPR-2602]]. A history run may run the author's Git.
													  .Git            = core::history_run(Ask->Kind),
													  .RewriteHistory = core::rewrites_commits(Ask->Kind) };
			planned.Progress = [owner, generation = Generation](const core::agent_turn_activity& aActivity) {
				owner->Decisions.post([host = owner, activity = aActivity, generation] {
					if (!host->Stopped && generation == host->Generation && host->Projection.Stage == local_change_stage::running) {
						host->Projection.Activity = activity;
						host->publish();
					}
				});
			};
			run([launch = std::move(planned), runner = Runner](implementation&, const local_change_subject&, const std::stop_token aStop) { return runner(launch, aStop); },
				[](implementation& aSelf, local_draft_agent_answer aAnswer) { aSelf.observe(std::move(aAnswer)); }, AgentLane);
		}

		/// However the run ended, the worktree is read again and compared with the record.
		void observe(local_draft_agent_answer aAnswer)
		{
			if (!Ask || !Recorded) {
				settle();
				publish();
				return;
			}
			Projection.Stage = local_change_stage::observing;
			Projection.Activity.reset();
			publish();
			run(
				[record = *Recorded, history = Ask->History, kind = Ask->Kind](implementation& aSelf, const local_change_subject& aSubject, const std::stop_token aStop) -> observation {
					const auto lock = std::scoped_lock{ aSelf.EffectMutex };
					// What the run left is read whatever the stop said.
					const auto none   = std::stop_token{ };
					auto       status = aSelf.Git.status(aSubject.Worktree, none);
					auto       refs   = aSelf.Git.refs(aSubject.Worktree, none);
					if (!status || !refs) {
						return { .Failure = "The worktree could not be read after the run: look at it before you refresh." + said(!status ? status.error() : refs.error()) };
					}
					auto changed = std::vector<std::string>{ };
					if (record.Head) {
						auto since = aSelf.Git.changed_since(aSubject.Worktree, *record.Head, none);
						if (!since) {
							return { .Failure = "The worktree could not be compared with its head after the run: look at it before you refresh." };
						}
						for (auto& path : *since) {
							changed.push_back(std::move(path.Path));
							if (!path.Original.empty()) {
								changed.push_back(std::move(path.Original));
							}
						}
					}
					auto untracked = std::vector<std::string>{ };
					for (const auto& entry : status->Unstaged) {
						if (entry.Status == core::local_file_status::untracked) {
							untracked.push_back(entry.Path);
						}
					}
					for (const auto& entry : status->Staged) {
						untracked.push_back(entry.Path);
					}
					auto observed = std::vector<core::change_run_observation>{ };
					for (auto& path : core::change_run_paths(record, changed, untracked)) {
						auto       item = core::change_run_observation{ .Path = path };
						const auto at   = std::ranges::find(record.Files, path, &core::recorded_file::Path);
						if (at != record.Files.end()) {
							item.Before = at->Bytes;
						} else if (std::ranges::binary_search(record.Uncaptured, path)) {
							item.BeforeKnown = false;
						} else if (record.Head) {
							auto blob = aSelf.Git.read_blob(aSubject.Worktree, { .Commit = record.Head, .Path = path }, core::maximum_recorded_file_bytes, none);
							if (blob) {
								item.Before = std::move(*blob);
							} else {
								item.BeforeKnown = false;
							}
						} else {
							item.Before.reset();
						}
						auto after      = read_disk(aSelf.Files, aSubject.Worktree, path);
						item.After      = std::move(after.Bytes);
						item.AfterKnown = after.Known;
						observed.push_back(std::move(item));
					}
					static_cast<void>(aStop);
					auto report  = core::report_ref_changes(record, aSubject.SourceBranch, status->Branch, status->Head, *refs);
					auto settled = core::update_settled(report, *status);
					auto result  = std::optional<core::history_result>{ };
					if (history) {
						result  = core::assess_history(kind, *history, report, *status, observe_history(aSelf.Git, aSubject.Worktree, kind, *history, *status));
						settled = settled && result->After.has_value();
					}
					return { .Changes = core::compare_change_run(observed), .Report = std::move(report), .Settled = settled, .History = std::move(result) };
				},
				[answer = std::move(aAnswer)](implementation& aSelf, observation aObserved) mutable {
					const auto kind = aSelf.Ask->Kind;
					auto       turn = local_change_turn{ .Agent      = aSelf.Agent.Agent,
														 .AgentName  = aSelf.Agent.AgentName,
														 .Question   = aSelf.Projection.Question,
														 .Answer     = answer.Answered ? answer.Text : (answer.Failure.empty() ? std::string{ "The agent did not answer." } : answer.Failure),
														 .Handle     = answer.Handle,
														 .CostMicros = answer.CostMicros,
														 .Kind       = kind,
														 .Note       = aSelf.Ask->Note };
					if (kind == core::change_run_kind::fix_feedback && aSelf.Recorded && aSelf.Recorded->Head && aObserved.Failure.empty()) {
						turn.FeedbackFiles = core::observed_feedback_files(core::canonical_hex(*aSelf.Recorded->Head).view(), aObserved.Changes, aSelf.Projection.Left);
					}
					aSelf.settle(std::move(aObserved.Failure));
					aSelf.Projection.Ended = kind;
					if (aObserved.History) {
						aSelf.Projection.PreviousHead = aObserved.History->Before;
					}
					// RFC-BPR-0123 ([[BPR-2109]]). A feedback fix's account without
					// its report block; the turn keeps the whole answer for the report.
					aSelf.Projection.Answer  = kind == core::change_run_kind::fix_feedback ? core::read_feedback_fix(turn.Answer, { }).Prose : turn.Answer;
					aSelf.Projection.Changes = std::move(aObserved.Changes);
					// [[BPR-2602]]. A history run's changes are commits on the
					// branch: writing a file's old bytes back would not undo
					// them, so none is offered Revert.
					if (core::history_run(kind)) {
						for (auto& change : aSelf.Projection.Changes) {
							change.Revertible = false;
						}
					}
					aSelf.Projection.Report  = core::ref_report_lines(kind, aObserved.Report);
					aSelf.Projection.Unasked = core::reports_unasked(kind, aObserved.Report);
					aSelf.Projection.Settled = aSelf.Projection.Failure.empty() && aObserved.Settled;
					// RFC-BPR-0145 ([[BPR-2572]]). A file I edited by hand and did
					// not choose is left as I left it: if the run changed it anyway,
					// what was recorded before the run (my version) goes back.
					auto putBack = std::vector<std::string>{ };
					for (const auto& path : aSelf.Projection.Left) {
						const auto found = std::ranges::find(aSelf.Projection.Changes, path, &core::run_change::Path);
						if (found != aSelf.Projection.Changes.end() && found->Revertible) {
							putBack.push_back(path);
							aSelf.Projection.Report.push_back("Left as you edited it: " + path + ". The run changed it, so your version is put back.");
						}
					}
					if (aObserved.History) {
						const auto& lines = aObserved.History->Lines;
						aSelf.Projection.Report.insert(aSelf.Projection.Report.begin(), lines.begin(), lines.end());
						turn.History = std::move(aObserved.History);
					}
					aSelf.Port.record(turn);
					aSelf.publish();
					for (const auto& path : putBack) {
						aSelf.revert(path);
					}
				});
		}

		void keep(const std::string& aPath)
		{
			const auto found = std::ranges::find(Projection.Changes, aPath, &core::run_change::Path);
			if (found == Projection.Changes.end() || found->State != core::run_change_state::pending) {
				return;
			}
			Projection.Changes = core::with_state(std::move(Projection.Changes), aPath, core::run_change_state::kept);
			Port.keep(aPath);
			publish();
		}

		void revert(const std::string& aPath)
		{
			const auto found = std::ranges::find(Projection.Changes, aPath, &core::run_change::Path);
			if (found == Projection.Changes.end() || running(Projection)) {
				return;
			}
			Projection.RevertPath.clear();
			Projection.RevertRefusal.clear();
			run(
				[change = *found](implementation& aSelf, const local_change_subject& aSubject, std::stop_token) -> reverting {
					const auto lock = std::scoped_lock{ aSelf.EffectMutex };
					const auto now  = read_disk(aSelf.Files, aSubject.Worktree, change.Path);
					if (!now.Known) {
						return { .Path = change.Path, .Refusal = core::revert_refusal::changed_since_run };
					}
					const auto plan = core::decide_revert(change, now.Bytes);
					if (!plan) {
						return { .Path = change.Path, .Refusal = plan.error() };
					}
					auto written = std::expected<void, worktree_file_failure>{ };
					switch (plan->Write) {
					case core::revert_write::replace: written = aSelf.Files.write(aSubject.Worktree, plan->Path, plan->Expected, plan->Bytes); break;
					case core::revert_write::remove:  written = aSelf.Files.remove(aSubject.Worktree, plan->Path, plan->Expected); break;
					case core::revert_write::create:  written = aSelf.Files.create(aSubject.Worktree, plan->Path, plan->Bytes); break;
					}
					if (!written) {
						if (written.error() == worktree_file_failure::changed) {
							return { .Path = change.Path, .Refusal = core::revert_refusal::changed_since_run };
						}
						return { .Path = change.Path, .Failure = "The file could not be written back, so it is as the run left it." };
					}
					return { .Path = change.Path };
				},
				[](implementation& aSelf, reverting aReverted) {
					if (aReverted.Refusal || !aReverted.Failure.empty()) {
						aSelf.Projection.RevertPath    = aReverted.Path;
						aSelf.Projection.RevertRefusal = aReverted.Refusal ? core::revert_refusal_words(*aReverted.Refusal) : aReverted.Failure;
						aSelf.publish();
						return;
					}
					aSelf.Projection.Changes = core::with_state(std::move(aSelf.Projection.Changes), aReverted.Path, core::run_change_state::reverted);
					aSelf.Port.reverted(aReverted.Path);
					aSelf.publish();
				});
		}

		void show(const std::string& aPath)
		{
			const auto found = std::ranges::find(Projection.Changes, aPath, &core::run_change::Path);
			if (found == Projection.Changes.end()) {
				return;
			}
			Projection.Shown = aPath;
			publish();
			run(
				[change = *found](implementation& aSelf, const local_change_subject& aSubject, const std::stop_token aStop) -> std::shared_ptr<const local_presentation> {
					const auto left  = change.Before ? std::optional{ std::span<const std::uint8_t>{ *change.Before } } : std::nullopt;
					const auto right = change.After ? std::optional{ std::span<const std::uint8_t>{ *change.After } } : std::nullopt;
					auto       shown = present_local_comparison("change-run:" + aSubject.Draft, change.Path, left, right, aSelf.Matcher, ++aSelf.PresentSequence, aStop);
					return shown ? std::make_shared<const local_presentation>(std::move(*shown)) : nullptr;
				},
				[path = aPath](implementation& aSelf, std::shared_ptr<const local_presentation> aShown) {
					if (aSelf.Projection.Shown != path) {
						return;
					}
					aSelf.Projection.Presented = std::move(aShown);
					aSelf.publish();
				});
		}
	};

	local_draft_change_host::local_draft_change_host(author_git_port& aGit, worktree_file_port& aFiles, std::shared_ptr<diff_line_matcher_port> aMatcher, effect_executor& aEffects,
													 decision_executor& aDecisions, local_change_port& aPort, local_change_grants aGrants)
		: Implementation{ std::make_shared<implementation>(aGit, aFiles, std::move(aMatcher), aEffects, aDecisions, aPort, std::move(aGrants)) }
	{
	}

	local_draft_change_host::~local_draft_change_host()
	{
		shutdown();
	}

	void local_draft_change_host::set_agent(local_draft_agent_runner aRunner, effect_executor* const aLane, local_change_facts aFacts)
	{
		auto& self     = *Implementation;
		self.Runner    = std::move(aRunner);
		self.AgentLane = aLane;
		self.Facts     = std::move(aFacts);
	}

	void local_draft_change_host::set_recheck(local_change_recheck aRecheck)
	{
		Implementation->Recheck = std::move(aRecheck);
	}

	void local_draft_change_host::open(local_change_subject aSubject)
	{
		auto& self = *Implementation;
		if (self.Projection.Active && self.Projection.Subject == aSubject) {
			return;
		}
		// [[BPR-2664]]. The same draft read again while its run is in flight
		// (a title edited, a branch the run itself moved): the run is not let
		// go with nothing said. It ends, is read and recorded, and the next
		// open takes the subject as it is then.
		const auto inFlight = self.Projection.Stage == local_change_stage::recording || self.Projection.Stage == local_change_stage::running || self.Projection.Stage == local_change_stage::observing;
		if (self.Projection.Active && inFlight && self.Projection.Subject.Draft == aSubject.Draft) {
			if (self.Projection.Subject.Worktree == aSubject.Worktree && self.Projection.Subject.SourceBranch == aSubject.SourceBranch && self.Projection.Subject.Title != aSubject.Title) {
				self.Projection.Subject.Title = std::move(aSubject.Title);
				self.publish();
			}
			return;
		}
		// Another draft: what was asked or running for the last one is let go.
		++self.Generation;
		self.Stop.request_stop();
		self.Stop       = std::stop_source{ };
		self.Projection = local_change_projection{ .Active = true, .Subject = std::move(aSubject), .Revision = self.Projection.Revision };
		self.Ask.reset();
		self.Recorded.reset();
		self.publish();
	}

	void local_draft_change_host::close()
	{
		auto& self = *Implementation;
		if (!self.Projection.Active) {
			return;
		}
		++self.Generation;
		self.Stop.request_stop();
		self.Stop       = std::stop_source{ };
		self.Projection = local_change_projection{ .Revision = self.Projection.Revision };
		self.Ask.reset();
		self.Recorded.reset();
		self.publish();
	}

	void local_draft_change_host::start(local_change_ask aAsk, local_change_agent aAgent)
	{
		Implementation->start(std::move(aAsk), std::move(aAgent));
	}

	void local_draft_change_host::answer_grant(const bool aAllow)
	{
		Implementation->answer_grant(aAllow);
	}

	void local_draft_change_host::answer_confirm(const bool aGo)
	{
		Implementation->answer_confirm(aGo);
	}

	void local_draft_change_host::set_grant(const std::string& aAgent, const bool aAllow)
	{
		auto& self = *Implementation;
		if (!self.Projection.Active || aAgent.empty() || !self.Grants.Remember) {
			return;
		}
		self.Grants.Remember(self.Projection.Subject.Draft, aAgent, aAllow);
		self.publish();
	}

	auto local_draft_change_host::granted(const std::string& aAgent) const -> bool
	{
		const auto& self = *Implementation;
		return self.Projection.Active && !aAgent.empty() && self.Grants.Granted && self.Grants.Granted(self.Projection.Subject.Draft, aAgent);
	}

	void local_draft_change_host::keep(std::string aPath)
	{
		Implementation->keep(aPath);
	}

	void local_draft_change_host::revert(std::string aPath)
	{
		Implementation->revert(aPath);
	}

	void local_draft_change_host::show(std::string aPath)
	{
		Implementation->show(aPath);
	}

	void local_draft_change_host::stop()
	{
		auto& self = *Implementation;
		self.Stop.request_stop();
		self.Stop = std::stop_source{ };
	}

	auto local_draft_change_host::projection() const noexcept -> const local_change_projection&
	{
		return Implementation->Projection;
	}

	void local_draft_change_host::shutdown()
	{
		if (!Implementation || Implementation->Stopped) {
			return;
		}
		Implementation->Stop.request_stop();
		Implementation->Stopped = true;
	}

	auto local_draft_change_host::is_quiescent() const noexcept -> bool
	{
		return Implementation->Outstanding.load() == 0U;
	}
}
