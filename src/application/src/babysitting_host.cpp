#include "bpr/application/babysitting_host.hpp"

#include "bpr/core/babysat_author_preparation.hpp"
#include "bpr/core/babysat_status.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

#include "bpr/application/author_git_port.hpp"
#include "bpr/application/diagnostic_log_port.hpp"
#include "bpr/application/local_draft_store.hpp"

namespace bpr::application {
	namespace {
		/// Read identities apart from every other read's.
		constexpr std::uint64_t first_babysat_request = std::uint64_t{ 0xB5U } << 52U;
		/// A failed read waits at most this long before the next.
		constexpr std::int64_t maximum_babysat_backoff_seconds = 900;
		/// A rate limit without its own `Retry-After` waits this long.
		constexpr std::int64_t default_babysat_retry_seconds = 60;

		[[nodiscard]] auto seconds(const std::int64_t aSeconds) -> std::uint32_t
		{
			return static_cast<std::uint32_t>(std::clamp<std::int64_t>(aSeconds, 1, std::int64_t{ 24 } * 60 * 60));
		}
	} // namespace

	auto babysat_notification_title(const core::pull_request_ref& aRef, const std::string& aTitle) -> std::string
	{
		auto title = "#" + std::to_string(aRef.Number);
		return aTitle.empty() ? title : title + " " + aTitle;
	}

	auto babysat_notification_body(const core::pull_request_ref& aRef, const core::babysat_event& aEvent, const std::string& aBase) -> std::string
	{
		auto what  = std::string{ };
		auto names = std::string{ };
		for (const auto& name : aEvent.Names) {
			names += (names.empty() ? "" : ", ") + name;
		}
		if (aEvent.Decision == core::babysat_decision::raise && aEvent.Reason == core::babysat_reason::failing) {
			what = names + " failed";
		} else if (aEvent.Decision == core::babysat_decision::raise && aEvent.Reason == core::babysat_reason::did_not_finish) {
			what = names + " did not finish";
		} else {
			// The log's words lead with the move ("Blocked: conflicts with
			// main"); the title already says which pull request, so the
			// notification says what happened.
			what = core::babysat_text(aEvent, aBase);
			for (const std::string_view lead : { "Failing: ", "Blocked: ", "Returned: " }) {
				if (what.starts_with(lead)) {
					what.erase(0, lead.size());
					if (!what.empty() && what.front() >= 'a' && what.front() <= 'z') {
						what.front() = static_cast<char>(what.front() - 'a' + 'A');
					}
					break;
				}
			}
		}
		return what + " \u00B7 " + aRef.Repository;
	}

	auto babysat_notifies(const core::babysat_event& aEvent) noexcept -> bool
	{
		return aEvent.Decision == core::babysat_decision::raise
			|| (aEvent.Decision == core::babysat_decision::ended && aEvent.Reason == core::babysat_reason::merged);
	}

	struct babysitting_host::implementation : std::enable_shared_from_this<implementation>
	{
		/// RFC-BPR-0139. One act on its way: the read just before it, the local
		/// draft's commits, the write that records it, and GitHub's answer.
		struct act_flight
		{
			core::pull_request_ref Ref;
			core::babysat_act      Act;
			std::uint64_t          Identity = 0U;
			/// RFC-BPR-0144. A press's own one-shot grant; none for an act of
			/// babysitting's.
			babysitting_grant                        Press;
			std::optional<babysat_reviewer_identity> Reviewer;
		};

		struct held_grant
		{
			core::pull_request_ref Ref;
			core::babysat_act_kind Act = core::babysat_act_kind::rerun_check;
			babysitting_grant      Grant;
		};

		babysat_read_port&                        Provider;
		babysitting_store_port&                   Store;
		effect_executor&                          Effects;
		decision_executor&                        Decisions;
		babysitting_timer_port&                   Timer;
		babysitting_sink_port&                    Sink;
		babysitting_clock                         Clock;
		std::shared_ptr<diagnostic_log_port>      Log;
		std::function<void()>                     Observer;
		core::babysitting_state                   State;
		std::optional<personal_discovery_session> Account;
		babysitting_statistics                    Statistics;
		std::optional<std::uint32_t>              Scheduled;
		std::uint64_t                             NextRequest = first_babysat_request;
		std::optional<std::uint64_t>              InFlight;
		/// What the read in flight asked about: its answer speaks of no other.
		std::vector<core::pull_request_ref> Asked;
		/// Babysit was pressed while a read was in flight: read again at once.
		bool ReadAgain = false;
		/// The rate limit the last answer reported under the floor, until it resets.
		std::optional<std::int64_t> FloorUntil;
		/// A rate limit's or a failure's wait.
		std::optional<std::int64_t>           HoldUntil;
		std::uint32_t                         Failures = 0U;
		std::optional<core::pull_request_ref> LastPosted;
		std::size_t                           Writes       = 0U;
		bool                                  WritePending = false;
		bool                                  Closing      = false;
		babysat_act_port*                     Acts         = nullptr;
		babysat_local_port*                   Local        = nullptr;
		std::vector<held_grant>               Grants;
		std::optional<act_flight>             Acting;
		/// RFC-BPR-0144. The last accepted read of each pull request, sorted.
		std::vector<babysat_last_read>      Reads;
		std::vector<core::babysat_workflow> Workflows;
		/// RFC-BPR-0141 ([[BPR-2561]]). Preparation runs: the port they are
		/// launched on, its own timer for the time limit, the agent set up,
		/// whether a run I started is active, the runs waiting to start and
		/// the one the port holds.
		babysat_preparation_port*                                                     Preparation      = nullptr;
		babysitting_timer_port*                                                       PreparationTimer = nullptr;
		std::optional<core::babysat_preparation_agent>                                Agent;
		bool                                                                          UserRunsActive = false;
		std::vector<core::babysat_preparation_request>                                Waiting;
		std::optional<std::uint64_t>                                                  Launched;
		std::function<void(const core::babysat_preparation_run&, const std::string&)> AnswerObserver;

		// [[BPR-2563]]. At most one delivery per raised check. The timer
		// also covers requests waiting behind a user run.
		struct pending_notification
		{
			core::babysat_preparation_request Question;
			std::string                       Title;
			std::string                       Body;
			std::int64_t                      Deadline = 0;
		};
		std::vector<pending_notification>              Notifications;
		std::vector<core::babysat_preparation_request> CheckingDraft;

		implementation(babysat_read_port& aProvider, babysitting_store_port& aStore, effect_executor& aEffects, decision_executor& aDecisions,
					   babysitting_timer_port& aTimer, babysitting_sink_port& aSink, babysitting_clock aClock, core::babysitting_state aLoaded,
					   std::shared_ptr<diagnostic_log_port> aLog, babysat_act_port* aActs, babysat_local_port* aLocal, babysat_preparation_port* aPreparation,
					   babysitting_timer_port* aPreparationTimer)
			: Provider{ aProvider }
			, Store{ aStore }
			, Effects{ aEffects }
			, Decisions{ aDecisions }
			, Timer{ aTimer }
			, Sink{ aSink }
			, Clock{ std::move(aClock) }
			, Log{ std::move(aLog) }
			, State{ std::move(aLoaded) }
			, Acts{ aActs }
			, Local{ aLocal }
			, Preparation{ aPreparation }
			, PreparationTimer{ aPreparationTimer }
		{
			// A run recorded as running when the application last stopped has
			// no process now: it was cancelled, and is not asked again.
			State = core::cancel_babysat_preparations(std::move(State), std::nullopt, now());
		}

		// --- RFC-BPR-0141: preparation runs ------------------------------------

		[[nodiscard]] auto preparation_facts() const -> core::babysat_preparation_facts
		{
			// Without the machinery to launch on, no agent is set up for babysitting.
			return { .Agent = Preparation != nullptr ? Agent : std::nullopt, .UserRunActive = UserRunsActive };
		}

		void disarm_preparation()
		{
			if (PreparationTimer != nullptr) {
				PreparationTimer->cancel();
			}
		}

