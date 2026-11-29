#include "bpr/qt/update_lifetime_refusal_dialog.hpp"

#include <QApplication>
#include <QLabel>
#include <QPalette>
#include <QPushButton>
#include <QVBoxLayout>

namespace bpr::qt {
	auto update_lifetime_refusal_words(const core::release_update_lifetime_start aRefusal) -> update_lifetime_refusal_wording
	{
		using start = core::release_update_lifetime_start;
		auto words  = update_lifetime_refusal_wording{ };
		words.Title = QStringLiteral("BetterPullReview couldn’t start");
		// Plain and actionable: what happened, and what the person can do
		// about it. Nothing in the profile opened, so it is not the problem.
		words.Profile = QStringLiteral("Your profile wasn’t opened or changed, so resetting it won’t help.");
		switch (aRefusal) {
		case start::busy:
			words.Problem = QStringLiteral("Another copy of BetterPullReview, or an update being installed, is using this app’s update folder.");
			words.Remedy  = QStringLiteral("Quit the other copy or wait for the update to finish, then open BetterPullReview again.");
			break;
		case start::read_only:
			words.Problem = QStringLiteral("BetterPullReview was just updated, but it can’t write to its update folder to finish the update.");
			words.Remedy  = QStringLiteral("Make the folder writable for your account, then open BetterPullReview again.");
			break;
		case start::interrupted:
			words.Problem = QStringLiteral("An update to this app didn’t finish, so this copy can’t start until the installation is recovered.");
			words.Remedy  = QStringLiteral("Quit every copy of BetterPullReview, then follow “If an installation is interrupted” in the Application updates guide.");
			break;
		case start::invalid_instruction:
			words.Problem = QStringLiteral("BetterPullReview was started with an update instruction it can’t use.");
			words.Remedy  = QStringLiteral("Open BetterPullReview again from Finder or the Dock.");
			break;
		case start::proceed:
		case start::unrecorded:
			words.Problem = QStringLiteral("BetterPullReview couldn’t record this start in its update folder.");
			words.Remedy  = QStringLiteral("Check that the disk isn’t full and that the folder is writable for your account, then open BetterPullReview again.");
			break;
		}
		return words;
	}

	update_lifetime_refusal_dialog::update_lifetime_refusal_dialog(const core::release_update_lifetime_start aRefusal, const QString& aFolder, QWidget* const aParent)
		: QDialog{ aParent }
	{
		setObjectName(QStringLiteral("updateLifetimeRefusalDialog"));
		const auto words = update_lifetime_refusal_words(aRefusal);
		setWindowTitle(words.Title);
		setAccessibleName(words.Title);
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(22, 22, 22, 16);
		column->setSpacing(8);
		auto* const icon = new QLabel{ this };
		icon->setObjectName(QStringLiteral("updateLifetimeRefusalIcon"));
		icon->setPixmap(QApplication::windowIcon().pixmap(64, 64));
		icon->setAlignment(Qt::AlignHCenter);
		column->addWidget(icon);
		auto* const heading = new QLabel{ words.Title, this };
		heading->setObjectName(QStringLiteral("updateLifetimeRefusalTitle"));
		auto bold = heading->font();
		bold.setBold(true);
		heading->setFont(bold);
		heading->setAlignment(Qt::AlignHCenter);
		heading->setWordWrap(true);
		column->addWidget(heading);
		for (const auto& line : { words.Problem, words.Remedy, words.Profile }) {
			auto* const text = new QLabel{ line, this };
			text->setObjectName(QStringLiteral("updateLifetimeRefusalText"));
			text->setWordWrap(true);
			text->setAlignment(Qt::AlignHCenter);
			column->addWidget(text);
		}
		column->addSpacing(6);
		Quit = new QPushButton{ QStringLiteral("Quit"), this };
		Quit->setObjectName(QStringLiteral("updateLifetimeRefusalQuit"));
		Quit->setDefault(true);
		Quit->setMinimumHeight(28);
		column->addWidget(Quit);
		if (!aFolder.isEmpty()) {
			Folder = new QLabel{ QStringLiteral("Update folder: %1").arg(aFolder), this };
			Folder->setObjectName(QStringLiteral("updateLifetimeRefusalFolder"));
			Folder->setWordWrap(true);
			Folder->setTextInteractionFlags(Qt::TextSelectableByMouse);
			Folder->setForegroundRole(QPalette::PlaceholderText);
			column->addSpacing(6);
			column->addWidget(Folder);
		}
		setMinimumWidth(420);
		setMaximumWidth(460);
		connect(Quit, &QPushButton::clicked, this, &QDialog::reject);
	}

	auto update_lifetime_refusal_dialog::quit_button() const noexcept -> QPushButton* { return Quit; }
	auto update_lifetime_refusal_dialog::folder_label() const noexcept -> QLabel* { return Folder; }
}
