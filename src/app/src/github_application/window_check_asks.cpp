/// \file
/// \brief RFC-BPR-0119 ([[BPR-2080]]). Ask why a check failed, in the window:
/// the Overview's Ask why it failed attaching the check to the Agent tab's
/// next questions, the chip following the result set as the pull request
/// moves, Why did a check fail? on the pull request asking about every failed
/// check of the head, and the material a check question carries up front.
///
/// \details Everything sent is what the review already read: the check's
/// name, producer, conclusion, the provider's summary, its details address
/// and the commit. Nothing here downloads a log, names a credential, reruns
/// a job or writes to GitHub; whether the agent reads the log is a matter
/// of its own access.

#include "github_application/window_composition.hpp"

#include "bpr/application/pull_request_overview.hpp"
#include "bpr/core/check_failure.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"

#include <QScopeGuard>

#include <algorithm>
#include <string>
#include <vector>

namespace bpr::app {
#if defined(BPR_AGENT_INTEGRATIONS)
	namespace {
		/// The chip's words: the check, how it ended and the commit it ran
		/// on, and, once the head has moved, that it has.
		[[nodiscard]] auto check_chip_text(const core::check_failure_input& aCheck, const core::check_chip_state aState) -> QString
		{
			auto name = QString::fromStdString(aCheck.Name);
			if (!aCheck.Producer.empty() && aCheck.Producer != aCheck.Name) {
				name = QStringLiteral("%1 (%2)").arg(name, QString::fromStdString(aCheck.Producer));
			}
			const auto commit = QString::fromStdString(aCheck.Commit.substr(0U, 7U));
			auto       text   = commit.isEmpty() ? QStringLiteral("Check %1: %2").arg(name, QString::fromStdString(aCheck.Conclusion))
												 : QStringLiteral("Check %1: %2 on %3").arg(name, QString::fromStdString(aCheck.Conclusion), commit);
			if (aState == core::check_chip_state::head_moved) {
				text += QStringLiteral("\nThe pull request's head has moved past this commit.");
			}
			return text;
		}

		/// Whether the check is still in the result set the window holds: the
		/// same result, or a result of the same check on a later head.
		[[nodiscard]] auto listed(const application::github_pull_request_snapshot& aSnapshot, const std::string& aIdentity, const core::check_failure_input& aCheck) -> bool
		{
			return std::ranges::any_of(aSnapshot.Checks, [&aIdentity, &aCheck](const application::github_check_record& aRecord) {
				return "check:" + std::string{ aRecord.Check.value() } == aIdentity || (aRecord.Name == aCheck.Name && aRecord.Producer == aCheck.Producer);
			});
		}
	} // namespace

	void github_application::implementation::bind_check_asks()
	{
		if (Window == nullptr || Window->overview_page() == nullptr) {
			return;
		}
		const auto questions = [this](const std::string& aIdentity) {
			auto prompts = std::vector<qt::pull_request_overview_page::check_prompt>{ };
			if (!Closing && Window && Window->agent_tab()) {
				auto view  = Window->agent_tab()->prompt_view();
				view.Place = core::prompt_place::agent_tab;
				view.Thread.reset();
				view.TakesReplies.reset();
				view.Check        = aIdentity;
				const auto offers = chat_prompts(std::move(view));
				for (const auto& offer : offers.Chips) {
					if (offer.Subject == core::prompt_subject::check) {
						prompts.push_back({ offer.Id, offer.Label });
					}
				}
			}
			return prompts;
		};
		Window->overview_page()->set_check_ask_dispatch(questions, [this](const std::string& aIdentity, const std::string& aPrompt) { ask_agent_about_check(aIdentity, aPrompt); });
	}

	/// AC01. Attach the check, then press the chosen prompt through the
	/// normal macro path, including its draft and readiness protections.
	void github_application::implementation::ask_agent_about_check(const std::string& aIdentity, const std::string& aPrompt)
	{
		if (Closing || Window == nullptr || WindowRead == nullptr || !WindowRead->accepted_snapshot()) {
			return;
		}
		const auto& snapshot = *WindowRead->accepted_snapshot();
		const auto  failed   = application::failed_checks(snapshot);
		const auto  found    = std::ranges::find(failed, aIdentity, &application::failed_check::Identity);
		if (found == failed.end()) {
			return;
		}
		AskedConversation.reset();
		AskedCheck = asked_check{ .Identity = aIdentity, .PullRequest = snapshot.PullRequest.Number.value(), .Input = found->Input };
		Window->agent_tab()->set_conversation_chip(qt::agent_conversation_chip{
			.Key    = aIdentity,
			.Text   = check_chip_text(found->Input, core::check_chip_state::current),
			.Detail = QStringLiteral("The agent gets this check's name, producer, conclusion, the provider's summary as quoted text, its details address and the commit. "
									 "BetterPullReview downloads no log and passes no credential; nothing is rerun or written to GitHub."),
			.Check  = true,
		});
		Window->open_agent_question();
		if (!aPrompt.empty() && AskedCheck && AskedCheck->Identity == aIdentity) {
			auto* const tab     = Window->agent_tab();
			const auto  offers  = chat_prompts(tab->prompt_view());
			const auto  current = std::ranges::find(offers.Chips, aPrompt, &core::prompt_offer::Id);
			if (current != offers.Chips.end() && current->Subject == core::prompt_subject::check) {
				static_cast<void>(tab->send_decided_prompt(*current));
			}
		}
	}