		void arm_preparation()
		{
			auto deadline = core::babysat_preparation_deadline(State);
			for (const auto& pending : Notifications) {
				if (!deadline || *deadline > pending.Deadline) {
					deadline = pending.Deadline;
				}
			}
			if (PreparationTimer == nullptr || !deadline) {
				return;
			}
			PreparationTimer->schedule(seconds(*deadline - now()));
		}

		/// Launches the run the core just recorded.
		void launch(const std::uint64_t aRun)
		{
			const auto* run = core::find_babysat_preparation(State, aRun);
			if (run == nullptr || Preparation == nullptr) {
				return;
			}
			auto request       = babysat_preparation_launch{ };
			request.Run        = run->Id;
			request.Ref        = run->Ref;
			request.Kind       = run->Kind;
			request.Subject    = run->Subject;
			request.Head       = run->Head;
			request.EntryPoint = core::babysat_preparation_entry_point(run->Kind);
			Launched           = aRun;
			++Statistics.Prepared;
			arm_preparation();
			auto weak = weak_from_this();
			try {
				Preparation->prepare(std::move(request), [weak, aRun, decisions = &Decisions](babysat_preparation_answer aAnswer) {
					if (!weak.lock()) {
						return;
					}
					decisions->post([weak, aRun, answer = std::move(aAnswer)]() mutable {
						if (const auto live = weak.lock()) {
							live->finish_preparation(aRun, std::move(answer));
						}
					});
				});
			} catch (...) {
				finish_preparation(aRun, { .End = babysat_preparation_end::failed });
			}
		}

		void finish_preparation(const std::uint64_t aRun, babysat_preparation_answer aAnswer)
		{
			const auto* run = core::find_babysat_preparation(State, aRun);
			if (Launched != aRun || run == nullptr || run->Outcome != core::babysat_preparation_outcome::running) {
				// Cancelled, timed out or the host closed: the answer is dropped.
				++Statistics.PreparationsStale;
				return;
			}
			Launched.reset();
			disarm_preparation();
			const auto outcome = aAnswer.End == babysat_preparation_end::answered ? core::babysat_preparation_outcome::answered
				: aAnswer.End == babysat_preparation_end::usage_limited           ? core::babysat_preparation_outcome::usage_limited
																				  : core::babysat_preparation_outcome::failed;
			State              = core::settle_babysat_preparation(std::move(State), aRun, outcome, aAnswer.Cost, now());
			// [[BPR-2562]]. The answer waits with its run, for where it is shown.
			State = core::keep_babysat_prepared_answer(std::move(State), aRun, aAnswer.Text, std::move(aAnswer.Feedback));
			changed();
			// AC03: the answer is an agent's claim, handed to where it waits and
			// read for nothing else.
			if (outcome == core::babysat_preparation_outcome::answered && AnswerObserver) {
				if (const auto* settled = core::find_babysat_preparation(State, aRun)) {
					try {
						AnswerObserver(*settled, aAnswer.Text);
					} catch (...) { }
				}
			}
			pump();
			deliver_notifications();
		}

		/// A run the core no longer holds as running (Stop, Pause, the option
		/// turned off, the time limit) is stopped in the port; waiting runs the
		/// core now refuses are dropped.
		void sync_preparations()
		{
			if (Launched) {
				const auto* run = core::find_babysat_preparation(State, *Launched);
				if (run == nullptr || run->Outcome != core::babysat_preparation_outcome::running) {
					const auto stopped = *Launched;
					Launched.reset();
					disarm_preparation();
					++Statistics.PreparationsStopped;
					try {
						Preparation->cancel(stopped);
					} catch (...) { }
				}
			}
			pump();
			deliver_notifications();
		}

		/// Starts the next waiting run the core admits; one at a time.
		void pump()
		{
			if (Closing) {
				return;
			}
			const auto time  = now();
			auto       index = std::size_t{ 0 };
			while (index < Waiting.size()) {
				const auto admission = core::admit_babysat_preparation(State, Waiting[index], preparation_facts(), time);
				if (admission.Refusal != core::babysat_preparation_refusal::none) {
					refuse(Waiting[index], admission.Refusal);
					Waiting.erase(Waiting.begin() + static_cast<std::ptrdiff_t>(index));
					continue;
				}
				if (!admission.starts()) {
					// A run I started, or another preparation run, holds every one.
					return;
				}
				auto request = std::move(Waiting[index]);
				Waiting.erase(Waiting.begin() + static_cast<std::ptrdiff_t>(index));
				begin(request);
				return;
			}
		}

		void refuse(const core::babysat_preparation_request& aRequest, const core::babysat_preparation_refusal aRefusal)
		{
			auto next = core::note_babysat_preparation_limit(State, aRequest.Ref, aRefusal, now());
			if (next != State) {
				State = std::move(next);
				changed();
			}
		}

		void begin(const core::babysat_preparation_request& aRequest)
		{
			auto begun = core::begin_babysat_preparation(std::move(State), aRequest, preparation_facts(), now());
			State      = std::move(begun.State);
			if (begun.Id == 0U) {
				return;
			}
			changed();
			launch(begun.Id);
		}

		auto prepare(const core::babysat_preparation_request& aRequest) -> core::babysat_preparation_admission
		{
			if (Closing) {
				return { .Refusal = core::babysat_preparation_refusal::not_babysat };
			}
			const auto admission = core::admit_babysat_preparation(State, aRequest, preparation_facts(), now());
			if (admission.Refusal != core::babysat_preparation_refusal::none) {
				refuse(aRequest, admission.Refusal);
			} else if (admission.starts() && Waiting.empty()) {
				begin(aRequest);
			} else if (std::ranges::find(Waiting, aRequest) == Waiting.end()) {
				Waiting.push_back(aRequest);
				pump();
			}
			return admission;
		}

		void preparation_tick()
		{
			if (Closing) {
				return;
			}
			deliver_notifications();
			if (const auto overdue = core::overdue_babysat_preparation(State, now())) {
				// AC07: a run still going after its time is stopped, and not tried again.
				State = core::settle_babysat_preparation(std::move(State), *overdue, core::babysat_preparation_outcome::timed_out, std::nullopt, now());
				changed();
				sync_preparations();
				return;
			}
			arm_preparation();
		}

		[[nodiscard]] auto now() const -> std::int64_t
		{
			return Clock ? Clock() : 0;
		}

		[[nodiscard]] auto mine(const core::pull_request_ref& aRef) const -> bool
		{
			return Account && aRef.Host == Account->Queue.Host && aRef.Account == Account->Queue.Account;
		}

		/// The pull requests babysat for the adopted account, sorted.
		[[nodiscard]] auto targets() const -> std::vector<core::pull_request_ref>
		{
			auto result = std::vector<core::pull_request_ref>{ };
			for (const auto& pullRequest : State.PullRequests) {
				if (!pullRequest.EndedAt && mine(pullRequest.Ref)) {
					result.push_back(pullRequest.Ref);
				}
			}
			std::ranges::sort(result);
			return result;
		}

		[[nodiscard]] auto may_read() const -> bool
		{
			return !Closing && Account.has_value() && !State.Paused && !targets().empty();
		}

		void arm(const std::int64_t aSeconds)
		{
			Scheduled = seconds(aSeconds);
			Timer.schedule(*Scheduled);
		}

		void disarm()
		{
			Scheduled.reset();
			Timer.cancel();
		}

		/// Arms the next cycle when none is set and nothing is in flight.
		void keep_cycling(const std::int64_t aSeconds)
		{
			if (!may_read()) {
				disarm();
				return;
			}
			if (!InFlight && !Scheduled) {
				arm(aSeconds);
			}
		}

		void changed(const bool aPersist = true)
		{
			if (aPersist) {
				write();
			}
			if (Observer) {
				try {
					Observer();
				} catch (...) { }
			}
		}

