#include "../support/insights_observer.hpp"
#include "bpr/application/diagnostic_log_port.hpp"
#include "bpr/application/manual_executor.hpp"
#include "bpr/application/publication_lease.hpp"
#include "bpr/application/review_mutation_application_host.hpp"
#include "bpr/application/review_submission_application_host.hpp"
#include "bpr/application/review_tour_projection.hpp"
#include "review_submission_execution_authority.hpp"
#include <array>
#include <cstdlib>
#include <iostream>
#include <map>
#include <ranges>
#include <stdexcept>
#include <type_traits>

namespace {
	using namespace bpr;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	/// [[BPR-2462]]. Owner, 2026-12-01, of a freshly drafted tour: the banner
	/// read "No of four stops can publish as they are." and offered another
	/// connection for lines no connection could show. Every count reads as
	/// English; a stop whose lines GitHub cannot show is moved, and another
	/// connection is offered only for an operation this one cannot make.
	void refused_tours_say_why()
	{
		using remedy  = application::tour_publication_remedy;
		using problem = core::tour_destination_problem;
		using gap     = core::tour_source_gap;
		expect(application::tour_stops_that_publish(0U, 4U) == "None of the four stops can publish as they are.", "none of four");
		expect(application::tour_stops_that_publish(1U, 4U) == "One of four stops can publish as it is.", "one of four");
		expect(application::tour_stops_that_publish(7U, 9U) == "Seven of nine stops can publish as they are.", "seven of nine");
		expect(application::tour_stops_that_publish(0U, 12U) == "None of the 12 stops can publish as they are.", "past ten, figures");
		expect(application::tour_stops_that_publish(11U, 12U) == "11 of 12 stops can publish as they are.", "eleven of twelve");
		expect(application::tour_stops_that_publish(0U, 1U) == "The stop cannot publish as it is.", "a tour of one stop");
		expect(application::tour_stops_that_publish(2U, 2U) == "All two stops can publish as they are.", "every stop");
		const auto stop    = [](const std::size_t aNumber, const problem aProblem, const gap aGap = gap::none) { return application::tour_refused_stop{ .Number = aNumber, .Id = core::tour_stop_id{ aNumber * 10U }, .Problem = aProblem, .Gap = aGap }; };
		const auto outside = std::vector{ stop(1U, problem::source_unavailable, gap::outside_pull_request), stop(2U, problem::source_unavailable, gap::outside_pull_request), stop(3U, problem::source_unavailable, gap::outside_pull_request), stop(4U, problem::source_unavailable, gap::outside_pull_request) };
		auto       banner  = application::tour_publication_refusal(outside, 4U);
		expect(banner.Title == "GitHub cannot show these stops' lines" && banner.Why == "Stops 1 to 4 are on lines this pull request's files do not have at its head." && banner.OnGitHub == "Nothing was sent. None of the four stops can publish as they are.", "lines outside the pull request say so");
		expect(banner.Actions == std::vector{ remedy::move_stops } && banner.MoveTo == core::tour_stop_id{ 10U }, "lines no connection shows offer only Move");
		banner = application::tour_publication_refusal(std::vector{ stop(2U, problem::source_unavailable, gap::earlier_head) }, 3U);
		expect(banner.Title == "GitHub cannot show this stop's lines" && banner.Why == "Stop 2 is on an earlier head of the pull request, and its code was not kept." && banner.OnGitHub == "Nothing was sent. Two of three stops can publish as they are.", "an earlier head says so");
		banner = application::tour_publication_refusal(std::vector{ stop(1U, problem::source_unavailable, gap::files_unread), stop(2U, problem::source_unavailable, gap::files_unread) }, 2U);
		expect(banner.Title == "This tour cannot publish yet" && banner.Why == "This pull request's files at its current head have not been read yet, so nothing confirms where stops 1 and 2 are." && banner.Actions == std::vector{ remedy::preview_again }, "unread files ask for another preview, not a move or a connection");
		banner = application::tour_publication_refusal(std::vector{ stop(4U, problem::off_hunk), stop(8U, problem::off_hunk) }, 9U);
		expect(banner.Title == "This connection cannot publish this tour" && banner.Why == "Stops 4 and 8 need file comments, and this connection cannot create them." && banner.OnGitHub == "Nothing was sent. Seven of nine stops can publish as they are.", "an operation the connection lacks");
		expect(banner.Actions == std::vector{ remedy::move_stops, remedy::other_connection } && banner.MoveTo == core::tour_stop_id{ 40U }, "another connection is offered for an operation");
		banner = application::tour_publication_refusal(std::vector{ stop(1U, problem::historical_changed), stop(2U, problem::source_unavailable, gap::no_lines) }, 2U);
		expect(banner.Why == "Stop 1 needs conversation comments, and this connection cannot create them. Stop 2 has no lines chosen." && banner.Actions == std::vector{ remedy::move_stops, remedy::other_connection }, "both reasons, each said once");
		expect(banner.Why.find("a source GitHub can show") == std::string::npos, "the old words are gone");
	}

	[[nodiscard]] auto request() -> application::review_submission_request
	{
		auto bytes = std::array<std::uint8_t, 32>{ };
		bytes.fill(1U);
		const auto target = core::review_mutation_target{
			.Host = core::git_host_id{ 1U }, .Repository = core::repository_id{ 2U }, .PullRequest = core::pull_request_id{ 3U }, .ExpectedHead = core::git_commit_oid{ core::git_hash_algorithm::sha256, bytes }
		};
		const auto draft = core::review_submission_draft{
			.Id = core::review_submission_draft_id{ 7U }, .Target = target, .ActingAccount = core::github_account_id{ 4U }, .Disposition = core::review_disposition::approve
		};
		const auto begun = core::apply(draft, { .Id = draft.Id, .Kind = core::review_submission_command_kind::begin_submit });
		return { .Proposal = *core::propose(*begun.Draft), .IdempotencyKey = "fixture-review-key", .LiveBinding = application::review_submission_live_binding{ .Target = { .Semantic = target, .Hostname = application::github_canonical_hostname{ "github.com" }, .Repository = { .Owner = "fixture-owner", .Name = "fixture-repo" }, .Number = core::pull_request_number{ 1U }, .RepositoryDatabaseId = 11U, .RepositoryNodeId = "R_fixture", .PullRequestDatabaseId = 12U, .PullRequestNodeId = "PR_fixture", .BaseRepositoryDatabaseId = 11U, .BaseOid = target.ExpectedHead, .BaseRef = "main", .HeadRef = "fixture-review", .Open = true }, .ActingIdentity = { .Account = draft.ActingAccount, .DatabaseId = 5U, .NodeId = "U_fixture", .Login = "fixture-reviewer" } } };
	}

