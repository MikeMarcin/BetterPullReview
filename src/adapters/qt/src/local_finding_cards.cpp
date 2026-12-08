#include "bpr/qt/local_finding_cards.hpp"

#include "bpr/application/agent_finding_card_host.hpp"
#include "bpr/core/agent_draft_all.hpp"
#include "bpr/core/agent_finding_card_memory.hpp"
#include "bpr/core/defect_workflow.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/quiet_push_button.hpp"

#include <QFrame>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>

#include <utility>

namespace bpr::qt {
	namespace {
		auto from(const std::string& aText) -> QString { return QString::fromStdString(aText); }

		auto words(const QString& aText, QWidget* const aParent, const QString& aName) -> QLabel*
		{
			auto* const label = new QLabel{ aText, aParent };
			label->setObjectName(aName);
			label->setTextFormat(Qt::PlainText);
			label->setWordWrap(true);
			label->setTextInteractionFlags(Qt::TextSelectableByMouse);
			return label;
		}

		auto quieter(QLabel* const aLabel) -> QLabel*
		{
			aLabel->setForegroundRole(QPalette::PlaceholderText);
			return aLabel;
		}

		/// "Major correctness" and where: the finding's place, as the card heads it.
		auto heading(const core::local_finding& aFinding) -> QString
		{
			auto kind = from(aFinding.Severity);
			if (!kind.isEmpty()) {
				kind[0] = kind[0].toUpper();
			}
			if (!aFinding.Category.empty()) {
				kind += (kind.isEmpty() ? QString{ } : QStringLiteral(" ")) + from(aFinding.Category);
			}
			auto place = from(aFinding.Path);
			if (aFinding.FirstLine != 0U) {
				place += QStringLiteral(":%1").arg(aFinding.FirstLine);
				if (aFinding.LastLine > aFinding.FirstLine) {
					place += QStringLiteral("-%1").arg(aFinding.LastLine);
				}
			}
			return kind.isEmpty() ? place : local_finding_cards::tr("%1, in %2").arg(kind, place);
		}
	}

	auto decode_local_findings(const std::string& aPayload) -> std::vector<core::local_finding>
	{
		auto       found    = std::vector<core::local_finding>{ };
		const auto restored = application::restore_agent_findings("```bpr-findings\n" + aPayload + "\n```", core::agent_finding_card_memory{ });
		if (!restored) {
			return found;
		}
		for (const auto& entry : restored->Cards) {
			const auto& finding = entry.Finding;
			found.push_back({ .Path      = finding.Path,
							  .FirstLine = finding.Lines.Begin + 1U,
							  .LastLine  = finding.Lines.End,
							  .Claim     = finding.Claim,
							  .Evidence  = finding.Evidence,
							  .Suggested = finding.SuggestedComment,
							  .Severity  = std::string{ core::name(finding.Severity) },
							  .Category  = std::string{ core::name(finding.Category) } });
		}
		return found;
	}

