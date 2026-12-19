#ifndef BPR_SRC_ADAPTERS_QT_SRC_KEPT_SCROLL_PLACE_HPP
#define BPR_SRC_ADAPTERS_QT_SRC_KEPT_SCROLL_PLACE_HPP

/// \file
/// \brief Where a user is in a scrolled list of cards, kept while the list
/// is rebuilt and laid out again.
///
/// \details RFC-BPR-0136, [[BPR-2683]]. A list that rebuilds its cards for a
/// new presentation loses nothing a scroll bar's number can keep: a card
/// above the one in use may come back taller or shorter, and the rebuilt
/// cards are laid out over several turns of the event loop, during which the
/// bar's range can shrink and take the number with it. So the place kept is a
/// card's: the card of a stable key stays where it stood in the viewport.
/// It is put back whenever the list is laid out again or the bar's range
/// changes, and let go as soon as the list is scrolled by anything else (the
/// user, a step of Find, a control brought into view).

#include <QEvent>
#include <QObject>
#include <QPoint>
#include <QScrollArea>
#include <QScrollBar>
#include <QString>
#include <QWidget>

#include <algorithm>
#include <functional>
#include <utility>

namespace bpr::qt::detail {
	class kept_scroll_place final : public QObject
	{
	public:
		/// The card of a key as the list holds it now; null for none.
		using finder = std::function<QWidget*(const QString&)>;

		/// \param aScroll The scroll area; it owns this.
		/// \param aList The widget whose layout holds the cards.
		kept_scroll_place(QScrollArea& aScroll, QWidget& aList, finder aFind)
			: QObject{ &aScroll }
			, Scroll{ aScroll }
			, Find{ std::move(aFind) }
		{
			aList.installEventFilter(this);
			auto* const bar = aScroll.verticalScrollBar();
			connect(bar, &QScrollBar::rangeChanged, this, [this] { place(); });
			connect(bar, &QScrollBar::valueChanged, this, [this, bar](const int aValue) {
				// A range that shrank bounds the value: that is no one's move,
				// and the place comes back when the range does.
				const auto bounded = aValue == bar->maximum() && Last > aValue;
				if (!Placing && !bounded) {
					Key.clear();
				}
				if (!bounded) {
					Last = aValue;
				}
			});
		}

		/// \brief Keeps the card of `aKey` where it stands now.
		/// \details A place already kept for the same key stays as it was
		/// taken: the list may not be laid out again yet, so where the card
		/// stands now may not be where the user saw it.
		void hold(const QString& aKey)
		{
			if (!Key.isEmpty() && Key == aKey) {
				return;
			}
			Key.clear();
			auto* const card = Find ? Find(aKey) : nullptr;
			if (card == nullptr || !card->isVisible() || !Scroll.isVisible()) {
				return;
			}
			Key  = aKey;
			At   = card->mapTo(Scroll.viewport(), QPoint{ 0, 0 }).y();
			Last = Scroll.verticalScrollBar()->value();
		}

		void drop() { Key.clear(); }

		/// \brief The key whose card is kept; empty for none.
		[[nodiscard]] auto key() const noexcept -> const QString& { return Key; }

	protected:
		auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override
		{
			// Once the list has made the layout it was asked for.
			if (aEvent->type() == QEvent::LayoutRequest && !Key.isEmpty() && !Queued) {
				Queued = true;
				QMetaObject::invokeMethod(
					this,
					[this] {
						Queued = false;
						place();
					},
					Qt::QueuedConnection);
			}
			return QObject::eventFilter(aWatched, aEvent);
		}

	private:
		void place()
		{
			if (Key.isEmpty() || Scroll.widget() == nullptr) {
				return;
			}
			// A rebuilt card not shown yet has no place: it is put back when
			// the list is laid out with it.
			auto* const card = Find ? Find(Key) : nullptr;
			if (card == nullptr || !card->isVisible()) {
				return;
			}
			auto* const bar = Scroll.verticalScrollBar();
			Placing         = true;
			bar->setValue(std::clamp(card->mapTo(Scroll.widget(), QPoint{ 0, 0 }).y() - At, bar->minimum(), bar->maximum()));
			Placing = false;
		}

		QScrollArea& Scroll;
		finder       Find;
		QString      Key;
		int          At      = 0;
		int          Last    = 0;
		bool         Placing = false;
		bool         Queued  = false;
	};
} // namespace bpr::qt::detail

#endif // BPR_SRC_ADAPTERS_QT_SRC_KEPT_SCROLL_PLACE_HPP