	[[nodiscard]] auto receipt() -> application::review_submission_receipt
	{
		const auto proposal = request().Proposal;
		return { .ReviewDatabaseId = application::review_database_id{ 42U },
				 .ReviewNodeId     = "PRR_fixture",
				 .Target           = proposal.Target,
				 .ActingAccount    = proposal.ActingAccount,
				 .Disposition      = proposal.Disposition };
	}

	struct provider_state
	{
		bool                                                InEffect      = false;
		bool                                                MisboundFacts = false;
		std::optional<application::review_mutation_failure> FactoryFailure;
		std::size_t                                         Created = 0U, Destroyed = 0U, Submitted = 0U, Reconciled = 0U, Tours = 0U, Settled = 0U;
		/// [[BPR-2680]]. Answer a leftover choice as the other choice.
		bool                                                        MisanswerLeftover = false;
		std::vector<application::review_submission_request>         Pending;
		std::function<void(application::review_submission_result&)> Answer;
		/// [[BPR-1345]]. What each key's lookup answers.
		std::map<std::string, std::expected<std::optional<application::review_submission_request>, application::review_mutation_failure>> Admitted;
		std::size_t                                                                                                                       Lookups = 0U;
		/// [[BPR-1541]]. Why each key was last left unknown, as its record keeps it.
		std::map<std::string, core::review_submission_unknown_diagnosis> Kept;
	};
	struct provider final : application::review_submission_port
	{
		std::shared_ptr<provider_state> State;
		explicit provider(std::shared_ptr<provider_state> aState)
			: State{ std::move(aState) }
		{
			expect(State->InEffect, "provider construction runs off decision lane");
			++State->Created;
		}
		~provider() override
		{
			expect(State->InEffect, "provider/storage teardown runs off decision lane");
			++State->Destroyed;
		}
		auto tour_destinations(const core::review_tour& aTour, std::stop_token aStop) -> application::tour_destination_observations override
		{
			expect(State->InEffect, "destination operation facts are obtained off the decision lane");
			auto result = application::review_submission_port::tour_destinations(aTour, aStop);
			if (result && State->MisboundFacts) {
				++result->Revision;
			}
			return result;
		}
		auto settle_leftover_review(const application::staged_review_plan&, const application::staged_leftover_review& aReview, const core::leftover_review_choice aChoice, std::stop_token, std::function<bool()> aAuthorize) -> application::staged_leftover_result override
		{
			expect(State->InEffect, "the leftover review's write stays on the effect lane");
			++State->Settled;
			expect(aReview.Id == application::review_database_id{ 99U } && aAuthorize && aAuthorize(), "the provider is given the review and a live authorizer");
			const auto discard = aChoice == core::leftover_review_choice::discard;
			return { .Choice = State->MisanswerLeftover ? (discard ? core::leftover_review_choice::submit : core::leftover_review_choice::discard) : aChoice, .Outcome = discard ? core::leftover_review_outcome::discarded : core::leftover_review_outcome::submitted };
		}
		auto publish_tour(const application::staged_review_plan& aPlan, std::stop_token, application::staged_child_authorizer aAuthorize) -> application::staged_publication_result override
		{
			expect(State->InEffect, "tour publication stays on effect lane");
			++State->Tours;
			application::staged_publication_record record{ .Plan = aPlan, .Pending = application::staged_initial_request(aPlan) };
			auto                                   changed = record;
			changed.Plan.Generation++;
			expect(!aAuthorize(changed), "child grant refuses different draft generation");
			changed = record;
			changed.Pending->Body += "changed";
			expect(!aAuthorize(changed), "child grant refuses unpreviewed body");
			expect(aAuthorize(record) && !aAuthorize(record), "one exact durable child revision consumes once");
			return { application::staged_publication_state::ready, record };
		}
		auto pending(std::stop_token) -> application::review_submission_discovery override
		{
			expect(State->InEffect, "pending discovery runs on effect lane");
			return State->Pending;
		}
		auto last_unknown(const std::string& aKey, std::stop_token) -> std::optional<core::review_submission_unknown_diagnosis> override
		{
			expect(State->InEffect, "a kept reason is read on the effect lane");
			const auto kept = State->Kept.find(aKey);
			return kept != State->Kept.end() ? std::optional{ kept->second } : std::nullopt;
		}
		auto result(const application::review_submission_request& aRequest) -> application::review_submission_result
		{
			expect(State->InEffect, "provider submission runs on effect lane");
			auto value                 = application::review_submission_result{ .Request     = aRequest,
																				.Publication = application::review_submission_publication::published,
																				.Receipt     = receipt() };
			value.Receipt->Disposition = aRequest.Proposal.Disposition;
			if (State->Answer) {
				State->Answer(value);
			}
			return value;
		}
		auto submit_and_reconcile(const application::review_submission_request& aRequest, std::stop_token) -> application::review_submission_result override
		{
			++State->Submitted;
			return result(aRequest);
		}
		auto reconcile(const application::review_submission_request& aRequest, std::stop_token) -> application::review_submission_result override
		{
			++State->Reconciled;
			return result(aRequest);
		}
		auto admitted(const std::string& aKey, std::stop_token) -> std::expected<std::optional<application::review_submission_request>, application::review_mutation_failure> override
		{
			expect(State->InEffect, "a lookup runs on the effect lane");
			++State->Lookups;
			const auto found = State->Admitted.find(aKey);
			return found == State->Admitted.end() ? std::expected<std::optional<application::review_submission_request>, application::review_mutation_failure>{ std::nullopt } : found->second;
		}
	};
	struct effects final : application::effect_executor
	{
		application::manual_executor    Queue;
		std::shared_ptr<provider_state> State;
		bool                            Throw = false;
		explicit effects(std::shared_ptr<provider_state> aState)
			: State{ std::move(aState) }
		{ }
		void post(std::function<void()> aTask) override
		{
			if (Throw) {
				throw std::runtime_error{ "queue refused" };
			}
			Queue.post([this, task = std::move(aTask)] { State->InEffect = true; task(); State->InEffect = false; });
		}
	};
	struct projection final : application::review_submission_projection_port
	{
		std::shared_ptr<provider_state>                           State;
		std::vector<application::review_submission_host_terminal> Terminals;
		std::vector<application::review_submission_host_context>  Started;
		std::function<void()>                                     Feedback;
		explicit projection(std::shared_ptr<provider_state> aState)
			: State{ std::move(aState) }
		{ }
		void publish(const application::review_submission_host_terminal& aTerminal) override
		{
			expect(!State->InEffect, "terminals publish only on decision lane");
			Terminals.push_back(aTerminal);
			if (Feedback) {
				Feedback();
			}
		}
		void started(const application::review_submission_host_context& aContext) override
		{
			expect(!State->InEffect, "a start is told only on decision lane");
			expect(Terminals.empty() || Terminals.back().Context != aContext, "a start never follows its own terminal");
			Started.push_back(aContext);
		}
	};
	/// [[BPR-2263]]. Every event the host records.
	struct recording_log final : application::diagnostic_log_port
	{
		std::vector<application::diagnostic_event> Events;
		auto                                       record(const application::diagnostic_event& aEvent) noexcept -> application::diagnostic_log_status override
		{
			Events.push_back(aEvent);
			return status();
		}
		auto status() const noexcept -> application::diagnostic_log_status override { return application::diagnostic_log_status::available; }
	};
	struct fixture
	{
		std::shared_ptr<provider_state>                 State = std::make_shared<provider_state>();
		effects                                         Effects{ State };
		application::manual_executor                    Decisions;
		projection                                      Projection{ State };
		core::application_session_id                    Session{ 1U };
		core::request_generation                        Generation{ 2U };
		std::shared_ptr<tests::insights_observer>       Insights = std::make_shared<tests::insights_observer>();
		std::shared_ptr<recording_log>                  Log      = std::make_shared<recording_log>();
		application::review_submission_application_host Host{
			[state = State]() -> std::expected<std::unique_ptr<application::review_submission_port>, application::review_mutation_failure> { if(state->FactoryFailure){return std::unexpected(*state->FactoryFailure);} return std::make_unique<provider>(state); },
			*request().LiveBinding,
			Session,
			Generation,
			Effects,
			Decisions,
			Projection,
			{ Insights, { } },
			Log
		};
		auto grant(const application::review_submission_request& aRequest = request()) -> application::review_submission_execution_grant
		{
			return application::make_review_submission_testing_grant(Session, Generation, aRequest);
		}
		void drain()
		{
			Effects.Queue.drain();
			Decisions.drain();
		}
		auto outcome() const -> const application::review_submission_result&
		{
			return std::get<application::review_submission_result>(Projection.Terminals.back().Outcome);
		}
		~fixture()
		{
			Host.shutdown();
			drain();
		}
	};
	void test_exact_destination_observations()
	{
		fixture    f;
		const auto input       = request();
		auto       fingerprint = std::array<std::uint8_t, 32>{ };
		fingerprint.fill(1);
		core::review_tour query{ .Id = core::tour_draft_id{ 1 }, .Owner = { core::bpr_profile_id{ 1 }, input.Proposal.Target.Host, core::host_authority_fingerprint{ fingerprint }, input.Proposal.ActingAccount, input.Proposal.Target.Repository, input.Proposal.Target.PullRequest }, .Base = input.Proposal.Target.ExpectedHead, .Head = input.Proposal.Target.ExpectedHead };
		const auto        read = f.Host.observe_tour_destinations(query);
		expect(read && f.Projection.Terminals.empty(), "destination read is queued without inline provider access");
		f.drain();
		const auto& facts = std::get<application::tour_destination_observations>(f.Projection.Terminals.back().Outcome);
		expect(facts && facts->Owner == query.Owner && facts->Revision == query.Revision && facts->Observations.empty(), "production default grants no operation facts");
		f.State->MisboundFacts = true;
		expect(f.Host.observe_tour_destinations(query).has_value(), "misbound provider response course queued");
		f.drain();
		expect(!std::get<application::tour_destination_observations>(f.Projection.Terminals.back().Outcome), "facts for another revision cannot reach the editor");
		const auto before    = f.Projection.Terminals.size();
		const auto cancelled = f.Host.observe_tour_destinations(query);
		expect(cancelled.has_value(), "cancellable exact source read queued");
		f.Host.cancel(*cancelled);
		f.drain();
		expect(f.Projection.Terminals.size() == before + 1 && !std::get<application::tour_destination_observations>(f.Projection.Terminals.back().Outcome), "cancelled observation emits one decision-lane terminal without facts");
		query.Owner.Account = core::github_account_id{ 999 };
		expect(!f.Host.observe_tour_destinations(query), "another account cannot query this provider scope");
		expect(f.State->Submitted == 0 && f.State->Tours == 0, "observing operations creates no remote effects");
	}
	/// [[RFC-BPR-0105]]. Accepted work that has not begun can be abandoned:
	/// its one terminal (cancelled, nothing sent) arrives at once, the host is
	/// free, and the queued effect never runs. Work that began cannot be.
	void test_abandon_before_start()
	{
		fixture    f;
		const auto waiting = f.Host.submit(request(), f.grant());
		expect(waiting.has_value() && !f.Host.is_quiescent(), "a submission waits on its lane");
		expect(f.Host.abandon(*waiting), "a submission that has not begun is abandoned");
		expect(!f.Host.abandon(*waiting), "and only once");
		f.Decisions.drain();
		expect(f.Projection.Terminals.size() == 1U && f.Host.is_quiescent(), "its terminal arrives before the lane runs it, and frees the host");
		const auto& ended = f.outcome();
		expect(ended.Publication == application::review_submission_publication::definitely_not_published && ended.Failure == application::review_mutation_failure::cancelled,
			   "it ended unsent and cancelled");
		f.drain();
		expect(f.State->Submitted == 0U && f.State->Created == 0U && f.Projection.Terminals.size() == 1U && f.Projection.Started.empty(),
			   "the queued effect never runs, starts nothing and sends no second terminal");

		const auto sending = f.Host.submit(request(), f.grant());
		expect(sending.has_value(), "the freed host accepts the next submission");
		f.Effects.Queue.drain();
		expect(!f.Host.abandon(*sending), "work that began cannot be abandoned");
		f.Decisions.drain();
		expect(f.Projection.Started.size() == 1U && f.Projection.Started.front() == *sending && f.State->Submitted == 1U, "its start is told before its terminal");
		expect(f.outcome().Publication == application::review_submission_publication::published, "and it publishes");
	}
	/// [[BPR-2263]]. Each refusal before the provider runs answers not
	/// published with its own reason, and is logged as its ending; a
	/// renewed factory builds the next provider.
	void test_pre_send_refusals()
	{
		using reason      = core::review_submission_refusal_reason;
		const auto ending = [](const fixture& aFixture) -> std::optional<core::review_submission_ending_diagnosis> {
			for (const auto& event : aFixture.Log->Events | std::views::reverse) {
				if (event.ReviewEnding) {
					return event.ReviewEnding;
				}
			}
			return std::nullopt;
		};
		{
			fixture f;
			f.State->FactoryFailure = application::review_mutation_failure::unavailable;
			expect(f.Host.submit(request(), f.grant()).has_value(), "a submission whose provider cannot be built is accepted");
			f.drain();
			const auto& refused = f.outcome();
			expect(refused.Publication == application::review_submission_publication::definitely_not_published && refused.Failure == application::review_mutation_failure::unavailable
					   && refused.Refused == core::review_submission_refusal{ .Check = core::review_submission_refusal_check::host, .Reason = reason::provider_unavailable },
				   "it is not published, refused by the host because the provider is unavailable");
			const auto logged = ending(f);
			expect(logged && logged->Ending == core::review_submission_ending::not_sent && logged->Stop == core::review_submission_stop::unavailable && logged->Cause == refused.Refused, "and the host logs that ending with its reason");
			// The same binding over a renewed connection: the next provider
			// is built by the new factory.
			auto renewed = std::make_shared<bool>(false);
			f.Host.renew([state = f.State, renewed]() -> std::expected<std::unique_ptr<application::review_submission_port>, application::review_mutation_failure> { *renewed = true; return std::make_unique<provider>(state); });
			expect(f.Host.submit(request(), f.grant()).has_value(), "the same request is accepted again under a new grant");
			f.drain();
			expect(*renewed && f.outcome().Publication == application::review_submission_publication::published && !f.outcome().Refused, "the renewed factory builds the provider that publishes it");
		}
		{
			// [[BPR-2265]]. A provider the factory cannot build is logged for
			// every operation, not only a submission.
			fixture f;
			f.State->FactoryFailure = application::review_mutation_failure::unavailable;
			expect(f.Host.discover().has_value(), "a discovery is accepted");
			f.drain();
			const auto logged = ending(f);
			expect(logged && logged->Run == core::review_submission_run::check && logged->Cause && logged->Cause->Reason == reason::provider_unavailable, "a discovery whose provider cannot be built is logged with its reason");
		}
		{
			fixture    f;
			auto       grant = f.grant();
			const auto sent  = f.Host.submit(request(), grant);
			expect(sent.has_value(), "a submission is accepted");
			grant->revoke();
			f.drain();
			expect(f.outcome().Refused && f.outcome().Refused->Reason == reason::grant_inactive && f.State->Created == 0U, "a grant no longer live is its own reason, before any provider");
		}
		{
			fixture    f;
			const auto sent = f.Host.submit(request(), f.grant());
			expect(sent.has_value(), "a submission is accepted");
			f.Host.cancel(*sent);
			f.drain();
			expect(f.outcome().Refused && f.outcome().Refused->Reason == reason::request_stopped && ending(f) && ending(f)->Stop == core::review_submission_stop::cancelled, "a stopped request is its own reason, and logged");
		}
	}
	/// [[BPR-2265]]. A factory reads the window's lease at each call: after a
	/// reread revokes and renews it, the next call takes the new one; with no
	/// active lease, or once the window is gone, it reads none.
	void test_publication_lease()
	{
		auto       window    = std::make_shared<application::publication_lease>();
		const auto reference = std::weak_ptr<const application::publication_lease>{ window };
		expect(!application::publication_lease::read(reference), "a window with no lease gives none");
		const auto first = std::make_shared<application::review_mutation_transport_lease>();
		window->hold(first);
		expect(application::publication_lease::read(reference) == first, "a factory reads the lease held now");
		first->revoke();
		expect(!application::publication_lease::read(reference), "a revoked lease is never read");
		const auto renewed = std::make_shared<application::review_mutation_transport_lease>();
		window->hold(renewed);
		expect(application::publication_lease::read(reference) == renewed, "after a reread renews it, the next call takes the new lease");
		const auto again = std::make_shared<application::review_mutation_transport_lease>();
		renewed->revoke();
		window->hold(again);
		expect(application::publication_lease::read(reference) == again, "and after a second reread, the newest");
		window.reset();
		expect(!application::publication_lease::read(reference), "a factory outliving its window reads no lease");
	}
	void test_insights_confirmed_publication_only()
	{
		fixture f;
		f.State->Answer = [](auto& aResult) { aResult.Publication=application::review_submission_publication::indeterminate; aResult.Receipt.reset(); };
		expect(f.Host.submit(request(), f.grant()).has_value(), "indeterminate fixture admitted");
		f.drain();
		expect(f.Insights->reviews().empty(), "indeterminate submission is never counted");
		f.State->Answer = { };
		expect(f.Host.reconcile(request()).has_value(), "recovery admitted");
		f.drain();
		auto events = f.Insights->reviews();
		expect(events.size() == 1 && events.front().Kind == core::insights_review_kind::submitted && events.front().Identity == "42" && events.front().Disposition == 0, "confirmed recovery counts the exact approved review identity");
		f.State->Answer = [](auto& aResult) { aResult.Duplicate = true; };
		expect(f.Host.reconcile(request()).has_value(), "duplicate recovery admitted");
		f.drain();
		expect(f.Insights->reviews().size() == 2 && f.Insights->reviews().back().Identity == events.front().Identity, "recovery retries retain the same durable dedup identity");
		f.State->Answer = [](auto& aResult) { aResult.Receipt->ActingAccount = core::github_account_id{ 999 }; };
		expect(f.Host.reconcile(request()).has_value(), "hostile fixture admitted");
		f.drain();
		expect(f.Insights->reviews().size() == 2, "invalid receipts cannot add statistics");
	}

