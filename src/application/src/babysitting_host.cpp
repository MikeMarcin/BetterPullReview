#include "bpr/application/babysitting_host.hpp"

#include <algorithm>
#include <string_view>
#include <utility>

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

		implementation(babysat_read_port& aProvider, babysitting_store_port& aStore, effect_executor& aEffects, decision_executor& aDecisions,
					   babysitting_timer_port& aTimer, babysitting_sink_port& aSink, babysitting_clock aClock, core::babysitting_state aLoaded,
					   std::shared_ptr<diagnostic_log_port> aLog)
			: Provider{ aProvider }
			, Store{ aStore }
			, Effects{ aEffects }
			, Decisions{ aDecisions }
			, Timer{ aTimer }
			, Sink{ aSink }
			, Clock{ std::move(aClock) }
			, Log{ std::move(aLog) }
			, State{ std::move(aLoaded) }
		{ }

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

		void changed()
		{
			write();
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
				}
				auto applied           = core::apply_babysat_observation(std::move(State), ref, observation);
				State                  = std::move(applied.State);
				const auto pullRequest = std::ranges::find(State.PullRequests, ref, &core::babysat_pull_request::Ref);
				const auto base        = pullRequest != State.PullRequests.end() ? pullRequest->Base : std::string{ };
				for (const auto& event : applied.Events) {
					if (event.Decision == core::babysat_decision::raise) {
						++Statistics.Raised;
					}
					if (!babysat_notifies(event)) {
						continue;
					}
					try {
						const auto title = pullRequest != State.PullRequests.end() ? pullRequest->Title : std::string{ };
						if (Sink.post(babysat_notification_title(ref, title), babysat_notification_body(ref, event, base))) {
							++Statistics.Posted;
							LastPosted = ref;
						}
					} catch (...) { }
				}
			}
			State = core::prune_babysitting(std::move(State), time);
			changed();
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
									   std::shared_ptr<diagnostic_log_port> aLog)
		: Impl{ std::make_shared<implementation>(aProvider, aStore, aEffects, aDecisions, aTimer, aSink, std::move(aClock), std::move(aLoaded), std::move(aLog)) }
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
		impl.Account = std::move(aSession);
		impl.InFlight.reset();
		impl.FloorUntil.reset();
		impl.HoldUntil.reset();
		impl.Failures = 0U;
		impl.disarm();
		impl.read();
	}

	auto babysitting_host::start(const core::pull_request_ref& aRef, const bool aAuthored, const bool aOpen, std::string aTitle) -> std::optional<core::babysit_refusal>
	{
		auto& impl = *Impl;
		if (impl.Closing) {
			return core::babysit_refusal::not_open;
		}
		auto started = core::start_babysitting(impl.State, aRef, aAuthored, aOpen, impl.State.Defaults, impl.now());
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

	void babysitting_host::stop(const core::pull_request_ref& aRef)
	{
		auto& impl = *Impl;
		if (impl.Closing || !core::babysat(impl.State, aRef)) {
			return;
		}
		impl.State = core::stop_babysitting(std::move(impl.State), aRef, impl.now());
		impl.changed();
		if (!impl.may_read()) {
			impl.disarm();
		}
	}

	void babysitting_host::pause(const bool aPaused)
	{
		auto& impl = *Impl;
		if (impl.Closing || impl.State.Paused == aPaused) {
			return;
		}
		impl.State = core::pause_babysitting(std::move(impl.State), aPaused, impl.now());
		impl.changed();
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
		auto&      impl  = *Impl;
		const auto found = std::ranges::find(impl.State.PullRequests, aRef, &core::babysat_pull_request::Ref);
		if (impl.Closing || found == impl.State.PullRequests.end() || found->EndedAt || found->Options == aOptions) {
			return;
		}
		found->Options = aOptions;
		impl.changed();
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
		impl.State = std::move(aState);
		impl.changed();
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

	auto babysitting_host::apply(const babysitting_intent& aIntent) -> std::optional<core::babysit_refusal>
	{
		switch (aIntent.Gesture) {
		case babysitting_gesture::start:    return start(aIntent.Ref, aIntent.Authored, aIntent.Open, aIntent.Title);
		case babysitting_gesture::stop:     stop(aIntent.Ref); break;
		case babysitting_gesture::pause:    pause(true); break;
		case babysitting_gesture::resume:   pause(false); break;
		case babysitting_gesture::look:     look(aIntent.Ref, aIntent.Title); break;
		case babysitting_gesture::options:  set_options(aIntent.Ref, aIntent.Options); break;
		case babysitting_gesture::defaults: set_defaults(aIntent.Options); break;
		}
		return std::nullopt;
	}

	auto babysitting_host::projection() const -> babysitting_projection
	{
		return { .State = Impl->State, .RateFloorUntil = Impl->FloorUntil };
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
		return !Impl->InFlight && Impl->Writes == 0U && !Impl->WritePending;
	}

	auto babysitting_host::scheduled() const noexcept -> std::optional<std::uint32_t>
	{
		return Impl->Scheduled;
	}
} // namespace bpr::application
