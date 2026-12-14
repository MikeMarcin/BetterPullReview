#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_LOCAL_CHANGE_CARD_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_LOCAL_CHANGE_CARD_HPP

#include "bpr/application/local_draft_change_host.hpp"

#include <QFrame>

#include <functional>
#include <string>

class QLabel;
class QPaintEvent;
class QPushButton;
class QScrollArea;
class QVBoxLayout;

/// \file
/// \brief RFC-BPR-0115 ([[BPR-2068]]). A local draft's change run, as its
/// whole-change conversation shows it: while it runs, what was asked; once
/// it ends, the agent's own account as its claim, each file that differs
/// from the state recorded before the run with Keep and Revert, a refused
/// Revert's reason, and anything else that moved, by name. It presents the
/// host's projection and says what was pressed; it decides nothing. Keep and
/// Revert start no run, so neither wears the agent accent.
namespace bpr::qt {
	struct local_change_card_dispatch
	{
		std::function<void(const std::string&)> Keep;
		std::function<void(const std::string&)> Revert;
		std::function<void(const std::string&)> Show;
		/// RFC-BPR-0123 ([[BPR-2109]]). Stop the run, where an owner offers it.
		std::function<void()> Stop;
	};

	class local_change_card final : public QFrame
	{
	public:
		explicit local_change_card(QWidget* aParent = nullptr);
		void set_dispatch(local_change_card_dispatch aDispatch);
		/// \brief RFC-BPR-0123 ([[BPR-2109]]). Under each file, the words the
		/// owner gives for it: the items the agent attributes it to, as its
		/// claim, or that it is attributed to none. Empty words show nothing.
		void set_attribution(std::function<QString(const std::string&)> aWords);
		/// \brief Shows the run's state; hidden while there is no run or change to show.
		void present(const application::local_change_projection& aProjection);

		[[nodiscard]] auto title() const noexcept -> QLabel* { return Title; }
		/// \brief [[BPR-2607]]. Whether the rows scroll inside a bounded
		/// height of their own, as in a chat whose composer must stay where
		/// it is. A page that scrolls as a whole turns it off: the card is
		/// then as tall as its rows and holds no scroll of its own.
		void set_bounded(bool aBounded);
		/// \brief RFC-BPR-0145 ([[BPR-2572]]). A file not reverted counts as
		/// kept: no file needs a press, so a file neither kept nor reverted
		/// reads Kept and offers Revert alone.
		void set_kept_unless_reverted(bool aKept);
		/// \brief The Keep or Revert button of one file's row, or null.
		[[nodiscard]] auto button(const std::string& aPath, bool aKeep) const -> QPushButton*;

	protected:
		void paintEvent(QPaintEvent* aEvent) override;

	private:
		void                                       rebuild(const application::local_change_projection& aProjection);
		local_change_card_dispatch                 Dispatch;
		std::function<QString(const std::string&)> Attribution;
		QLabel*                                    Title              = nullptr;
		QVBoxLayout*                               Rows               = nullptr;
		QWidget*                                   Body               = nullptr;
		QScrollArea*                               Scroll             = nullptr;
		bool                                       KeptUnlessReverted = false;
	};
}

#endif