	void test_staged_authority()
	{
		auto input                 = request();
		input.Proposal.Disposition = core::review_disposition::comment;
		input.Proposal.Body        = "Tour summary";
		auto fingerprint           = std::array<std::uint8_t, 32>{ };
		fingerprint.fill(1);
		application::staged_review_plan plan{ .Submission = input, .Owner = { core::bpr_profile_id{ 1 }, input.Proposal.Target.Host, core::host_authority_fingerprint{ fingerprint }, input.Proposal.ActingAccount, input.Proposal.Target.Repository, input.Proposal.Target.PullRequest }, .Generation = 1, .Stops = { { core::tour_stop_id{ 1 }, { .Commit = input.Proposal.Target.ExpectedHead, .Path = "a.cpp" }, "First", "Why", "https://github.com/fixture-owner/fixture-repo/blob/exact/a.cpp#L1" } } };
		expect(application::valid(plan), "valid bounded tour plan");
		fixture f;
		expect(!f.Host.publish_tour(plan, { }), "preview alone cannot publish");
		expect(!f.Host.publish_tour(plan, f.grant(input)), "summary authority is not tour authority");
		expect(!application::detail::review_submission_user_authority_issuer::issue(f.Session, f.Generation, plan), "test build cannot issue production tour authority");
		auto grant   = application::make_review_submission_testing_grant(f.Session, f.Generation, plan);
		auto changed = plan;
		changed.Generation++;
		expect(!f.Host.publish_tour(changed, grant), "changed draft generation cannot consume parent");
		expect(!f.Host.submit(input, grant), "tour grant cannot authorize ordinary submission");
		expect(f.Host.publish_tour(plan, grant).has_value() && f.State->Tours == 0, "Publish queues exact immutable plan without inline write");
		f.drain();
		expect(f.State->Tours == 1 && std::holds_alternative<application::staged_publication_result>(f.Projection.Terminals.back().Outcome), "exact tour reaches one decision-lane terminal");
		expect(!f.Host.publish_tour(plan, grant), "bounded parent cannot replay");
		auto expired = application::make_review_submission_testing_grant(f.Session, f.Generation, plan, std::chrono::steady_clock::now() - std::chrono::seconds{ 1 });
		expect(!f.Host.publish_tour(plan, expired), "expired parent refuses");
		auto revoked = application::make_review_submission_testing_grant(f.Session, f.Generation, plan);
		revoked->revoke();
		expect(!f.Host.publish_tour(plan, revoked), "revoked parent refuses");
		auto       stopped = application::make_review_submission_testing_grant(f.Session, f.Generation, plan);
		const auto queued  = f.Host.publish_tour(plan, stopped);
		expect(queued.has_value(), "fresh explicit Resume grants only new bounded work");
		f.Host.cancel(*queued);
		f.drain();
		expect(f.State->Tours == 1, "Stop revokes parent before any effect");
		const auto& cancelled = std::get<application::staged_publication_result>(f.Projection.Terminals.back().Outcome);
		expect(cancelled.Failure == application::review_mutation_failure::cancelled && cancelled.State == application::staged_publication_state::unavailable, "pre-effect tour cancellation keeps its typed reason");
		for (const auto failure : { application::review_mutation_failure::unavailable, application::review_mutation_failure::credential_unavailable, application::review_mutation_failure::unsupported }) {
			f.State->FactoryFailure = failure;
			auto fresh              = application::make_review_submission_testing_grant(f.Session, f.Generation, plan);
			expect(f.Host.publish_tour(plan, fresh).has_value(), "factory-failure attempt is admitted normally");
			f.drain();
			const auto& refused = std::get<application::staged_publication_result>(f.Projection.Terminals.back().Outcome);
			expect(refused.Failure == failure && !refused.Record && f.State->Tours == 1U, "factory reason reaches tour terminal before provider dispatch");
		}
		f.State->FactoryFailure.reset();
		// [[BPR-2680]]. Submitting or discarding the account's own unsent
		// review is its own granted, serialized operation with one terminal.
		using choice        = core::leftover_review_choice;
		using outcome       = core::leftover_review_outcome;
		const auto leftover = application::staged_leftover_review{ .Id = application::review_database_id{ 99U }, .WebUrl = "https://github.com/octo-org/review-repository/pull/17#pullrequestreview-99", .Holds = { .Comments = 2U } };
		expect(!f.Host.settle_leftover_review(plan, leftover, choice::discard, { }), "no grant, no deletion");
		expect(!f.Host.settle_leftover_review(plan, leftover, choice::discard, f.grant(input)), "a summary's authority does not discard a review");
		auto nameless = leftover;
		nameless.Id   = application::review_database_id{ };
		expect(!f.Host.settle_leftover_review(plan, nameless, choice::discard, application::make_review_submission_testing_grant(f.Session, f.Generation, plan)), "a review that is not identified is not touched");
		expect(!f.Host.settle_leftover_review(changed, leftover, choice::discard, application::make_review_submission_testing_grant(f.Session, f.Generation, plan)), "a grant for another plan does not discard");
		auto once = application::make_review_submission_testing_grant(f.Session, f.Generation, plan);
		expect(f.Host.settle_leftover_review(plan, leftover, choice::discard, once).has_value() && f.State->Settled == 0U, "Discard is queued, with nothing written inline");
		f.drain();
		const auto* discarded = std::get_if<application::staged_leftover_result>(&f.Projection.Terminals.back().Outcome);
		expect(f.State->Settled == 1U && discarded != nullptr && discarded->Choice == choice::discard && discarded->Outcome == outcome::discarded, "it reaches one terminal that says what was done");
		expect(!f.Host.settle_leftover_review(plan, leftover, choice::submit, once), "the grant is spent: the publication that follows needs its own");
		expect(f.Host.settle_leftover_review(plan, leftover, choice::submit, application::make_review_submission_testing_grant(f.Session, f.Generation, plan)).has_value(), "Submit is admitted the same way");
		f.drain();
		const auto* submitted = std::get_if<application::staged_leftover_result>(&f.Projection.Terminals.back().Outcome);
		expect(f.State->Settled == 2U && submitted != nullptr && submitted->Choice == choice::submit && submitted->Outcome == outcome::submitted, "and says it was submitted");
		const auto stoppedFirst = f.Host.settle_leftover_review(plan, leftover, choice::discard, application::make_review_submission_testing_grant(f.Session, f.Generation, plan));
		expect(stoppedFirst.has_value(), "a third choice is admitted");
		f.Host.cancel(*stoppedFirst);
		f.drain();
		const auto* unsent = std::get_if<application::staged_leftover_result>(&f.Projection.Terminals.back().Outcome);
		expect(f.State->Settled == 2U && unsent != nullptr && unsent->Outcome == outcome::stopped && unsent->Choice == choice::discard, "Stop before the effect deletes nothing and says so");
		f.State->MisanswerLeftover = true;
		expect(f.Host.settle_leftover_review(plan, leftover, choice::discard, application::make_review_submission_testing_grant(f.Session, f.Generation, plan)).has_value(), "a fourth choice is admitted");
		f.drain();
		const auto* wrong = std::get_if<application::staged_leftover_result>(&f.Projection.Terminals.back().Outcome);
		expect(wrong != nullptr && wrong->Choice == choice::discard && wrong->Outcome == outcome::unknown, "an answer about the other choice is not believed");
	}