		/// One write at a time, each carrying the latest state.
		void write()
		{
			if (Closing) {
				return;
			}
			if (Writes != 0U) {
				WritePending = true;
				return;
			}
			post_write();
		}

		void post_write()
		{
			WritePending = false;
			++Writes;
			try {
				Effects.post([self = shared_from_this(), snapshot = State] {
					try {
						static_cast<void>(self->Store.store(snapshot));
					} catch (...) { }
					self->Decisions.post([self] {
						--self->Writes;
						if (self->WritePending && self->Writes == 0U && !self->Closing) {
							self->post_write();
						}
					});
				});
			} catch (...) {
				--Writes;
			}
		}

		void read()
		{
			if (!may_read()) {
				disarm();
				return;
			}
			if (InFlight) {
				return;
			}
			const auto time = now();
			if (HoldUntil && time < *HoldUntil) {
				arm(*HoldUntil - time);
				return;
			}
			HoldUntil.reset();
			if (FloorUntil && time < *FloorUntil) {
				// RFC-BPR-0138: under the rate floor nothing is sent until the
				// limit resets, and the row says so.
				++Statistics.Floored;
				arm(*FloorUntil - time);
				return;
			}
			if (FloorUntil) {
				FloorUntil.reset();
				changed();
			}
			disarm();
			const auto identity = NextRequest++;
			InFlight            = identity;
			ReadAgain           = false;
			Asked               = targets();
			++Statistics.Reads;
			const auto& session = *Account;
			auto        request = babysat_read_request{
				.Session = session,
				.Context = core::github_session_request_context{
					.Request            = core::request_id{ identity },
					.ApplicationSession = session.Context.ApplicationSession,
					.Profile            = session.Context.Profile,
					.IdentityGeneration = session.Context.IdentityGeneration,
				},
				.PullRequests = Asked,
			};
			auto weak = weak_from_this();
			try {
				Provider.read_babysat(std::move(request), [weak, identity, decisions = &Decisions](babysat_read_answer aAnswer) {
					if (!weak.lock()) {
						return;
					}
					decisions->post([weak, identity, answer = std::move(aAnswer)]() mutable {
						if (const auto live = weak.lock()) {
							live->complete(identity, std::move(answer));
						}
					});
				});
			} catch (...) {
				InFlight.reset();
				fail_later();
			}
		}

		void fail_later()
		{
			++Failures;
			const auto shift = std::min<std::uint32_t>(Failures, 4U);
			keep_cycling(std::min(core::babysat_active_cycle_seconds << shift, maximum_babysat_backoff_seconds));
		}

		void post(const core::pull_request_ref& aRef, const std::string& aTitle, const std::string& aBody)
		{
			try {
				if (Sink.post(aTitle, aBody)) {
					++Statistics.Posted;
					LastPosted = aRef;
				}
			} catch (...) { }
		}

		void observe_workflow(const core::babysat_workflow& aWorkflow, const bool aLooking)
		{
			const auto& ref = aWorkflow.Ref;
			if (Closing || !mine(ref) || !core::babysat(State, ref)) {
				return;
			}
			const auto pull = std::ranges::find(State.PullRequests, ref, &core::babysat_pull_request::Ref);
			if (pull == State.PullRequests.end() || pull->Role != core::babysat_role::authored) {
				return;
			}
			const auto before = std::ranges::find(Workflows, ref, &core::babysat_workflow::Ref);
			if (before == Workflows.end()) {
				Workflows.push_back(aWorkflow);
				changed(false);
				return;
			}
			if (*before == aWorkflow) {
				return;
			}
			const auto body = core::finish_babysat_workflow(*pull, *before, aWorkflow, aLooking, now());
			*before         = aWorkflow;
			if (!body.empty()) {
				++Statistics.Raised;
				post(ref, babysat_notification_title(ref, pull->Title), body);
			}
			changed(!body.empty());
		}

		void deliver_notifications()
		{
			const auto time = now();
			auto       due  = std::vector<pending_notification>{ };
			std::erase_if(Notifications, [&](pending_notification& aPending) {
				const auto& question = aPending.Question;
				const auto  run      = std::ranges::find_if(State.Preparations, [&](const core::babysat_preparation_run& aRun) {
					return aRun.Ref == question.Ref && aRun.Kind == question.Kind && aRun.Head == question.Head && aRun.Subject == question.Subject && aRun.Cause == question.Cause;
				});
				if (time < aPending.Deadline) {
					if (run == State.Preparations.end() ? std::ranges::find(Waiting, question) != Waiting.end() : run->Outcome == core::babysat_preparation_outcome::running) {
						return false;
					}
					if (run != State.Preparations.end() && run->Outcome == core::babysat_preparation_outcome::answered) {
						const auto verdict = core::babysat_check_verdict(run->Answer);
						if (!verdict.empty()) {
							const auto separator = aPending.Body.rfind(" \u00B7 ");
							aPending.Body.insert(separator == std::string::npos ? aPending.Body.size() : separator, ". Agent: " + std::string{ verdict } + ".");
						}
					}
				}
				due.push_back(std::move(aPending));
				return true;
			});
			for (const auto& pending : due) {
				if (mine(pending.Question.Ref)) {
					post(pending.Question.Ref, pending.Title, pending.Body);
				}
			}
			arm_preparation();
		}

		/// A read can include several checks. Each notification waits only
		/// for its own question, and only when it was admitted.
		void tell(const core::pull_request_ref& aRef, const std::vector<core::babysat_event>& aEvents, const std::int64_t aRaisedAt)
		{
			for (const auto& event : aEvents) {
				if (event.Decision == core::babysat_decision::raise) {
					++Statistics.Raised;
				}
				if (!babysat_notifies(event)) {
					continue;
				}
				const auto pull  = std::ranges::find(State.PullRequests, aRef, &core::babysat_pull_request::Ref);
				const auto title = babysat_notification_title(aRef, pull != State.PullRequests.end() ? pull->Title : std::string{ });
				const auto body  = babysat_notification_body(aRef, event, pull != State.PullRequests.end() ? pull->Base : std::string{ });

				if (pull != State.PullRequests.end() && PreparationTimer && Preparation && Agent) {
					const auto request = core::babysat_check_question(*pull, event, aRaisedAt);
					if (request && prepare(*request).Refusal == core::babysat_preparation_refusal::none) {
						Notifications.push_back({ *request, title, body, aRaisedAt + core::maximum_babysat_raise_wait });
						deliver_notifications();
						continue;
					}
				}
				post(aRef, title, body);
			}
		}

		/// A returned round is evaluated only after its quiet interval. The
		/// draft lookup is an effect. A different head, later round, stopped
		/// watch or changed session invalidates the callback.
		void check_round(const core::pull_request_ref& aRef, const std::optional<core::babysat_preparation_request>& aPrevious)
		{
			if (!Local || !Preparation || !Agent || !mine(aRef)) {
				return;
			}
			const auto pull    = std::ranges::find(State.PullRequests, aRef, &core::babysat_pull_request::Ref);
			const auto request = pull != State.PullRequests.end() ? core::babysat_round_question(*pull, now()) : std::nullopt;
			if (!request || request == aPrevious || std::ranges::find(Waiting, *request) != Waiting.end() || std::ranges::find(CheckingDraft, *request) != CheckingDraft.end()) {
				return;
			}
			CheckingDraft.push_back(*request);
			const auto weak = weak_from_this();
			try {
				Local->associated_draft(aRef, [weak, question = *request, session = Account, decisions = &Decisions](const bool aAssociated) {
					if (!weak.lock()) {
						return;
					}
					decisions->post([weak, question, session, aAssociated] {
						const auto live = weak.lock();
						if (!live || live->Closing || session != live->Account || !std::erase(live->CheckingDraft, question) || !aAssociated) {
							return;
						}
						const auto current = std::ranges::find(live->State.PullRequests, question.Ref, &core::babysat_pull_request::Ref);
						if (current != live->State.PullRequests.end() && core::babysat_round_question(*current, live->now()) == question) {
							static_cast<void>(live->prepare(question));
						}
					});
				});
			} catch (...) {
				std::erase(CheckingDraft, *request);
			}
		}

