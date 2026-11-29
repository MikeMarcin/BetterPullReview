#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_UPDATE_LIFETIME_REFUSAL_DIALOG_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_UPDATE_LIFETIME_REFUSAL_DIALOG_HPP

#include "bpr/core/release_update.hpp"

#include <QDialog>
#include <QString>

class QLabel;
class QPushButton;

/// \file
/// \brief [[BPR-2043]]. What a start the installation's update lifetime
/// refused says. Presentation only: core decides the refusal, the desktop
/// names the folder it concerns. Nothing in a profile opened, so the dialog
/// offers no reset, only Quit.
namespace bpr::qt {
	/// \brief The words a refused update-lifetime start shows.
	struct update_lifetime_refusal_wording
	{
		QString Title;
		/// What happened.
		QString Problem;
		/// What the person can do about it.
		QString Remedy;
		/// Why resetting the profile would not help.
		QString Profile;
	};
	[[nodiscard]] auto update_lifetime_refusal_words(core::release_update_lifetime_start aRefusal) -> update_lifetime_refusal_wording;

	class update_lifetime_refusal_dialog final : public QDialog
	{
	public:
		/// \param aFolder The update control folder the refusal concerns, or empty.
		update_lifetime_refusal_dialog(core::release_update_lifetime_start aRefusal, const QString& aFolder, QWidget* aParent = nullptr);
		[[nodiscard]] auto quit_button() const noexcept -> QPushButton*;
		[[nodiscard]] auto folder_label() const noexcept -> QLabel*;

	private:
		QPushButton* Quit   = nullptr;
		QLabel*      Folder = nullptr;
	};
}

#endif