	void test_exact_authority_and_async_delivery()
	{
		for (const auto disposition : { core::review_disposition::comment, core::review_disposition::approve, core::review_disposition::request_changes }) {
			fixture f;
			auto    value              = request();
			value.Proposal.Disposition = disposition;
			value.Proposal.Body        = disposition == core::review_disposition::approve ? "" : "Literal review summary";
			expect(!f.Host.submit(value, { }), "no authority refuses before effect");
			auto grant            = f.grant(value);
			auto changed          = value;
			changed.Proposal.Body = "Different summary";
			expect(!f.Host.submit(changed, grant), "summary mismatch cannot consume authority");
			changed                      = value;
			changed.Proposal.Disposition = disposition == core::review_disposition::approve ? core::review_disposition::comment : core::review_disposition::approve;
			expect(!f.Host.submit(changed, grant), "disposition mismatch cannot consume authority");
			const auto context = f.Host.submit(value, grant);
			expect(context && context->Session == f.Session && context->Generation == f.Generation && !f.Host.is_quiescent(), "accepted request has exact host context");
			expect(f.State->Created == 0U && f.Projection.Terminals.empty(), "acceptance performs no inline effects");
			expect(!f.Host.submit(value, grant) && !f.Host.discover(), "duplicate and concurrent gestures queue nothing");
			f.Effects.Queue.drain();
			expect(f.State->Submitted == 1U && f.State->Destroyed == 1U && f.Projection.Terminals.empty() && !f.Host.is_quiescent(), "effect and teardown precede serialized terminal");
			f.Decisions.drain();
			expect(f.Host.is_quiescent() && f.Projection.Terminals.size() == 1U && f.outcome().Request == value && f.outcome().Publication == application::review_submission_publication::published, "one exact result reaches decision lane");
			expect(!f.Host.submit(value, grant), "consumed authority cannot replay");
		}
		fixture f;
		auto    revoked = f.grant();
		revoked->revoke();
		expect(!f.Host.submit(request(), revoked), "revoked authority refuses");
		auto expired = application::make_review_submission_testing_grant(f.Session, f.Generation, request(), std::chrono::steady_clock::time_point::min());
		expect(!f.Host.submit(request(), expired), "expired authority refuses");
		auto otherSession    = application::make_review_submission_testing_grant(core::application_session_id{ 99U }, f.Generation, request());
		auto otherGeneration = application::make_review_submission_testing_grant(f.Session, core::request_generation{ 99U }, request());
		expect(!f.Host.submit(request(), otherSession) && !f.Host.submit(request(), otherGeneration), "session/generation cannot reuse grant");
		expect(!application::detail::review_submission_user_authority_issuer::issue(f.Session, f.Generation, request()), "test build refuses production user authority issuance");
	}
	void test_recovery_and_bad_results()
	{
		fixture f;
		f.State->Pending = { request() };
		expect(f.Host.discover().has_value(), "discovery accepted");
		f.drain();
		expect(std::get<application::review_submission_discovery>(f.Projection.Terminals.back().Outcome).value() == f.State->Pending, "discovery preserves original request/key");
		expect(f.Projection.Terminals.back().Unknown.empty(), "[[BPR-1541]] with no kept reason the discovery carries none");
		{
			// [[BPR-1541]]. A restored attempt brings the reason its record
			// kept; an invalid one, or one for a key not discovered, does not.
			fixture kept;
			kept.State->Pending = { request() };
			auto reason         = core::review_submission_unknown_diagnosis{ .Reason = core::review_submission_unknown_reason::comments_mismatch, .CommentsExpected = 3U, .CommentsFound = 3U, .CommentsMatched = 2U };
			kept.State->Kept.emplace(request().IdempotencyKey, reason);
			kept.State->Kept.emplace("another-key", reason);
			expect(kept.Host.discover().has_value(), "discovery with a kept reason accepted");
			kept.drain();
			const auto& terminal = kept.Projection.Terminals.back();
			expect(terminal.Unknown.size() == 1U && terminal.Unknown.at(request().IdempotencyKey) == reason, "the discovery carries the discovered attempt's kept reason only");
			reason.CommentsMatched = 9U;
			kept.State->Kept.clear();
			kept.State->Kept.emplace(request().IdempotencyKey, reason);
			expect(kept.Host.discover().has_value(), "a second discovery accepted");
			kept.drain();
			expect(kept.Projection.Terminals.back().Unknown.empty(), "an invalid kept reason is not carried");
		}
		expect(f.Host.reconcile(request()).has_value(), "read-only recovery requires no new publication grant");
		f.drain();
		expect(f.State->Submitted == 0U && f.State->Reconciled == 1U, "recovery never chooses submit effect");
		f.State->Pending.front().LiveBinding->ActingIdentity.NodeId = "another-actor";
		expect(f.Host.discover().has_value(), "invalid discovery still terminates");
		f.drain();
		expect(!std::get<application::review_submission_discovery>(f.Projection.Terminals.back().Outcome), "host rejects pending identity mismatch");
		for (const auto mode : { 0, 1, 2, 3 }) {
			fixture bad;
			bad.State->Answer = [mode](auto& aResult) {
				if (mode == 0) {
					aResult.Request.Proposal.Attempt = core::review_submission_attempt_id{ 99U };
					aResult.Request.Proposal.Body.assign(1024U * 1024U, '\xFF');
				}
				if (mode == 1) {
					aResult.Receipt.reset();
				}
				if (mode == 2) {
					aResult.Receipt->ActingAccount = core::github_account_id{ 99U };
				}
				if (mode == 3) {
					throw std::runtime_error{ "unknown outcome" };
				}
			};
			expect(bad.Host.submit(request(), bad.grant()).has_value(), "fault course accepted");
			bad.drain();
			expect(bad.Projection.Terminals.size() == 1U && bad.outcome().Request == request() && !bad.outcome().Receipt && bad.outcome().Publication == application::review_submission_publication::indeterminate, "bad or missing terminal stays correlated and indeterminate");
		}
	}
	/// [[BPR-1345]]. A held draft's submission is looked up by its key: the
	/// request admitted under it, none, or an unavailable read, each one
	/// typed terminal, read only. A request for another account is refused;
	/// a key that is no key queues nothing.
	void test_lookup_by_key()
	{
		fixture f;
		f.State->Admitted.emplace("fixture-review-key", std::optional{ request() });
		f.State->Admitted.emplace("unreadable", std::unexpected(application::review_mutation_failure::unavailable));
		auto foreign                               = request();
		foreign.IdempotencyKey                     = "foreign";
		foreign.LiveBinding->ActingIdentity.NodeId = "another-actor";
		f.State->Admitted.emplace("foreign", std::optional{ foreign });
		const auto look = [&f](std::string aKey) -> application::review_submission_lookup {
			expect(f.Host.lookup(aKey).has_value(), "a lookup is accepted");
			f.drain();
			return std::get<application::review_submission_lookup>(f.Projection.Terminals.back().Outcome);
		};
		const auto found = look("fixture-review-key");
		expect(found.Key == "fixture-review-key" && found.Request && *found.Request == request(), "the admitted request comes back exactly");
		const auto absent = look("never-admitted");
		expect(absent.Request && !*absent.Request, "a key nothing was admitted under answers none");
		expect(!look("unreadable").Request, "an unavailable read is its own answer");
		expect(!look("foreign").Request, "a request admitted for another account is refused");
		expect(f.State->Submitted == 0U && f.State->Reconciled == 0U && f.State->Lookups == 4U, "a lookup never submits or reconciles");
		expect(!f.Host.lookup("") && !f.Host.lookup(std::string(300U, 'k')) && !f.Host.lookup("two words"), "a key that is no key queues nothing");
	}
	void test_cancellation_shutdown_and_reentrancy()
	{
		for (const auto mode : { 0, 1, 2 }) {
			fixture f;
			if (mode == 2) {
				f.Effects.Throw = true;
			}
			const auto context = f.Host.submit(request(), f.grant());
			expect(context.has_value(), "cancellation/failure course accepted");
			if (mode == 0) {
				f.Host.cancel(*context);
			}
			if (mode == 1) {
				f.Host.shutdown();
			}
			f.drain();
			expect(f.Projection.Terminals.size() == 1U && f.Host.is_quiescent() && f.State->Submitted == 0U && f.outcome().Publication == application::review_submission_publication::definitely_not_published, "pre-effect stop/failure has one definite terminal");
		}
		fixture f;
		f.State->Answer = [&](auto&) { f.Host.shutdown(); };
		expect(f.Host.submit(request(), f.grant()).has_value(), "shutdown-during-effect accepted");
		f.drain();
		expect(f.outcome().Publication == application::review_submission_publication::published && f.Host.is_quiescent(), "shutdown cannot erase confirmed publication");
		fixture reentrant;
		bool    feedback              = false;
		reentrant.Projection.Feedback = [&] { if (!feedback) { feedback = true; expect(reentrant.Host.discover().has_value(), "projection may enqueue next typed operation"); } };
		expect(reentrant.Host.discover().has_value(), "reentrant course begins");
		reentrant.drain();
		reentrant.drain();
		expect(reentrant.Projection.Terminals.size() == 2U && reentrant.Host.is_quiescent(), "reentrant feedback remains exactly once");
	}
	/// [[BPR-1782]]. The tour's working panel names the captured plan's own
	/// stages, in order, and the published tour's address once it is published.
	void test_publication_stages_and_link()
	{
		using kind = application::staged_step_kind;
		auto plan  = application::staged_review_plan{ };
		plan.Stops = { { .Title = "First" }, { .Title = "Second" } };
		// [[BPR-1992]]. The steps are the writes, in the order they are made.
		expect(application::staged_publication_stages(plan) == std::vector<std::string>{ "Stops 1 and 2, in the pending review", "Links for stop 1", "Links for stop 2", "Submit the review as a comment" },
			   "native plan: the pending review with its stops, each stop's links, the submission");
		{
			auto record = application::staged_publication_record{ .Plan = plan };
			expect(application::staged_publication_confirmed(record) == 0U, "nothing confirmed before the review is created");
			record.Review = application::staged_review_entity{ };
			expect(application::staged_publication_confirmed(record) == 1U, "the created review confirms step 1");
			record.Comments.resize(2U);
			record.Patched = 1U;
			expect(application::staged_publication_confirmed(record) == 2U, "one patched stop confirms step 2, not step 3");
			record.Patched = 2U;
			expect(application::staged_publication_confirmed(record) == 3U, "both stops' links confirmed");
			record.Published = true;
			expect(application::staged_publication_confirmed(record) == 4U, "the submission confirms the last step");
		}
		auto mixed  = plan;
		mixed.Mixed = true;
		mixed.Stops.push_back({ .Title = "Third", .Representation = core::tour_representation::file_permalink });
		mixed.Stops[1].Representation = core::tour_representation::conversation_permalink;
		const auto steps              = application::staged_publication_steps(mixed);
		expect(steps.size() == 7U && steps[0].Kind == kind::review_create && steps[1].Kind == kind::stop_create && steps[1].Stop == 2U && steps[2].Stop == 3U && steps[2].Representation == core::tour_representation::file_permalink && steps[3].Kind == kind::stop_links && steps[3].Stop == 1U && steps[6].Kind == kind::review_submit,
			   "mixed plan: the review, each standalone comment in order, every stop's links in publication order, the submission");
		expect(application::staged_publication_stages(mixed)[0] == "Stop 1, in the pending review" && application::staged_publication_stages(mixed)[2] == "Stop 3, \xE2\x80\x9CThird\xE2\x80\x9D, as a file comment", "mixed plan: in the reader's words");
		{
			auto record     = application::staged_publication_record{ .Plan = mixed };
			record.Review   = application::staged_review_entity{ };
			record.Comments = { { }, { } };
			expect(application::staged_publication_confirmed(record) == 2U, "the review's own stop and one standalone comment");
		}
		expect(application::staged_stop_list(std::vector<std::size_t>{ 4U }) == "stop 4" && application::staged_stop_list(std::vector<std::size_t>{ 4U, 8U }) == "stops 4 and 8" && application::staged_stop_list(std::vector<std::size_t>{ 1U, 2U, 3U, 5U, 9U }) == "stops 1 to 3, 5 and 9", "stop numbers in words");
		refused_tours_say_why();
		plan.Compatibility = true;
		plan.Description   = application::staged_description_edit{ };
		// NOLINTNEXTLINE(bugprone-suspicious-missing-comma): the literal is split so its escape ends.
		expect(application::staged_publication_stages(plan) == std::vector<std::string>{ "Stop 1, \xE2\x80\x9C"
																						 "First\xE2\x80\x9D, as a conversation comment",
																						 "Stop 2, \xE2\x80\x9CSecond\xE2\x80\x9D, as a conversation comment", "The tour's index comment", "Links for stop 1", "Links for stop 2", "The description link" },
			   "compatibility plan: each stop, the index comment, the links, the description link");
		auto record  = application::staged_publication_record{ .Plan = plan };
		record.Index = application::staged_review_comment{ .WebUrl = "https://github.com/o/r/pull/1#issuecomment-7" };
		expect(application::staged_published_link(record).empty(), "no address before the record is published");
		record.Published = true;
		expect(application::staged_published_link(record) == "https://github.com/o/r/pull/1#issuecomment-7", "compatibility: the index comment's address");
		record.Index.reset();
		record.Review = application::staged_review_entity{ .WebUrl = "https://github.com/o/r/pull/1#pullrequestreview-5" };
		expect(application::staged_published_link(record) == "https://github.com/o/r/pull/1#pullrequestreview-5", "native: the review's address");
	}
	/// [[BPR-1786]]. The owner asked for the tour link at the top of the
	/// description, not the end; the description's own bytes follow it.
	void test_description_link_leads()
	{
		const auto link = std::string{ "https://github.com/o/r/pull/1#pullrequestreview-5" };
		auto       edit = application::staged_description_edit{ .Baseline = "Old", .Desired = "## Problem\n\nWhy\n" };
		expect(application::staged_description_body(edit, link) == "## Problem\n\nWhy\n", "no link when the plan adds none");
		edit.AppendIndexLink = true;
		expect(application::staged_description_body(edit, link) == "[Review tour](" + link + ")\n\n## Problem\n\nWhy\n", "the link leads the description");
		edit.Desired = "Template\r\n\r\n## Problem\r\n";
		expect(application::staged_description_body(edit, link) == "[Review tour](" + link + ")\r\n\r\nTemplate\r\n\r\n## Problem\r\n", "a CRLF description keeps CRLF");
	}
}
auto main() -> int
{
	test_abandon_before_start();
	static_assert(!std::is_convertible_v<bpr::application::review_mutation_execution_grant, bpr::application::review_submission_execution_grant>);
	static_assert(!std::is_default_constructible_v<bpr::application::review_submission_execution_authority>);
	test_exact_destination_observations();
	test_insights_confirmed_publication_only();
	test_pre_send_refusals();
	test_publication_lease();
	test_staged_authority();
	test_exact_authority_and_async_delivery();
	test_recovery_and_bad_results();
	test_lookup_by_key();
	test_cancellation_shutdown_and_reentrancy();
	test_publication_stages_and_link();
	test_description_link_leads();
	std::cout << "review-submission-application-host-tests:pass\n";
	return EXIT_SUCCESS;
}