		// --- RFC-BPR-0139: grants ------------------------------------------------

		[[nodiscard]] auto act_on(const core::pull_request_ref& aRef, const core::babysat_act_kind aAct) const -> bool
		{
			const auto found = std::ranges::find_if(State.PullRequests, [&aRef](const core::babysat_pull_request& aPullRequest) { return aPullRequest.Ref == aRef && !aPullRequest.EndedAt; });
			return found != State.PullRequests.end() && (aAct == core::babysat_act_kind::rerun_check ? found->Options.Rerun != core::babysat_rerun::never : found->Options.MergeBase);
		}

		[[nodiscard]] auto held(const core::pull_request_ref& aRef, const core::babysat_act_kind aAct) const -> babysitting_grant
		{
			const auto found = std::ranges::find_if(Grants, [&](const held_grant& aHeld) { return aHeld.Ref == aRef && aHeld.Act == aAct; });
			return found == Grants.end() ? babysitting_grant{ } : found->Grant;
		}

		/// A grant ends when its act is turned off, babysitting stops or
		/// ends, or the account changes; one is held for every act turned on
		/// for the adopted account's pull requests.
		void sync_grants()
		{
			std::erase_if(Grants, [this](const held_grant& aHeld) {
				if (Closing || !act_on(aHeld.Ref, aHeld.Act) || !mine(aHeld.Ref)) {
					revoke_babysitting_grant(aHeld.Grant);
					return true;
				}
				return false;
			});
			if (Closing) {
				return;
			}
			for (const auto& pullRequest : State.PullRequests) {
				for (const auto act : { core::babysat_act_kind::rerun_check, core::babysat_act_kind::merge_base }) {
					if (!pullRequest.EndedAt && mine(pullRequest.Ref) && act_on(pullRequest.Ref, act) && held(pullRequest.Ref, act) == nullptr) {
						Grants.push_back({ .Ref = pullRequest.Ref, .Act = act, .Grant = issue_babysitting_grant(pullRequest.Ref, act) });
					}
				}
			}
		}

		// --- RFC-BPR-0139: acts -------------------------------------------------

		[[nodiscard]] auto may_act(const core::pull_request_ref& aRef, const core::babysat_act_kind aAct) const -> bool
		{
			return !Closing && Acts != nullptr && Account.has_value() && mine(aRef) && core::babysat_act_granted(State, aRef, aAct) && babysitting_grant_permits(held(aRef, aAct), aRef, aAct);
		}

		/// RFC-BPR-0144. A press may be sent while the pull request is babysat
		/// for the adopted account; its one-shot grant is checked at the send.
		[[nodiscard]] auto may_press(const core::pull_request_ref& aRef) const -> bool
		{
			return !Closing && Acts != nullptr && Account.has_value() && mine(aRef) && core::babysat(State, aRef);
		}

		[[nodiscard]] auto may_send(const act_flight& aFlight) const -> bool
		{
			return aFlight.Act.Pressed ? may_press(aFlight.Ref) && aFlight.Press != nullptr : may_act(aFlight.Ref, aFlight.Act.Kind);
		}

		/// The flight ends: a press's grant with it.
		void land()
		{
			if (Acting) {
				revoke_babysitting_grant(Acting->Press);
			}
			Acting.reset();
		}

		void remember(const core::pull_request_ref& aRef, const core::babysat_read& aRead)
		{
			const auto found = std::ranges::lower_bound(Reads, aRef, { }, &babysat_last_read::Ref);
			if (found != Reads.end() && found->Ref == aRef) {
				found->Read = aRead;
			} else {
				Reads.insert(found, { .Ref = aRef, .Read = aRead });
			}
		}

		void forget_ended()
		{
			std::erase_if(Reads, [this](const babysat_last_read& aRead) { return !core::babysat(State, aRead.Ref); });
		}

		/// A press that came to nothing before it was begun says why.
		void decline_press(const act_flight& aFlight, const core::babysat_act_refusal aWhy)
		{
			State = core::decline_babysat_press(std::move(State), aFlight.Ref, aFlight.Act, aWhy, now()).State;
			diagnose(aFlight.Act, diagnostic_outcome::cancelled, 0U);
			land();
			changed();
		}

		void diagnose(const core::babysat_act& aAct, const diagnostic_outcome aOutcome, const std::uint16_t aStatus)
		{
			if (!Log) {
				return;
			}
			static_cast<void>(Log->record(diagnostic_event{
				.Operation  = aAct.Kind == core::babysat_act_kind::rerun_check ? diagnostic_operation::babysitting_rerun
					: aAct.Kind == core::babysat_act_kind::merge_base          ? diagnostic_operation::babysitting_merge_base
																			   : diagnostic_operation::babysitting_ask_again,
				.Outcome    = aOutcome,
				.HttpStatus = aStatus,
			}));
		}

		/// An act is due: GitHub is read immediately before it is sent.
		void begin_act(const core::pull_request_ref& aRef, const core::babysat_act& aAct)
		{
			if (Acting || !may_act(aRef, aAct.Kind) || (FloorUntil && now() < *FloorUntil) || (HoldUntil && now() < *HoldUntil)) {
				return;
			}
			const auto identity = NextRequest++;
			Acting              = act_flight{ .Ref = aRef, .Act = aAct, .Identity = identity };
			const auto& session = *Account;
			auto        request = babysat_read_request{
				.Session = session,
				.Context = core::github_session_request_context{
					.Request            = core::request_id{ identity },
					.ApplicationSession = session.Context.ApplicationSession,
					.Profile            = session.Context.Profile,
					.IdentityGeneration = session.Context.IdentityGeneration,
				},
				.PullRequests = { aRef },
			};
			auto weak = weak_from_this();
			try {
				Provider.read_babysat(std::move(request), [weak, identity, decisions = &Decisions](babysat_read_answer aAnswer) {
					if (!weak.lock()) {
						return;
					}
					decisions->post([weak, identity, answer = std::move(aAnswer)]() mutable {
						if (const auto live = weak.lock()) {
							live->read_before_act(identity, std::move(answer));
						}
					});
				});
			} catch (...) {
				Acting.reset();
			}
		}

		void read_before_act(const std::uint64_t aIdentity, babysat_read_answer aAnswer)
		{
			if (!Acting || Acting->Identity != aIdentity) {
				++Statistics.Stale;
				return;
			}
			Statistics.Requests += aAnswer.Requests;
			const auto found = std::ranges::find(aAnswer.Results, Acting->Ref, &babysat_read_result::Ref);
			if (aAnswer.Failure || found == aAnswer.Results.end() || !found->Read) {
				// Nothing was decided: the act is due again on a later read. A
				// press says GitHub could not be read.
				if (Acting->Act.Pressed) {
					const auto flight = *Acting;
					decline_press(flight, core::babysat_act_refusal::unavailable);
					return;
				}
				Acting.reset();
				return;
			}
			if (Acting->Act.Kind == core::babysat_act_kind::ask_again && Acting->Act.Reviewers.size() == 1U) {
				const auto& login = Acting->Act.Reviewers.front();
				const auto  user  = std::ranges::find(found->Users, login, &babysat_reviewer_identity::Login);
				if (user != found->Users.end() && std::ranges::count(found->Users, login, &babysat_reviewer_identity::Login) == 1) {
					Acting->Reviewer = *user;
				}
			}
			auto read = *found->Read;
			if (Acting->Act.Kind == core::babysat_act_kind::merge_base) {
				if (Local == nullptr) {
					decide_act(aIdentity, std::move(read), core::babysat_local_commits::unknown);
					return;
				}
				auto weak = weak_from_this();
				try {
					Local->local_commits(Acting->Ref, read.Head, [weak, aIdentity, read, decisions = &Decisions](const core::babysat_local_commits aLocal) {
						if (!weak.lock()) {
							return;
						}
						decisions->post([weak, aIdentity, read, aLocal]() mutable {
							if (const auto live = weak.lock()) {
								live->decide_act(aIdentity, std::move(read), aLocal);
							}
						});
					});
				} catch (...) {
					decide_act(aIdentity, std::move(read), core::babysat_local_commits::unknown);
				}
				return;
			}
			decide_act(aIdentity, std::move(read), core::babysat_local_commits::none);
		}

