#include "bpr/application/agent_chat_session_host.hpp"

#include <algorithm>
#include <limits>
#include <utility>

namespace bpr::application {
	namespace {
		/// \brief Whether the supplied value is one of the two core declares.
		///
		/// \details `agent_continuation` is a closed pair and there is no third,
		/// so a choice outside it arrived from a cast rather than from a
		/// reviewer. Checked here because a continuation reaching this host from
		/// a widget is a number until something says otherwise.
		[[nodiscard]] constexpr auto declared(
			const core::agent_continuation aChoice) noexcept -> bool
		{
			return aChoice == core::agent_continuation::start_new_session
				|| aChoice
				== core::agent_continuation::continue_against_old_revision;
		}
	} // namespace

	auto name(const agent_chat_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case agent_chat_refusal::none:
			return "none";
		case agent_chat_refusal::no_session:
			return "no_session";
		case agent_chat_refusal::other_session:
			return "other_session";
		case agent_chat_refusal::session_stale:
			return "session_stale";
		case agent_chat_refusal::action_refused:
			return "action_refused";
		case agent_chat_refusal::scope_refused:
			return "scope_refused";
		case agent_chat_refusal::private_context_refused:
			return "private_context_refused";
		case agent_chat_refusal::empty_message:
			return "empty_message";
		case agent_chat_refusal::unknown_continuation:
			return "unknown_continuation";
		case agent_chat_refusal::binding_mismatch:
			return "binding_mismatch";
		case agent_chat_refusal::launch_refused:
			return "launch_refused";
		}
		return { };
	}

	agent_chat_session_host::agent_chat_session_host(
		std::vector<core::agent_profile>     aProfiles,
		std::vector<core::agent_host_policy> aPolicies,
		const core::agent_profile_id         aDefaultProfile,
		turn_dispatcher                      aDispatcher,
		private_prose_supplier               aProse,
		agent_chat_projection_port&          aProjection)
		: agent_chat_session_host{ std::move(aProfiles), fixed_agent_host_policies(std::move(aPolicies)), aDefaultProfile, std::move(aDispatcher), std::move(aProse), aProjection }
	{
	}

	agent_chat_session_host::agent_chat_session_host(
		std::vector<core::agent_profile>                aProfiles,
		std::shared_ptr<const agent_host_policy_source> aPolicies,
		const core::agent_profile_id                    aDefaultProfile,
		turn_dispatcher                                 aDispatcher,
		private_prose_supplier                          aProse,
		agent_chat_projection_port&                     aProjection)
		: Profiles{ std::move(aProfiles) }
		, Policies{ aPolicies ? std::move(aPolicies) : fixed_agent_host_policies({ }) }
		, DefaultProfile{ aDefaultProfile }
		, Dispatcher{ std::move(aDispatcher) }
		, Prose{ std::move(aProse) }
		, Projection{ aProjection }
	{
	}

	auto agent_chat_session_host::initial_chat_state() noexcept
		-> core::agent_chat_state
	{
		return core::agent_chat_state{
			.Scope = core::agent_chat_scope{
				.Kind = core::agent_chat_scope_kind::pull_request,
			},
		};
	}

	auto agent_chat_session_host::profile_for(
		const core::agent_profile_id aProfile) const
		-> std::optional<core::agent_profile>
	{
		const auto found = std::ranges::find(
			Profiles, aProfile, &core::agent_profile::Id);
		if (found == Profiles.end()) {
			return std::nullopt;
		}
		return *found;
	}

	auto agent_chat_session_host::refuse(
		const core::agent_session_id   aSession,
		const agent_chat_refusal       aRefusal,
		const core::agent_send_refusal aSend) -> agent_chat_outcome
	{
		return present(agent_chat_outcome{
			.Session = aSession,
			.Refusal = aRefusal,
			.Send    = aSend,
		});
	}

	auto agent_chat_session_host::present(agent_chat_outcome aOutcome)
		-> agent_chat_outcome
	{
		if (aOutcome.Refusal != agent_chat_refusal::none) {
			++Statistics.Refusals;
		}
		++Statistics.PresentedOutcomes;
		Projection.present(aOutcome);
		return aOutcome;
	}

	void agent_chat_session_host::present_state()
	{
		const auto shown = projection();
		if (!shown.has_value()) {
			Projection.clear();
			return;
		}
		++Statistics.Presentations;
		Projection.present(*shown);
	}

	void agent_chat_session_host::observe(
		const core::agent_revision_binding& aObserved)
	{
		// Recording the revision under review is all an observation may become
		// here. There is no branch below this that retargets a session, and no
		// argument to it that could: a session whose binding stopped matching
		// becomes stale, which is what it is.
		if (Observed.has_value() && *Observed != aObserved) {
			// A continuation answered the revision it was chosen against. The
			// revision moved again, so it is asked again.
			Chosen.reset();
		}
		Observed = aObserved;
		if (!Session.has_value()) {
			Session = core::agent_session{
				.Id      = core::agent_session_id{ 1U },
				.Profile = DefaultProfile,
				.Binding = aObserved,
			};
			OptIn = core::agent_private_context_optin{ .Session = Session->Id };
			++Statistics.SessionsStarted;
		}
		present_state();
	}

	void agent_chat_session_host::admitted(const core::agent_session& aSession, const bool aKeepContext)
	{
		if (!core::valid_agent_session(aSession)) {
			return;
		}
		// The launch path allocates agent session identities, and the findings
		// it delivers are keyed to the one it allocated. A chat that kept its
		// own identity here would count somebody else's delivery as its reply,
		// or its own as nobody's.
		const auto adopted = !Session.has_value() || Session->Id != aSession.Id;
		Session            = aSession;
		if (OptIn.Session != aSession.Id) {
			// An opt-in made for the previous conversation admits nothing into
			// this one, which is the whole reason the core keys it by session.
			OptIn = core::agent_private_context_optin{ .Session = aSession.Id, .Notes = aKeepContext && OptIn.Notes, .Drafts = aKeepContext && OptIn.Drafts };
		}
		if (adopted) {
			Replies.clear();
			++Statistics.SessionsAdopted;
		}
		present_state();
	}

	void agent_chat_session_host::choose_agent(const core::agent_profile_id aProfile)
	{
		if (!Session.has_value() || !Observed.has_value() || Session->Profile == aProfile) {
			return;
		}
		// The chosen agent's own conversation, at the revision under review.
		// The identity is kept: the launch path allocates the next one when
		// the turn is admitted, and `admitted` adopts it then.
		Session = core::agent_session{
			.Id      = Session->Id,
			.Profile = aProfile,
			.Binding = *Observed,
		};
		Chosen.reset();
		Replies.clear();
		AwaitingReply = false;
		Chat          = initial_chat_state();
		OptIn         = core::agent_private_context_optin{ .Session = Session->Id };
		++Statistics.SessionsStarted;
		present_state();
	}

	void agent_chat_session_host::reset_conversation()
	{
		if (!Session || !Observed) {
			return;
		}
		Session->Binding = *Observed;
		Replies.clear();
		Chosen.reset();
		AwaitingReply = false;
		present_state();
	}

	auto agent_chat_session_host::decide_reload(const std::string_view aSelected, const bool aChosenAnew) const -> core::conversation_reload
	{
		// A choice stands while the revision it answered is still the one
		// observed; `observe` clears it when that moves.
		const auto continued = Chosen == core::agent_continuation::continue_against_old_revision && Session && Observed && Session->Binding != *Observed;
		return core::decide_conversation_reload({
			.Continued             = continued,
			.ContinuedConversation = ContinuedConversation,
			.Selected              = std::string{ aSelected },
			.ChosenAnew            = aChosenAnew,
		});
	}

	auto agent_chat_session_host::keeps_continuation(const std::string_view aSelected) const -> bool
	{
		return decide_reload(aSelected, false) == core::conversation_reload::keep_continuation;
	}

	auto agent_chat_session_host::awaits_continuation() const -> bool
	{
		return Session && Observed && !Chosen && core::offer_agent_continuations(*Session, *Observed).Required;
	}

	auto agent_chat_session_host::reload_conversation(const std::string_view aSelected, const bool aChosenAnew) -> core::conversation_reload
	{
		const auto reload = decide_reload(aSelected, aChosenAnew);
		if (reload == core::conversation_reload::start_at_observed) {
			reset_conversation();
		}
		return reload;
	}

	void agent_chat_session_host::clear()
	{
		Replies.clear();
		Session.reset();
		Observed.reset();
		Selection.reset();
		Chosen.reset();
		Chat          = initial_chat_state();
		OptIn         = core::agent_private_context_optin{ };
		AwaitingReply = false;
		Projection.clear();
	}

	void agent_chat_session_host::deliver(
		const agent_finding_delivery& aDelivery)
	{
		// The delivery is `deliver_agent_findings`' own product and there is no
		// other way to obtain one, so a reply counted here has already passed
		// the finding bounds. Nothing in this function decodes, validates, or
		// re-anchors anything.
		if (!Session.has_value() || aDelivery.Session != Session->Id || aDelivery.Binding != Session->Binding) {
			return;
		}
		++Statistics.Replies;
		AwaitingReply = false;
		// The existing reply protocol carries validated findings, not a second
		// free-form transcript. Present each delivery's claims as one reply;
		// never copy its private context or protocol metadata into the prose.
		auto body = std::string{ };
		for (const auto& finding : aDelivery.Findings) {
			if (finding.Finding.Claim.empty()) {
				continue;
			}
			if (!body.empty()) {
				body += "\n\n";
			}
			body += finding.Finding.Claim;
		}
		if (!body.empty() && NextReply != std::numeric_limits<std::uint64_t>::max()) {
			if (Replies.size() == maximum_visible_chat_replies) {
				Replies.erase(Replies.begin());
			}
			Replies.push_back({ NextReply++, std::move(body) });
		}
		present_state();
	}

	void agent_chat_session_host::observe_selection(
		const std::optional<core::agent_selection>& aSelection)
	{
		Selection = aSelection;
	}

	auto agent_chat_session_host::send(const agent_chat_send& aSend)
		-> agent_chat_outcome
	{
		++Statistics.Intents;
		if (!Session.has_value() || !Observed.has_value()) {
			return refuse(aSend.Session, agent_chat_refusal::no_session, core::agent_send_refusal::no_review);
		}
		if (aSend.Session != Session->Id) {
			return refuse(aSend.Session, agent_chat_refusal::other_session, core::agent_send_refusal::no_review);
		}
		if (aSend.Text.empty()) {
			return refuse(aSend.Session, agent_chat_refusal::empty_message, core::agent_send_refusal::empty_message);
		}

		// 1. Whether a session that stopped matching may still be talked to.
		//    The offer is the core's, carried whole, and `Required` is what
		//    says the reviewer has to answer before the chat goes on.
		const auto offer = core::offer_agent_continuations(*Session, *Observed);
		if (offer.Required && !Chosen.has_value()) {
			auto outcome = agent_chat_outcome{
				.Session   = aSend.Session,
				.Refusal   = agent_chat_refusal::session_stale,
				.Staleness = offer.Status.Staleness,
				.Send      = core::agent_send_refusal::session_stale,
			};
			return present(std::move(outcome));
		}

		// 2. Whether the core permits this action, for this profile, on this
		//    host, in this session, with what the reviewer is pointing at. An
		//    unknown profile is handed to the core as the invalid value it is,
		//    so the refusal is still the core's rather than one written here.
		//    [[BPR-2002]]: a question whose subject is not its lines is
		//    decided without them, so a selection is never required of it.
		const auto profile    = profile_for(Session->Profile);
		const auto aboutLines = !aSend.Question || aSend.Question->Subject == core::agent_question_subject::lines;
		const auto verdict    = core::decide_agent_action(
			profile.has_value() ? *profile : core::agent_profile{ },
			Policies->policy_for(Session->Binding.Host),
			aboutLines ? Selection : std::nullopt,
			*Session,
			aSend.Action);
		if (!verdict.Permitted) {
			auto outcome = agent_chat_outcome{
				.Session = aSend.Session,
				.Refusal = agent_chat_refusal::action_refused,
				.Action  = verdict.Refusal,
				.Send    = core::agent_send_refusal_of(verdict),
			};
			return present(std::move(outcome));
		}

		// 3. The scope one further turn happens at. With no widening intent
		//    this is the identity on scope, which is the point: sending is not
		//    an argument that can widen what a chat is about.
		const auto turn = core::next_agent_chat_turn(Chat, std::nullopt);
		if (turn.Refusal != core::agent_scope_refusal::none) {
			auto outcome = agent_chat_outcome{
				.Session = aSend.Session,
				.Refusal = agent_chat_refusal::scope_refused,
				.Scope   = turn.Refusal,
				.Send    = core::agent_send_refusal::scope_invalid,
			};
			return present(std::move(outcome));
		}

		// 4. The private prose this exact session opted into. An opt-in
		//    belonging to another session admits none of it, and a turn that
		//    quietly dropped the draft the reviewer chose to send would ask a
		//    question they did not ask.
		const auto prose    = Prose ? Prose() : agent_chat_private_prose{ };
		const auto admitted = core::admit_private_context(
			*Session, OptIn, prose.Notes, prose.Drafts);
		const auto asked = (OptIn.Notes && !prose.Notes.empty())
			|| (OptIn.Drafts && !prose.Drafts.empty());
		if (asked && admitted.Notes.empty() && admitted.Drafts.empty()) {
			return refuse(
				aSend.Session, agent_chat_refusal::private_context_refused, core::agent_send_refusal::private_context_refused);
		}

		auto request = agent_chat_turn_request{
			.Session        = *Session,
			.EntryPoint     = verdict.EntryPoint,
			.Scope          = turn.State.Scope,
			.PrivateContext = OptIn,
			.IncludeNotes   = !admitted.Notes.empty(),
			.IncludeDraft   = !admitted.Drafts.empty(),
			.Message        = aSend.Text,
			.Question       = aSend.Question,
			.SkillText      = aSend.SkillText,
		};
		if (!Dispatcher || !Dispatcher(request)) {
			return refuse(aSend.Session, agent_chat_refusal::launch_refused, core::agent_send_refusal::launch_refused);
		}
		++Statistics.Turns;
		AwaitingReply = true;
		Chat          = turn.State;
		auto outcome  = agent_chat_outcome{
			.Session = aSend.Session,
			.Refusal = agent_chat_refusal::none,
			.Turn    = std::move(request),
		};
		return present(std::move(outcome));
	}

	auto agent_chat_session_host::widen(const agent_chat_widening& aWidening)
		-> agent_chat_outcome
	{
		++Statistics.Intents;
		if (!Session.has_value() || !Observed.has_value()) {
			return refuse(aWidening.Session, agent_chat_refusal::no_session);
		}
		if (aWidening.Session != Session->Id) {
			return refuse(aWidening.Session, agent_chat_refusal::other_session);
		}
		const auto turn = core::next_agent_chat_turn(Chat, aWidening.Widening);
		if (turn.Refusal != core::agent_scope_refusal::none) {
			auto outcome = agent_chat_outcome{
				.Session = aWidening.Session,
				.Refusal = agent_chat_refusal::scope_refused,
				.Scope   = turn.Refusal,
			};
			return present(std::move(outcome));
		}
		Chat = turn.State;
		++Statistics.Widenings;
		present_state();
		return present(agent_chat_outcome{
			.Session = aWidening.Session,
			.Refusal = agent_chat_refusal::none,
		});
	}

	auto agent_chat_session_host::set_private_context(
		const core::agent_private_context_optin& aOptIn) -> agent_chat_outcome
	{
		++Statistics.Intents;
		if (!Session.has_value() || !Observed.has_value()) {
			return refuse(aOptIn.Session, agent_chat_refusal::no_session);
		}
		// Recorded as the reviewer gave it, including an opt-in naming another
		// session. Silently correcting it here would hide the mistake until a
		// turn carried prose nobody agreed to; the core refuses it on the next
		// send instead, and the reviewer is told which session it was for.
		OptIn = aOptIn;
		present_state();
		return present(agent_chat_outcome{
			.Session = aOptIn.Session,
			.Refusal = agent_chat_refusal::none,
		});
	}

	auto agent_chat_session_host::choose(
		const agent_chat_continuation_choice& aChoice) -> agent_chat_outcome
	{
		++Statistics.Intents;
		if (!Session.has_value() || !Observed.has_value()) {
			return refuse(aChoice.Session, agent_chat_refusal::no_session);
		}
		if (aChoice.Session != Session->Id) {
			return refuse(aChoice.Session, agent_chat_refusal::other_session);
		}
		if (!declared(aChoice.Choice)) {
			return refuse(
				aChoice.Session, agent_chat_refusal::unknown_continuation);
		}
		const auto offer = core::offer_agent_continuations(*Session, *Observed);
		if (
			std::ranges::find(offer.Choices, aChoice.Choice)
			== offer.Choices.end()) {
			return refuse(
				aChoice.Session, agent_chat_refusal::unknown_continuation);
		}
		if (aChoice.OfferedBinding != offer.ContinueAgainst) {
			return refuse(aChoice.Session, agent_chat_refusal::binding_mismatch);
		}
		++Statistics.Continuations;
		Chosen                = aChoice.Choice;
		ContinuedConversation = aChoice.Conversation;
		auto outcome          = agent_chat_outcome{
			.Session   = aChoice.Session,
			.Refusal   = agent_chat_refusal::none,
			.Staleness = offer.Status.Staleness,
		};
		if (aChoice.Choice == core::agent_continuation::start_new_session) {
			// Exactly one session, bound to what the reviewer is looking at
			// now. The identity is provisional until the launch path admits
			// the one a turn runs under; what is not provisional is that the
			// old session keeps the binding it was asked about.
			const auto started = core::agent_session{
				.Id      = core::agent_session_id{ Session->Id.value() + 1U },
				.Profile = Session->Profile,
				.Binding = *Observed,
			};
			Replies.clear();
			Session = started;
			OptIn   = core::agent_private_context_optin{ .Session = started.Id };
			Chat    = core::agent_chat_state{ .Scope = Chat.Scope };
			++Statistics.SessionsStarted;
			outcome.Started = started;
		}
		present_state();
		return present(std::move(outcome));
	}

	auto agent_chat_session_host::session() const noexcept
		-> const std::optional<core::agent_session>&
	{
		return Session;
	}

	auto agent_chat_session_host::observed() const noexcept
		-> const std::optional<core::agent_revision_binding>&
	{
		return Observed;
	}

	auto agent_chat_session_host::projection() const
		-> std::optional<agent_chat_projection>
	{
		if (!Session.has_value() || !Observed.has_value()) {
			return std::nullopt;
		}
		auto offer = core::offer_agent_continuations(*Session, *Observed);
		if (Chosen.has_value()) {
			// The one field this host answers, and only because the reviewer
			// already did. `Status` is untouched, so a session that stopped
			// matching still says `head_moved` for as long as it has.
			offer.Required = false;
		}
		return agent_chat_projection{
			.Session        = *Session,
			.Continuations  = std::move(offer),
			.Chat           = Chat,
			.PrivateContext = OptIn,
			.EntryPoint     = core::agent_entry_point::ask_about_selection,
			.Replies        = Replies,
		};
	}

	auto agent_chat_session_host::statistics() const noexcept
		-> agent_chat_session_statistics
	{
		return Statistics;
	}
} // namespace bpr::application