	local_finding_cards::local_finding_cards(std::vector<core::local_finding> aFindings, local_finding_cards_dispatch aDispatch, QWidget* const aParent)
		: QWidget{ aParent }
		, Findings{ std::move(aFindings) }
		, Dispatch{ std::move(aDispatch) }
	{
		setObjectName(QStringLiteral("localFindingCards"));
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(0, 4, 0, 0);
		column->setSpacing(6);
		// Keep all local (N) over the cards, what its last press did under it,
		// and that press's Undo beside the sentence it takes back. It starts no
		// run, so it wears no agent accent.
		KeepAllRow             = new QWidget{ this };
		auto* const keepColumn = new QVBoxLayout{ KeepAllRow };
		keepColumn->setContentsMargins(0, 0, 0, 0);
		keepColumn->setSpacing(4);
		auto* const keepLine = new QHBoxLayout{ };
		KeepAll              = new quiet_push_button{ KeepAllRow };
		KeepAll->setObjectName(QStringLiteral("localFindingKeepAll"));
		KeepAll->setToolTip(tr("Keep each finding below as a local comment at its lines. Only on this computer; nothing runs."));
		keepLine->addWidget(KeepAll);
		keepLine->addStretch(1);
		keepColumn->addLayout(keepLine);
		auto* const said = new QHBoxLayout{ };
		KeepAllState     = quieter(words({ }, KeepAllRow, QStringLiteral("localFindingKeepAllState")));
		KeepAllState->hide();
		said->addWidget(KeepAllState, 1);
		Undo = new quiet_push_button{ tr("Undo"), KeepAllRow };
		Undo->setObjectName(QStringLiteral("localFindingKeepAllUndo"));
		Undo->setFlat(true);
		Undo->setToolTip(tr("Remove the local comments this kept."));
		Undo->hide();
		said->addWidget(Undo, 0, Qt::AlignTop);
		keepColumn->addLayout(said);
		column->addWidget(KeepAllRow);
		connect(KeepAll, &QPushButton::clicked, this, [this] { keep_all(); });
		connect(Undo, &QPushButton::clicked, this, [this] { undo(); });

		for (std::size_t index = 0U; index < Findings.size(); ++index) {
			const auto& finding = Findings[index];
			const auto  ordinal = static_cast<std::uint32_t>(index);
			auto* const frame   = new QFrame{ this };
			frame->setObjectName(QStringLiteral("localFindingCard"));
			frame->setFrameShape(QFrame::StyledPanel);
			frame->setAutoFillBackground(true);
			frame->setBackgroundRole(QPalette::Base);
			auto* const body = new QVBoxLayout{ frame };
			body->setContentsMargins(10, 8, 10, 8);
			body->setSpacing(4);
			auto* const place = new quiet_push_button{ heading(finding), frame };
			place->setObjectName(QStringLiteral("localFindingPlace"));
			place->setFlat(true);
			place->set_word_wrap(true);
			place->setToolTip(tr("Show these lines"));
			connect(place, &QPushButton::clicked, this, [this, ordinal] {
				if (Dispatch.Reveal) {
					Dispatch.Reveal(ordinal);
				}
			});
			body->addWidget(place, 0, Qt::AlignLeft);
			auto* const claim = words(from(finding.Claim), frame, QStringLiteral("localFindingClaim"));
			auto        heavy = claim->font();
			heavy.setWeight(QFont::DemiBold);
			claim->setFont(heavy);
			body->addWidget(claim);
			if (finding.Suggested && !finding.Suggested->empty()) {
				body->addWidget(words(from(*finding.Suggested), frame, QStringLiteral("localFindingChange")));
			}
			auto* const actions = new QHBoxLayout{ };
			actions->setSpacing(6);
			auto entry = card{ };
			entry.Keep = new quiet_push_button{ tr("Keep local"), frame };
			entry.Keep->setObjectName(QStringLiteral("localFindingKeep"));
			entry.Keep->setToolTip(tr("Keep this finding as a local comment at its lines. Only on this computer; nothing runs."));
			entry.Fix = new quiet_push_button{ tr("Fix"), frame };
			entry.Fix->setObjectName(QStringLiteral("localFindingFix"));
			entry.State = quieter(words({ }, frame, QStringLiteral("localFindingState")));
			entry.State->hide();
			actions->addWidget(entry.Keep);
			actions->addWidget(entry.Fix);
			actions->addStretch(1);
			body->addLayout(actions);
			body->addWidget(entry.State);
			connect(entry.Keep, &QPushButton::clicked, this, [this, ordinal] { keep({ ordinal }, false); });
			connect(entry.Fix, &QPushButton::clicked, this, [this, ordinal] {
				if (Dispatch.Fix && FixAvailable) {
					Dispatch.Fix(ordinal);
				}
			});
			Cards.push_back(entry);
			column->addWidget(frame);
		}
		present();
	}

	auto local_finding_cards::keep_button(const std::size_t aCard) const -> QPushButton* { return aCard < Cards.size() ? Cards[aCard].Keep : nullptr; }
	auto local_finding_cards::fix_button(const std::size_t aCard) const -> QPushButton* { return aCard < Cards.size() ? Cards[aCard].Fix : nullptr; }
	auto local_finding_cards::card_state(const std::size_t aCard) const -> QLabel* { return aCard < Cards.size() ? Cards[aCard].State : nullptr; }

	auto local_finding_cards::kept(const std::uint32_t aCard) const -> bool
	{
		return Pending.contains(aCard) || (Dispatch.Kept && Dispatch.Kept(aCard));
	}