		void decide_act(const std::uint64_t aIdentity, core::babysat_read aRead, const core::babysat_local_commits aLocal)
		{
			if (!Acting || Acting->Identity != aIdentity) {
				++Statistics.Stale;
				return;
			}
			const auto flight = *Acting;
			const auto time   = now();
			if (flight.Act.Pressed) {
				decide_press(flight, std::move(aRead), aLocal);
				return;
			}
			auto refusal = core::confirm_babysat_act(State, flight.Ref, flight.Act, aRead, aLocal, time);
			if (refusal == core::babysat_act_refusal::none && !may_act(flight.Ref, flight.Act.Kind)) {
				refusal = core::babysat_act_refusal::no_grant;
			}
			if (refusal == core::babysat_act_refusal::no_grant) {
				// Paused, stopped, turned off or another account: nothing is
				// recorded, and nothing is sent.
				Acting.reset();
				return;
			}
			if (refusal != core::babysat_act_refusal::none) {
				++Statistics.ActsDeclined;
				auto declined = core::settle_babysat_act(std::move(State), flight.Ref, flight.Act, core::babysat_act_outcome::declined, refusal, time);
				State         = std::move(declined.State);
				// The read just before is an observation: what the act would
				// have prevented is raised now, saying why.
				auto applied = core::apply_babysat_observation(std::move(State), flight.Ref, core::babysat_observation{ .At = time, .Read = std::move(aRead) });
				State        = std::move(applied.State);
				tell(flight.Ref, applied.Events, time);
				diagnose(flight.Act, diagnostic_outcome::cancelled, 0U);
				Acting.reset();
				changed();
				return;
			}
			// Recorded and written before it is sent: whatever GitHub answers,
			// it is never sent twice.
			auto begun = core::begin_babysat_act(std::move(State), flight.Ref, flight.Act, time);
			State      = std::move(begun.State);
			record_then_send(aIdentity);
		}

		/// RFC-BPR-0144. The read just before a press: what the status offered
		/// must still hold. The read is an observation too, so the status
		/// follows it.
		void decide_press(const act_flight& aFlight, core::babysat_read aRead, const core::babysat_local_commits aLocal)
		{
			const auto time    = now();
			auto       refusal = core::confirm_babysat_press(State, aFlight.Ref, aFlight.Act, aRead, aLocal);
			if (refusal == core::babysat_act_refusal::none && !may_send(aFlight)) {
				refusal = core::babysat_act_refusal::no_grant;
			}
			remember(aFlight.Ref, aRead);
			auto applied = core::apply_babysat_observation(std::move(State), aFlight.Ref, core::babysat_observation{ .At = time, .Read = std::move(aRead) });
			State        = std::move(applied.State);
			tell(aFlight.Ref, applied.Events, time);
			if (refusal != core::babysat_act_refusal::none) {
				++Statistics.ActsDeclined;
				decline_press(aFlight, refusal);
				return;
			}
			auto begun = core::begin_babysat_act(std::move(State), aFlight.Ref, aFlight.Act, time);
			State      = std::move(begun.State);
			record_then_send(aFlight.Identity);
		}

		/// Recorded and written before it is sent: whatever GitHub answers,
		/// it is never sent twice.
		void record_then_send(const std::uint64_t aIdentity)
		{
			if (Observer) {
				try {
					Observer();
				} catch (...) { }
			}
			auto weak = weak_from_this();
			try {
				++Writes;
				Effects.post([weak, snapshot = State, aIdentity, store = &Store, decisions = &Decisions] {
					auto stored = false;
					try {
						stored = store->store(snapshot);
					} catch (...) { }
					decisions->post([weak, aIdentity, stored] {
						if (const auto live = weak.lock()) {
							--live->Writes;
							live->send_act(aIdentity, stored);
						}
					});
				});
			} catch (...) {
				--Writes;
				send_act(aIdentity, false);
			}
		}

		void send_act(const std::uint64_t aIdentity, const bool aRecorded)
		{
			if (WritePending && Writes == 0U && !Closing) {
				post_write();
			}
			if (!Acting || Acting->Identity != aIdentity) {
				return;
			}
			const auto flight = *Acting;
			// RFC-BPR-0144: a press's one-shot grant is consumed by this send
			// and permits no other.
			const auto granted = flight.Act.Pressed ? may_send(flight) && consume_babysitting_press_grant(flight.Press, flight.Ref, flight.Act.Kind) : may_act(flight.Ref, flight.Act.Kind);
			if (!aRecorded || !granted) {
				// Paused, stopped or turned off while it was being recorded, or
				// the record could not be written: it is not sent.
				land();
				++Statistics.ActsDeclined;
				auto declined = core::settle_babysat_act(std::move(State), flight.Ref, flight.Act, core::babysat_act_outcome::declined,
														 aRecorded ? core::babysat_act_refusal::no_grant : core::babysat_act_refusal::unavailable, now());
				State         = std::move(declined.State);
				diagnose(flight.Act, diagnostic_outcome::cancelled, 0U);
				changed();
				return;
			}
			auto weak = weak_from_this();
			try {
				const auto& session = *Account;
				Acts->act_babysat(babysat_act_request{
									  .Session = session,
									  .Context = core::github_session_request_context{
										  .Request            = core::request_id{ aIdentity },
										  .ApplicationSession = session.Context.ApplicationSession,
										  .Profile            = session.Context.Profile,
										  .IdentityGeneration = session.Context.IdentityGeneration,
									  },
									  .Ref      = flight.Ref,
									  .Act      = flight.Act,
									  .Reviewer = flight.Reviewer,
								  },
								  [weak, aIdentity, decisions = &Decisions](const babysat_act_answer aAnswer) {
									  if (!weak.lock()) {
										  return;
									  }
									  decisions->post([weak, aIdentity, aAnswer] {
										  if (const auto live = weak.lock()) {
											  live->finish_act(aIdentity, aAnswer);
										  }
									  });
								  });
				++Statistics.ActsSent;
				if (flight.Act.Pressed) {
					++Statistics.PressesSent;
				}
			} catch (...) {
				finish_act(aIdentity, { .Kind = babysat_act_answer_kind::not_sent });
			}
		}

		void finish_act(const std::uint64_t aIdentity, const babysat_act_answer aAnswer)
		{
			if (!Acting || Acting->Identity != aIdentity) {
				++Statistics.Stale;
				return;
			}
			const auto flight = *Acting;
			land();
			auto outcome = core::babysat_act_outcome::sent;
			auto why     = core::babysat_act_refusal::none;
			auto result  = diagnostic_outcome::succeeded;
			switch (aAnswer.Kind) {
			case babysat_act_answer_kind::done: break;
			case babysat_act_answer_kind::refused:
				outcome = core::babysat_act_outcome::refused;
				why     = core::babysat_act_refusal::refused;
				result  = diagnostic_outcome::failed;
				break;
			case babysat_act_answer_kind::head_moved:
				outcome = core::babysat_act_outcome::refused;
				why     = core::babysat_act_refusal::head_moved;
				result  = diagnostic_outcome::failed;
				break;
			case babysat_act_answer_kind::not_sent:
				outcome = core::babysat_act_outcome::refused;
				why     = core::babysat_act_refusal::unavailable;
				result  = diagnostic_outcome::cancelled;
				break;
			case babysat_act_answer_kind::lost:
				outcome = core::babysat_act_outcome::lost;
				why     = core::babysat_act_refusal::unavailable;
				result  = diagnostic_outcome::failed;
				break;
			}
			auto settled = core::settle_babysat_act(std::move(State), flight.Ref, flight.Act, outcome, why, now());
			State        = std::move(settled.State);
			diagnose(flight.Act, result, aAnswer.HttpStatus);
			changed();
			// RFC-BPR-0144: after a press the status follows what GitHub says next.
			if (outcome != core::babysat_act_outcome::sent || flight.Act.Pressed) {
				// RFC-BPR-0139: after a refusal or a lost answer GitHub is read
				// before anything is sent; the read raises what is in the way.
				if (InFlight) {
					ReadAgain = true;
				} else {
					disarm();
					read();
				}
			}
		}