	/// AC05. The chip as the pull request moves: it says when the head has
	/// moved past the check's commit, and a check gone from the result set
	/// removes it.
	void github_application::implementation::present_asked_check()
	{
		if (!AskedCheck || Closing || Window == nullptr || WindowRead == nullptr) {
			return;
		}
		const auto& snapshot = WindowRead->accepted_snapshot();
		if (!snapshot || snapshot->PullRequest.Number.value() != AskedCheck->PullRequest) {
			dismiss_asked_conversation();
			return;
		}
		const auto state = core::decide_check_chip(AskedCheck->Input.Commit, snapshot->PullRequest.HeadOid.value(), listed(*snapshot, AskedCheck->Identity, AskedCheck->Input));
		if (state == core::check_chip_state::gone) {
			dismiss_asked_conversation();
			return;
		}
		Window->agent_tab()->set_conversation_chip(qt::agent_conversation_chip{
			.Key    = AskedCheck->Identity,
			.Text   = check_chip_text(AskedCheck->Input, state),
			.Detail = QStringLiteral("The agent gets this check's name, producer, conclusion, the provider's summary as quoted text, its details address and the commit. "
									 "BetterPullReview downloads no log and passes no credential; nothing is rerun or written to GitHub."),
			.Check  = true,
		});
	}

	/// RFC-BPR-0128's amendment. Why did a check fail? on the pull request:
	/// every failed check of the head, in the Overview's order.
	void github_application::implementation::ask_why_checks_failed(const std::string& aLabel)
	{
		if (Closing || Window == nullptr || Window->agent_tab() == nullptr) {
			return;
		}
		const auto refuse = [this, &aLabel](const QString& aWhy) {
			Window->open_agent_question();
			Window->agent_panel()->refuse(QStringLiteral("%1: %2 Nothing was sent.").arg(QString::fromStdString(aLabel), aWhy).toStdString());
		};
		const auto& snapshot = WindowRead != nullptr ? WindowRead->accepted_snapshot() : std::nullopt;
		if (!snapshot) {
			refuse(QStringLiteral("the pull request has not been read yet."));
			return;
		}
		auto inputs = std::vector<core::check_failure_input>{ };
		for (auto& check : application::failed_checks(*snapshot)) {
			inputs.push_back(std::move(check.Input));
		}
		if (inputs.empty()) {
			refuse(QStringLiteral("no check on the head has failed."));
			return;
		}
		auto material = core::bound_check_failures(std::move(inputs), std::string{ snapshot->PullRequest.HeadOid.value() });
		if (!material) {
			refuse(QStringLiteral("these checks can't be sent."));
			return;
		}
		dismiss_asked_conversation();
		Window->open_agent_question();
		// Carried by the turn this send starts, and by no other.
		CheckAskMaterial   = std::move(material);
		const auto sent    = qScopeGuard([this] { CheckAskMaterial.reset(); });
		const auto refused = Window->agent_tab()->ask_check_failure(QString::fromStdString(aLabel));
		static_cast<void>(refused);
	}

	/// AC02. A check question's material: the pull request's failed checks
	/// read at its release, or the chip's check as it was read at the press.
	auto github_application::implementation::compose_check(application::agent_context_observation& aObservation) -> bool
	{
		const auto& snapshot = WindowRead != nullptr ? WindowRead->accepted_snapshot() : std::nullopt;
		if (CheckAskMaterial) {
			aObservation.CheckFailure = *CheckAskMaterial;
		} else if (AskedCheck && snapshot) {
			aObservation.CheckFailure = core::bound_check_failures({ AskedCheck->Input }, std::string{ snapshot->PullRequest.HeadOid.value() });
		}
		if (!aObservation.CheckFailure) {
			Window->agent_panel()->refuse("Why the check failed: the check asked about is no longer in this pull request. Nothing was sent.");
			return false;
		}
	#if defined(BPR_BUILD_TESTING)
		LastCheckFailure = aObservation.CheckFailure;
	#endif
		// One call: its context is the request, with no earlier conversation.
		if (aObservation.Brief) {
			aObservation.Brief->Conversation.clear();
			aObservation.Brief->ConversationOmitted = 0U;
		}
		return true;
	}
#endif
} // namespace bpr::app