	void local_finding_cards::refresh(const bool aFixAvailable, const QString& aFixWhy)
	{
		FixAvailable = aFixAvailable;
		FixWhy       = aFixWhy;
		// The draft now says what was kept here.
		std::erase_if(Pending, [this](const std::uint32_t aCard) { return Dispatch.Kept && Dispatch.Kept(aCard); });
		present();
	}

	void local_finding_cards::present()
	{
		auto candidates = std::vector<core::draft_all_candidate>{ };
		for (std::size_t index = 0U; index < Cards.size(); ++index) {
			const auto  isKept = kept(static_cast<std::uint32_t>(index));
			const auto& entry  = Cards[index];
			candidates.push_back(core::keep_all_candidate(isKept, false));
			entry.Keep->setVisible(!isKept);
			entry.Keep->setEnabled(Dispatch.Keep != nullptr);
			entry.State->setText(isKept ? tr("Kept as a local comment.") : QString{ });
			entry.State->setVisible(isKept);
			entry.Fix->setVisible(Dispatch.Fix != nullptr);
			entry.Fix->setEnabled(FixAvailable);
			entry.Fix->setToolTip(FixAvailable ? tr("The agent changes files in this draft's worktree to fix this. You keep or revert each file it changed.") : FixWhy);
			wear_agent_accent(*entry.Fix, palette());
		}
		const auto offered = core::draft_all_offer(candidates);
		const auto several = core::draft_all_suggestions(candidates) >= core::minimum_draft_all_suggestions;
		KeepAll->setText(tr("Keep all local (%1)").arg(offered));
		KeepAll->setVisible(offered > 0U);
		KeepAll->setEnabled(offered > 0U && Dispatch.Keep != nullptr);
		KeepAllRow->setVisible(several && (offered > 0U || !KeepAllState->isHidden()));
	}

	void local_finding_cards::keep(const std::vector<std::uint32_t>& aCards, const bool aAll)
	{
		if (!Dispatch.Keep || aCards.empty()) {
			return;
		}
		const auto made = Dispatch.Keep(aCards);
		if (!made) {
			if (aAll) {
				KeepAllState->setText(made.error());
				KeepAllState->show();
			} else {
				Cards[aCards.front()].State->setText(made.error());
				Cards[aCards.front()].State->show();
			}
			return;
		}
		Pending.insert(aCards.begin(), aCards.end());
		present();
	}

	void local_finding_cards::keep_all()
	{
		auto candidates = std::vector<core::draft_all_candidate>{ };
		for (std::size_t index = 0U; index < Cards.size(); ++index) {
			candidates.push_back(core::keep_all_candidate(kept(static_cast<std::uint32_t>(index)), false));
		}
		const auto plan    = core::plan_draft_all(candidates);
		auto       outcome = core::start_draft_all(plan);
		auto       chosen  = std::vector<std::uint32_t>{ };
		for (const auto position : plan.Draft) {
			chosen.push_back(static_cast<std::uint32_t>(position));
		}
		if (chosen.empty() || !Dispatch.Keep) {
			return;
		}
		const auto made = Dispatch.Keep(chosen);
		if (!made) {
			KeepAllState->setText(made.error());
			KeepAllState->show();
			Undo->hide();
			present();
			return;
		}
		for (std::size_t index = 0U; index < chosen.size(); ++index) {
			outcome = core::settle_draft_all(outcome, index < *made ? core::draft_all_result::drafted : core::draft_all_result::refused);
		}
		Pending.insert(chosen.begin(), chosen.end());
		Batch = std::move(chosen);
		KeepAllState->setText(from(core::keep_all_local_words(outcome)));
		KeepAllState->show();
		Undo->setVisible(*made != 0U && Dispatch.Unkeep != nullptr);
		present();
	}

	void local_finding_cards::undo()
	{
		if (Batch.empty() || !Dispatch.Unkeep) {
			return;
		}
		const auto removed = Dispatch.Unkeep(Batch);
		for (const auto card : Batch) {
			Pending.erase(card);
		}
		Batch.clear();
		Undo->hide();
		KeepAllState->setText(from(core::unkeep_local_words(removed)));
		KeepAllState->show();
		present();
	}
}