		void complete(const std::uint64_t aIdentity, babysat_read_answer aAnswer)
		{
			if (InFlight != aIdentity) {
				++Statistics.Stale;
				return;
			}
			InFlight.reset();
			Statistics.Requests += aAnswer.Requests;
			if (!may_read()) {
				// Signed out, another session, paused or nothing babysat while it ran.
				++Statistics.Stale;
				return;
			}
			const auto time = now();
			if (aAnswer.RateRemaining) {
				const auto floored = !core::babysat_reads_allowed(aAnswer.RateRemaining);
				FloorUntil         = floored ? std::optional<std::int64_t>{ std::max(aAnswer.RateReset.value_or(time + core::babysat_idle_cycle_seconds), time + 1) } : std::nullopt;
			}
			const auto limited = aAnswer.Failure == core::babysat_read_failure::rate_limited;
			if (limited) {
				++Statistics.RateLimited;
				HoldUntil = time + (aAnswer.RetryAfter ? static_cast<std::int64_t>(*aAnswer.RetryAfter) : default_babysat_retry_seconds);
			} else if (aAnswer.Failure) {
				++Statistics.Failed;
			}
			auto reads = std::vector<core::babysat_read>{ };
			auto due   = std::vector<std::pair<core::pull_request_ref, core::babysat_act>>{ };
			for (const auto& ref : targets()) {
				if (!std::ranges::binary_search(Asked, ref)) {
					// Babysat while the read ran: the next read is its first.
					continue;
				}
				auto observation = core::babysat_observation{ .At = time };
				if (aAnswer.Failure) {
					observation.Failure = *aAnswer.Failure;
				} else if (const auto found = std::ranges::find(aAnswer.Results, ref, &babysat_read_result::Ref); found != aAnswer.Results.end()) {
					observation.Read    = found->Read;
					observation.Failure = found->Failure;
				}
				if (observation.Read) {
					reads.push_back(*observation.Read);
					remember(ref, *observation.Read);
				}
				// Only the transition into a completed round is a trigger.
				// A draft associated tomorrow cannot claim today's feedback.
				const auto prior    = std::ranges::find(State.PullRequests, ref, &core::babysat_pull_request::Ref);
				const auto previous = prior != State.PullRequests.end() && prior->Memory.LastReadAt ? core::babysat_round_question(*prior, *prior->Memory.LastReadAt) : std::nullopt;
				auto       applied  = core::apply_babysat_observation(std::move(State), ref, observation);
				State               = std::move(applied.State);
				tell(ref, applied.Events, time);
				if (observation.Read) {
					check_round(ref, previous);
				}
				for (auto& act : applied.Acts) {
					due.emplace_back(ref, std::move(act));
				}
			}
			State = core::prune_babysitting(std::move(State), time);
			forget_ended();
			sync_grants();
			changed();
			if (!due.empty()) {
				begin_act(due.front().first, due.front().second);
			}
			if (aAnswer.Failure && !limited) {
				fail_later();
				return;
			}
			Failures = 0U;
			if (std::exchange(ReadAgain, false) && !limited) {
				read();
				return;
			}
			keep_cycling(limited ? *HoldUntil - time : core::babysat_cycle_seconds(reads));
		}
	};

	babysitting_host::babysitting_host(babysat_read_port&                   aProvider,
									   babysitting_store_port&              aStore,
									   effect_executor&                     aEffects,
									   decision_executor&                   aDecisions,
									   babysitting_timer_port&              aTimer,
									   babysitting_sink_port&               aSink,
									   babysitting_clock                    aClock,
									   core::babysitting_state              aLoaded,
									   std::shared_ptr<diagnostic_log_port> aLog,
									   babysat_act_port*                    aActs,
									   babysat_local_port*                  aLocal,
									   babysat_preparation_port*            aPreparation,
									   babysitting_timer_port*              aPreparationTimer)
		: Impl{ std::make_shared<implementation>(aProvider, aStore, aEffects, aDecisions, aTimer, aSink, std::move(aClock), std::move(aLoaded), std::move(aLog), aActs, aLocal,
												 aPreparation, aPreparationTimer) }
	{ }

	babysitting_host::~babysitting_host()
	{
		shutdown();
	}

	void babysitting_host::adopt(std::optional<personal_discovery_session> aSession)
	{
		auto& impl = *Impl;
		if (impl.Closing || impl.Account == aSession) {
			return;
		}
		// RFC-BPR-0139: the babysitting grant ends when the profile's account
		// changes; signing out alone ends nothing.
		if (aSession) {
			// The saved options outlive a signed-out interval and a restart.
			auto reconciled = core::end_babysat_grants(impl.State, aSession->Queue.Host, aSession->Queue.Account, impl.now());
			if (reconciled != impl.State) {
				impl.State = std::move(reconciled);
				impl.changed();
			}
		}
		if (impl.Account) {
			impl.CheckingDraft.clear();
			impl.Notifications.clear();
			impl.Waiting.clear();
			if (impl.Launched) {
				impl.State = core::cancel_babysat_preparations(std::move(impl.State), std::nullopt, impl.now());
				impl.sync_preparations();
				impl.changed();
			}
		}
		impl.Workflows.clear();
		impl.Account = std::move(aSession);
		impl.land();
		impl.sync_grants();
		impl.InFlight.reset();
		impl.FloorUntil.reset();
		impl.HoldUntil.reset();
		impl.Failures = 0U;
		impl.disarm();
		impl.read();
	}

	auto babysitting_host::start(const core::pull_request_ref& aRef, const bool aAuthored, const bool aOpen, std::string aTitle, const bool aReviewed) -> std::optional<core::babysit_refusal>
	{
		auto& impl = *Impl;
		if (impl.Closing) {
			return core::babysit_refusal::not_open;
		}
		auto started = core::start_babysitting(impl.State, aRef, aAuthored, aOpen, impl.State.Defaults, impl.now(), aReviewed);
		if (started.Refusal) {
			return started.Refusal;
		}
		impl.State = core::title_babysat(std::move(started.State), aRef, std::move(aTitle));
		impl.changed();
		// The owner, 2026-12-08: "Read it immediately." Starting writes nothing
		// to GitHub; the account's one batched read goes now, after the read in
		// flight, or when the rate floor or a wait lets it.
		if (impl.InFlight) {
			impl.ReadAgain = true;
		} else {
			impl.read();
		}
		return std::nullopt;
	}

	void babysitting_host::reviewed(const core::pull_request_ref& aRef, std::string aTitle)
	{
		auto& impl = *Impl;
		if (impl.Closing || !impl.State.BabysitReviewed || core::babysat(impl.State, aRef)) {
			return;
		}
		static_cast<void>(start(aRef, false, true, std::move(aTitle), true));
	}

	void babysitting_host::returning(const core::pull_request_ref& aRef, std::string aHead, std::string aBase)
	{
		auto& impl = *Impl;
		if (impl.Closing) {
			return;
		}
		auto next = core::note_babysat_returning(impl.State, aRef, std::move(aHead), std::move(aBase));
		if (next != impl.State) {
			impl.State = std::move(next);
			impl.changed();
		}
	}

	void babysitting_host::set_babysit_reviewed(const bool aOn)
	{
		auto& impl = *Impl;
		if (impl.Closing || impl.State.BabysitReviewed == aOn) {
			return;
		}
		impl.State.BabysitReviewed = aOn;
		impl.changed();
	}

