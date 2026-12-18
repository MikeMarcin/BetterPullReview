#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_AUTHOR_SOURCE_NOTICE_VIEW_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_AUTHOR_SOURCE_NOTICE_VIEW_HPP

#include "bpr/core/author_source.hpp"

#include <QString>
#include <QWidget>

#include <functional>

class QEvent;
class QLabel;
class QPaintEvent;
class QPushButton;

namespace bpr::qt {
	/// \brief [[BPR-2677]]. The one notice over Author's diff, shown only when
	/// the diff is not current.
	///
	/// \details [[BPR-2674]] stood a line over every diff that named both
	/// sides by commit and where GitHub's head was. The owner accepted what it
	/// flagged (a diff behind its branch, GitHub ahead) and rejected the line:
	/// "This is garbage ux". So a diff that is current wears nothing. When
	/// `core::decide_author_source` names a notice, this is one row between
	/// the document tabs and the code: the warning mark, the core's headline
	/// in bold with its second line under it in the secondary ink, and the
	/// one action that mends it as a push button at the row's end, the
	/// window's default while it stands. [[BPR-2682]]: the owner chose card
	/// C's words exactly, so the second line names the commits short.
	///
	/// It is a row of its own and not a part of the tab strip: the strip is
	/// 28 pixels high, which cuts a push button, and at the window's default
	/// size a file's tab leaves no room for a sentence beside it. It is not
	/// a card either: one row keeps the code where it was but for that row.
	///
	/// The ground and the mark are the Placement warning's (`agent_card`'s
	/// warning amber) laid flat across the column, so it reads as the app's
	/// own caution. Both lines wrap where the column is narrow. Every colour
	/// is the palette's but that amber; the font is the window's, the
	/// headline its bold. The core decides everything it says.
	class author_source_notice_view final : public QWidget
	{
	public:
		explicit author_source_notice_view(QWidget* aParent = nullptr);

		/// \brief Shows `aSource`'s notice, or nothing when it has none. Equal
		/// to what is shown: nothing is redrawn.
		void present(const core::author_source& aSource);
		/// \brief What a press of the offered action does.
		void set_gestures(std::function<void()> aRefresh, std::function<void()> aFetchAndUpdate);

		[[nodiscard]] auto source() const noexcept -> const core::author_source& { return Source; }
		/// \brief The headline as it is read; empty when nothing is shown.
		[[nodiscard]] auto text() const -> QString;
		/// \brief The second line under the headline, which names the commits.
		[[nodiscard]] auto line() const -> QString;
		[[nodiscard]] auto mark() const noexcept -> QLabel* { return Mark; }
		/// \brief The bold headline and the secondary line under it.
		[[nodiscard]] auto words() const noexcept -> QLabel* { return Words; }
		[[nodiscard]] auto line_label() const noexcept -> QLabel* { return Line; }
		[[nodiscard]] auto offer_button() const noexcept -> QPushButton* { return Offer; }

	protected:
		void changeEvent(QEvent* aEvent) override;
		void paintEvent(QPaintEvent* aEvent) override;

	private:
		void restyle();

		core::author_source   Source;
		QLabel*               Mark  = nullptr;
		QLabel*               Words = nullptr;
		QLabel*               Line  = nullptr;
		QPushButton*          Offer = nullptr;
		QString               Announced;
		bool                  Styling = false;
		std::function<void()> Refresh;
		std::function<void()> FetchAndUpdate;
	};
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_AUTHOR_SOURCE_NOTICE_VIEW_HPP
