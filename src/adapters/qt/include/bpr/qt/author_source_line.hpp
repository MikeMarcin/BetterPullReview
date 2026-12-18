#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_AUTHOR_SOURCE_LINE_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_AUTHOR_SOURCE_LINE_HPP

#include "bpr/core/author_source.hpp"

#include <QString>
#include <QWidget>

#include <functional>

class QEvent;
class QLabel;
class QPaintEvent;
class QPushButton;

namespace bpr::qt {
	/// \brief [[BPR-2674]]. One line over Author's diff saying what it compares.
	///
	/// \details The owner, 2026-12-18: "I am currently looking at the diff of a
	/// file and it doesn't match what's on GitHub. It matches an earlier commit
	/// and refreshing doesn't seem to update what I'm seeing in the app."
	/// Nothing on the diff said which commit it showed. This line does, in
	/// `core::author_source_words_of`'s sentences: both sides by commit, then
	/// where the capture and GitHub's head stand. It is quiet while they agree.
	/// Where they do not, the second sentence takes the amber the status bar
	/// counts unpushed commits in, and the one action that mends it stands at
	/// the line's end: Refresh, or Fetch and Update.
	///
	/// The words wrap where the column is narrow, so nothing is cut and
	/// nothing pans. Every colour is the palette's but that amber; the font is
	/// the window's. The core decides everything it says.
	class author_source_line final : public QWidget
	{
	public:
		explicit author_source_line(QWidget* aParent = nullptr);

		/// \brief Shows `aSource`. Equal to what is shown: nothing is redrawn.
		void present(const core::author_source& aSource);
		/// \brief What a press of the offered action does.
		void set_gestures(std::function<void()> aRefresh, std::function<void()> aFetchAndUpdate);

		[[nodiscard]] auto source() const noexcept -> const core::author_source& { return Source; }
		/// \brief Both sentences as they are read, without markup.
		[[nodiscard]] auto text() const -> QString;
		[[nodiscard]] auto words() const noexcept -> QLabel* { return Words; }
		[[nodiscard]] auto offer_button() const noexcept -> QPushButton* { return Offer; }

	protected:
		void changeEvent(QEvent* aEvent) override;
		void paintEvent(QPaintEvent* aEvent) override;

	private:
		void restyle();

		core::author_source   Source;
		QLabel*               Words = nullptr;
		QPushButton*          Offer = nullptr;
		std::function<void()> Refresh;
		std::function<void()> FetchAndUpdate;
	};
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_AUTHOR_SOURCE_LINE_HPP