	auto babysitting_host::babysit_reviewed() const noexcept -> bool
	{
		return Impl->State.BabysitReviewed;
	}

	auto babysitting_host::updates_due() const -> std::vector<core::pull_request_ref>
	{
		auto due = core::babysat_updates_due(Impl->State);
		std::erase_if(due, [this](const core::pull_request_ref& aRef) { return !Impl->mine(aRef); });
		return due;
	}

	auto babysitting_host::decide_update(const core::queue_item& aItem, const core::update_classification& aClassification, const core::babysat_update_facts& aFacts) -> bool
	{
		auto& impl = *Impl;
		if (impl.Closing) {
			return false;
		}
		auto step = core::decide_babysat_update(impl.State, aItem, aClassification, aFacts, impl.now());
		if (step.State == impl.State) {
			return false;
		}
		impl.State = std::move(step.State);
		impl.changed();
		return step.MarkSeen;
	}

	auto babysitting_host::show_as_new(const core::pull_request_ref& aRef) -> std::optional<std::string>
	{
		auto& impl = *Impl;
		if (impl.Closing) {
			return std::nullopt;
		}
		auto shown = core::show_babysat_update_as_new(impl.State, aRef, impl.now());
		if (shown.State == impl.State) {
			return std::nullopt;
		}
		impl.State = std::move(shown.State);
		impl.changed();
		return std::move(shown.RestoreSeen);
	}

	void babysitting_host::stop(const core::pull_request_ref& aRef)
	{
		auto& impl = *Impl;
		if (impl.Closing || !core::babysat(impl.State, aRef)) {
			return;
		}
		std::erase_if(impl.Workflows, [&](const auto& aSeen) { return aSeen.Ref == aRef; });
		impl.State = core::stop_babysitting(std::move(impl.State), aRef, impl.now());
		impl.sync_grants();
		impl.changed();
		impl.sync_preparations();
		if (!impl.may_read()) {
			impl.disarm();
		}
	}

	void babysitting_host::remove(const core::pull_request_ref& aRef)
	{
		auto& impl = *Impl;
		if (impl.Closing || !core::babysitting_removable(impl.State, aRef)) {
			return;
		}
		impl.State = core::remove_babysitting(std::move(impl.State), aRef);
		impl.changed();
	}

	void babysitting_host::pause(const bool aPaused)
	{
		auto& impl = *Impl;
		if (impl.Closing || impl.State.Paused == aPaused) {
			return;
		}
		impl.State = core::pause_babysitting(std::move(impl.State), aPaused, impl.now());
		impl.changed();
		impl.sync_preparations();
		if (aPaused) {
			impl.InFlight.reset();
			impl.disarm();
			return;
		}
		impl.read();
	}

	void babysitting_host::look(const core::pull_request_ref& aRef, std::string aTitle)
	{
		auto& impl = *Impl;
		if (impl.Closing) {
			return;
		}
		auto next = core::title_babysat(core::look_at_babysat(impl.State, aRef, impl.now()), aRef, std::move(aTitle));
		if (next != impl.State) {
			impl.State = std::move(next);
			impl.changed();
		}
	}

	void babysitting_host::set_options(const core::pull_request_ref& aRef, const core::babysat_options& aOptions)
	{
		auto& impl = *Impl;
		auto  next = core::set_babysat_options(impl.State, aRef, aOptions, impl.now());
		if (impl.Closing || next == impl.State) {
			return;
		}
		impl.State = std::move(next);
		impl.sync_grants();
		impl.changed();
		impl.sync_preparations();
	}

	auto babysitting_host::grant(const core::pull_request_ref& aRef, const core::babysat_act_kind aAct) const -> babysitting_grant
	{
		return Impl->held(aRef, aAct);
	}

	void babysitting_host::set_defaults(const core::babysat_options& aOptions)
	{
		auto& impl = *Impl;
		if (impl.Closing || impl.State.Defaults == aOptions) {
			return;
		}
		impl.State.Defaults = aOptions;
		impl.changed();
	}

	auto babysitting_host::defaults() const noexcept -> const core::babysat_options&
	{
		return Impl->State.Defaults;
	}

	void babysitting_host::restore(core::babysitting_state aState)
	{
		auto& impl = *Impl;
		if (impl.Closing) {
			return;
		}
		impl.Workflows.clear();
		impl.State = core::cancel_babysat_preparations(std::move(aState), std::nullopt, impl.now());
		impl.sync_grants();
		impl.changed();
		impl.sync_preparations();
		if (impl.InFlight) {
			impl.ReadAgain = true;
		} else {
			impl.disarm();
			impl.read();
		}
	}

	void babysitting_host::tick()
	{
		Impl->Scheduled.reset();
		Impl->read();
	}

	void babysitting_host::check_now()
	{
		auto& impl = *Impl;
		if (impl.Closing) {
			return;
		}
		if (impl.InFlight) {
			impl.ReadAgain = true;
			return;
		}
		impl.disarm();
		impl.read();
	}

	auto babysitting_host::press(const core::pull_request_ref& aRef, const core::babysat_act& aAct) -> bool
	{
		auto& impl = *Impl;
		if (!aAct.Pressed || impl.Acting || !impl.may_press(aRef)) {
			return false;
		}
		// The press is the grant: one write of this act on this pull request.
		const auto identity = impl.NextRequest++;
		impl.Acting         = implementation::act_flight{ .Ref = aRef, .Act = aAct, .Identity = identity, .Press = issue_babysitting_press_grant(aRef, aAct.Kind) };
		++impl.Statistics.Presses;
		const auto& session = *impl.Account;
		auto        request = babysat_read_request{
			.Session = session,
			.Context = core::github_session_request_context{
				.Request            = core::request_id{ identity },
				.ApplicationSession = session.Context.ApplicationSession,
				.Profile            = session.Context.Profile,
				.IdentityGeneration = session.Context.IdentityGeneration,
			},
			.PullRequests = { aRef },
		};
		if (impl.Observer) {
			try {
				impl.Observer();
			} catch (...) { }
		}
		auto weak = impl.weak_from_this();
		try {
			impl.Provider.read_babysat(std::move(request), [weak, identity, decisions = &impl.Decisions](babysat_read_answer aAnswer) {
				if (!weak.lock()) {
					return;
				}
				decisions->post([weak, identity, answer = std::move(aAnswer)]() mutable {
					if (const auto live = weak.lock()) {
						live->read_before_act(identity, std::move(answer));
					}
				});
			});
		} catch (...) {
			const auto flight = *impl.Acting;
			impl.decline_press(flight, core::babysat_act_refusal::unavailable);
		}
		return true;
	}

	auto babysitting_host::apply(const babysitting_intent& aIntent) -> std::optional<core::babysit_refusal>
	{
		switch (aIntent.Gesture) {
		case babysitting_gesture::start:     return start(aIntent.Ref, aIntent.Authored, aIntent.Open, aIntent.Title, aIntent.Reviewed);
		case babysitting_gesture::stop:      stop(aIntent.Ref); break;
		case babysitting_gesture::remove:    remove(aIntent.Ref); break;
		case babysitting_gesture::pause:     pause(true); break;
		case babysitting_gesture::resume:    pause(false); break;
		case babysitting_gesture::look:      look(aIntent.Ref, aIntent.Title); break;
		case babysitting_gesture::options:   set_options(aIntent.Ref, aIntent.Options); break;
		case babysitting_gesture::defaults:  set_defaults(aIntent.Options); break;
		case babysitting_gesture::stated:    state_preparation(); break;
		case babysitting_gesture::discard:   discard(aIntent.Run); break;
		case babysitting_gesture::budget:    set_budget(aIntent.Budget); break;
		case babysitting_gesture::check_now: check_now(); break;
		case babysitting_gesture::workflow:
			if (aIntent.Workflow && aIntent.Ref == aIntent.Workflow->Ref) {
				Impl->observe_workflow(*aIntent.Workflow, aIntent.Looking);
			}
			break;
		case babysitting_gesture::press:
			if (aIntent.Act) {
				static_cast<void>(press(aIntent.Ref, *aIntent.Act));
			}
			break;
		// The composition restores the Seen `show_as_new` names; here it is
		// only recorded.
		case babysitting_gesture::show_as_new:      static_cast<void>(show_as_new(aIntent.Ref)); break;
		case babysitting_gesture::babysit_reviewed: set_babysit_reviewed(aIntent.Reviewed); break;
		}
		return std::nullopt;
	}

