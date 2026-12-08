#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_LOCAL_FINDING_CARDS_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_LOCAL_FINDING_CARDS_HPP

#include "bpr/core/local_draft_self_review.hpp"

#include <QString>
#include <QWidget>

#include <cstddef>
#include <cstdint>
#include <expected>
#include <functional>
#include <set>
#include <string>
#include <vector>

class QLabel;
class QPushButton;
class QVBoxLayout;

/// \file
/// \brief RFC-BPR-0115 ([[BPR-2069]]). A local draft's reply that ended in
/// findings, as its whole-change conversation shows them: one card a
/// finding with its place, claim and what to change; Keep local, which
/// makes it a Local comment of the draft at its lines; and Fix, which starts
/// a change run on it. A reply with several offers Keep all local (N), with
/// Draft all's counting, skipping and single Undo. A local draft has no
/// pull request to comment on, so no card offers a draft comment
/// (RFC-BPR-0127 Q8; its AC10 amendment keeps Keep local off a pull
/// request's agent surfaces, which this is not). Only Fix starts a run, so
/// only Fix wears the agent accent. It decides nothing: the core plans Keep
/// all local, the composition keeps and fixes.
namespace bpr::qt {
	struct local_finding_cards_dispatch
	{
		/// The finding at this place among the reply's cards is a Local comment now.
		std::function<bool(std::uint32_t)> Kept;
		/// Keeps these findings; how many were made, or why not.
		std::function<std::expected<std::size_t, QString>(const std::vector<std::uint32_t>&)> Keep;
		/// Keep all local's Undo; how many were removed.
		std::function<std::size_t(const std::vector<std::uint32_t>&)> Unkeep;
		/// Fix on one finding.
		std::function<void(std::uint32_t)> Fix;
		/// Shows the finding's lines.
		std::function<void(std::uint32_t)> Reveal;
	};

	class local_finding_cards final : public QWidget
	{
	public:
		local_finding_cards(std::vector<core::local_finding> aFindings, local_finding_cards_dispatch aDispatch, QWidget* aParent = nullptr);

		/// \brief Reads each card's state again, and whether Fix may start now (and why not).
		void refresh(bool aFixAvailable, const QString& aFixWhy);

		[[nodiscard]] auto keep_all_button() const noexcept -> QPushButton* { return KeepAll; }
		[[nodiscard]] auto keep_all_state() const noexcept -> QLabel* { return KeepAllState; }
		[[nodiscard]] auto undo_button() const noexcept -> QPushButton* { return Undo; }
		[[nodiscard]] auto keep_button(std::size_t aCard) const -> QPushButton*;
		[[nodiscard]] auto fix_button(std::size_t aCard) const -> QPushButton*;
		[[nodiscard]] auto card_state(std::size_t aCard) const -> QLabel*;
		[[nodiscard]] auto card_count() const noexcept -> std::size_t { return Findings.size(); }

	private:
		struct card
		{
			QPushButton* Keep  = nullptr;
			QPushButton* Fix   = nullptr;
			QLabel*      State = nullptr;
		};
		[[nodiscard]] auto kept(std::uint32_t aCard) const -> bool;
		void               keep(const std::vector<std::uint32_t>& aCards, bool aAll);
		void               keep_all();
		void               undo();
		void               present();

		std::vector<core::local_finding> Findings;
		local_finding_cards_dispatch     Dispatch;
		std::vector<card>                Cards;
		/// Kept here, until the draft the composition reads says so too.
		std::set<std::uint32_t> Pending;
		/// The last Keep all local press's findings, for its Undo.
		std::vector<std::uint32_t> Batch;
		bool                       FixAvailable = false;
		QString                    FixWhy;
		QPushButton*               KeepAll      = nullptr;
		QLabel*                    KeepAllState = nullptr;
		QPushButton*               Undo         = nullptr;
		QWidget*                   KeepAllRow   = nullptr;
	};

	/// \brief The findings of a `bpr-findings` block's JSON, as the Agent
	/// tab's decoder reads them; none when it holds none.
	[[nodiscard]] auto decode_local_findings(const std::string& aPayload) -> std::vector<core::local_finding>;
}

#endif