	auto babysitting_host::projection() const -> babysitting_projection
	{
		return {
			.State          = Impl->State,
			.RateFloorUntil = Impl->FloorUntil,
			.Agent          = Impl->Agent,
			.Reads          = Impl->Reads,
			.Pressing       = Impl->Acting && Impl->Acting->Act.Pressed ? std::optional{ Impl->Acting->Ref } : std::nullopt,
			.Workflows      = Impl->Workflows,
		};
	}

	void babysitting_host::set_observer(std::function<void()> aObserver)
	{
		Impl->Observer = std::move(aObserver);
	}

	auto babysitting_host::activate() -> std::optional<core::pull_request_ref>
	{
		auto& impl = *Impl;
		if (impl.LastPosted) {
			look(*impl.LastPosted);
		}
		return impl.LastPosted;
	}

	void babysitting_host::shutdown() noexcept
	{
		auto& impl = *Impl;
		if (impl.Closing) {
			return;
		}
		try {
			impl.disarm();
		} catch (...) { }
		impl.Closing = true;
		impl.land();
		impl.sync_grants();
		// RFC-BPR-0141: a preparation run in flight is cancelled with the host.
		impl.Waiting.clear();
		if (impl.Launched) {
			try {
				impl.disarm_preparation();
				impl.State = core::cancel_babysat_preparations(std::move(impl.State), std::nullopt, impl.now());
				impl.Preparation->cancel(*impl.Launched);
				++impl.Statistics.PreparationsStopped;
			} catch (...) { }
			impl.Launched.reset();
			impl.WritePending = true;
		}
		// The effect lane runs its writes in order before it closes.
		if (impl.WritePending) {
			impl.post_write();
		}
	}

	auto babysitting_host::state() const noexcept -> const core::babysitting_state&
	{
		return Impl->State;
	}

	auto babysitting_host::rate_floor_until() const noexcept -> std::optional<std::int64_t>
	{
		return Impl->FloorUntil;
	}

	auto babysitting_host::statistics() const noexcept -> babysitting_statistics
	{
		return Impl->Statistics;
	}

	auto babysitting_host::quiescent() const noexcept -> bool
	{
		return !Impl->InFlight && !Impl->Acting && !Impl->Launched && Impl->Writes == 0U && !Impl->WritePending;
	}

	auto babysitting_host::scheduled() const noexcept -> std::optional<std::uint32_t>
	{
		return Impl->Scheduled;
	}

	void babysitting_host::set_preparation_agent(std::optional<core::babysat_preparation_agent> aAgent)
	{
		auto& impl = *Impl;
		if (impl.Closing || impl.Agent == aAgent) {
			return;
		}
		impl.Agent = std::move(aAgent);
		if (impl.Observer) {
			try {
				impl.Observer();
			} catch (...) { }
		}
		impl.pump();
		impl.deliver_notifications();
	}

	void babysitting_host::set_user_runs_active(const bool aActive)
	{
		auto& impl = *Impl;
		if (impl.UserRunsActive == aActive) {
			return;
		}
		impl.UserRunsActive = aActive;
		impl.pump();
		impl.deliver_notifications();
	}

	auto babysitting_host::prepare(const core::babysat_preparation_request& aRequest) -> core::babysat_preparation_admission
	{
		return Impl->prepare(aRequest);
	}

	void babysitting_host::preparation_tick()
	{
		Impl->preparation_tick();
	}

	void babysitting_host::set_answer_observer(std::function<void(const core::babysat_preparation_run&, const std::string&)> aObserver)
	{
		Impl->AnswerObserver = std::move(aObserver);
	}

	auto babysitting_host::waiting_preparations() const -> std::vector<core::babysat_preparation_request>
	{
		return Impl->Waiting;
	}

	void babysitting_host::state_preparation()
	{
		auto& impl = *Impl;
		if (impl.Closing || impl.State.PreparationStated) {
			return;
		}
		impl.State = core::state_babysat_preparation(std::move(impl.State));
		impl.changed();
	}

	void babysitting_host::discard(const std::uint64_t aRun)
	{
		auto& impl = *Impl;
		auto  next = core::discard_babysat_preparation(impl.State, aRun);
		if (impl.Closing || next == impl.State) {
			return;
		}
		impl.State = std::move(next);
		impl.changed();
	}

	void babysitting_host::set_budget(const core::babysat_preparation_budget& aBudget)
	{
		auto& impl = *Impl;
		auto  next = core::set_babysat_preparation_budget(impl.State, aBudget);
		if (impl.Closing || next == impl.State) {
			return;
		}
		impl.State = std::move(next);
		impl.changed();
		if (impl.Launched) {
			impl.arm_preparation();
		}
		impl.pump();
		impl.deliver_notifications();
	}

	namespace {
		[[nodiscard]] auto associated_with(const core::local_draft& aDraft, const core::pull_request_ref& aRef) -> bool
		{
			const auto lower = [](std::string aText) {
				std::ranges::transform(aText, aText.begin(), [](const unsigned char aCharacter) { return static_cast<char>(std::tolower(aCharacter)); });
				return aText;
			};

			const auto& association = aDraft.Association;
			return association && association->Number == static_cast<std::uint64_t>(aRef.Number) && lower(association->Host) == lower(aRef.Host)
				&& lower(association->Owner + "/" + association->Name) == lower(aRef.Repository);
		}
	}
	auto babysat_feedback_draft(local_draft_store& aStore, const core::pull_request_ref& aRef) -> std::optional<core::local_draft>
	{
		auto drafts = aStore.list();
		auto found  = std::optional<core::local_draft>{ };
		if (drafts) {
			for (auto& draft : *drafts) {
				if (associated_with(draft, aRef) && !draft.Candidates.empty()) {
					if (found) {
						return std::nullopt;
					}
					found.emplace(std::move(draft));
				}
			}
		}
		return found;
	}

	auto babysat_local_commits_of(local_draft_store& aStore, author_git_port* const aGit, const core::pull_request_ref& aRef, const std::string& aHostedHead, const std::stop_token aStop)
		-> core::babysat_local_commits
	{
		try {
			const auto drafts = aStore.list();
			if (!drafts) {
				return core::babysat_local_commits::unknown;
			}
			const auto hosted = core::parse_git_commit_oid(aHostedHead);
			auto       result = core::babysat_local_commits::none;
			for (const auto& draft : *drafts) {
				if (!associated_with(draft, aRef)) {
					continue;
				}
				if (aGit == nullptr || !hosted || aStop.stop_requested()) {
					return core::babysat_local_commits::unknown;
				}
				const auto status = aGit->status(draft.Worktree.Location, aStop);
				if (!status || !status->Head) {
					return core::babysat_local_commits::unknown;
				}
				result = core::babysat_local_commits::pushed;
				if (*status->Head == *hosted) {
					continue;
				}
				// The hosted head must be known here to count against it;
				// otherwise what the branch holds beyond it cannot be told.
				const auto known = aGit->has_commit(draft.Worktree.Location, *hosted, aStop);
				if (!known || !*known) {
					return core::babysat_local_commits::unknown;
				}
				const auto ahead = aGit->count_commits(draft.Worktree.Location, *status->Head, *hosted, aStop);
				if (!ahead) {
					return core::babysat_local_commits::unknown;
				}
				if (*ahead > 0U) {
					return core::babysat_local_commits::unpushed;
				}
			}
			return result;
		} catch (...) {
			return core::babysat_local_commits::unknown;
		}
	}
} // namespace bpr::application
