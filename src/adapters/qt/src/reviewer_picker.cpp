#include "bpr/qt/reviewer_picker.hpp"

#include "bpr/core/review_role.hpp"
#include "bpr/core/reviewer_team.hpp"

#include "bpr/qt/identity_avatar.hpp"

#include <QAccessible>
#include <QEvent>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPainter>
#include <QPersistentModelIndex>
#include <QPushButton>
#include <QScreen>
#include <QStyledItemDelegate>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace bpr::qt {
	namespace {
		constexpr auto login_role    = Qt::UserRole;
		constexpr auto name_role     = Qt::UserRole + 1;
		constexpr auto standing_role = Qt::UserRole + 2;
		constexpr auto heading_role  = Qt::UserRole + 3;
		/// [[BPR-1809]]. The row's request is open and can be withdrawn.
		constexpr auto     removable_role = Qt::UserRole + 4;
		[[nodiscard]] auto text(const std::string& aText) -> QString
		{
			return QString::fromStdString(aText);
		}

		/// \brief One person as the People roster draws one: the shared
		/// avatar, the login, the profile name in the quiet ink, and a short
		/// word at the right. A heading is a small bold line.
		class reviewer_row_delegate final : public QStyledItemDelegate
		{
		public:
			using QStyledItemDelegate::QStyledItemDelegate;

			void paint(QPainter* aPainter, const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const override
			{
				auto option = aOption;
				initStyleOption(&option, aIndex);
				const auto& colours = option.palette;
				aPainter->save();
				aPainter->setRenderHint(QPainter::Antialiasing, true);
				if (aIndex.data(heading_role).toBool()) {
					auto font = option.font;
					font.setWeight(QFont::DemiBold);
					font.setPointSizeF(font.pointSizeF() * 0.92);
					aPainter->setFont(font);
					aPainter->setPen(colours.color(QPalette::Active, QPalette::PlaceholderText));
					aPainter->drawText(option.rect.adjusted(8, 0, -8, 0), Qt::AlignLeft | Qt::AlignBottom, option.text);
					aPainter->restore();
					return;
				}
				const auto selected = (option.state & QStyle::State_Selected) != 0;
				if (selected) {
					aPainter->fillRect(option.rect, colours.color(QPalette::Active, QPalette::Highlight));
				} else if ((option.state & QStyle::State_MouseOver) != 0) {
					aPainter->fillRect(option.rect, colours.color(QPalette::Active, QPalette::AlternateBase));
				}
				const auto login  = aIndex.data(login_role).toString();
				const auto name   = aIndex.data(name_role).toString();
				const auto word   = aIndex.data(standing_role).toString();
				const auto ink    = colours.color(QPalette::Active, selected ? QPalette::HighlightedText : QPalette::Text);
				const auto faint  = selected ? ink : colours.color(QPalette::Active, QPalette::PlaceholderText);
				const auto centre = QPointF{ option.rect.left() + 18.0, option.rect.center().y() + 0.5 };
				paint_identity_avatar(*aPainter, QRectF{ centre.x() - 10.0, centre.y() - 10.0, 20.0, 20.0 }, identity_avatar_face{ .Identity = login, .InitialsFrom = login.section(QLatin1Char{ '/' }, -1), .Shape = login.contains(QLatin1Char{ '/' }) ? identity_avatar_shape::group : identity_avatar_shape::person },
									  identity_avatar_grounds_of(colours), option.font);
				const auto metrics   = QFontMetrics{ option.font };
				const auto wordWidth = word.isEmpty() ? 0 : metrics.horizontalAdvance(word) + 12;
				auto       area      = option.rect.adjusted(36, 0, -8 - wordWidth, 0);
				aPainter->setFont(option.font);
				aPainter->setPen(ink);
				const auto loginText = metrics.elidedText(login, Qt::ElideRight, area.width());
				aPainter->drawText(area, Qt::AlignLeft | Qt::AlignVCenter, loginText);
				const auto used = metrics.horizontalAdvance(loginText) + 8;
				if (!name.isEmpty() && used < area.width()) {
					aPainter->setPen(faint);
					aPainter->drawText(area.adjusted(used, 0, 0, 0), Qt::AlignLeft | Qt::AlignVCenter, metrics.elidedText(name, Qt::ElideRight, area.width() - used));
				}
				if (!word.isEmpty()) {
					aPainter->setPen(faint);
					aPainter->drawText(option.rect.adjusted(0, 0, -8, 0), Qt::AlignRight | Qt::AlignVCenter, word);
				}
				aPainter->restore();
			}

			[[nodiscard]] auto sizeHint(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const -> QSize override
			{
				const auto line = QFontMetrics{ aOption.font }.height();
				return { 240, aIndex.data(heading_role).toBool() ? line + 8 : std::max(30, line + 12) };
			}
		};

		[[nodiscard]] auto standing_word(const core::reviewer_row& aRow, const bool aPending) -> QString
		{
			if (aPending) {
				return QStringLiteral("Asking…");
			}
			switch (aRow.Standing) {
			case core::reviewer_standing::requested: return QStringLiteral("Requested");
			case core::reviewer_standing::reviewed:  return QStringLiteral("Reviewed");
			case core::reviewer_standing::available: break;
			}
			return { };
		}

		[[nodiscard]] auto standing_words(const core::reviewer_row& aRow, const bool aPending) -> QString
		{
			if (aPending) {
				return QStringLiteral("asking GitHub now");
			}
			switch (aRow.Standing) {
			case core::reviewer_standing::requested: return QStringLiteral("already requested, press Delete to remove the request");
			case core::reviewer_standing::reviewed:  return QStringLiteral("already reviewed, choose to request a re-review");
			case core::reviewer_standing::available: break;
			}
			return QStringLiteral("can be asked to review");
		}
	} // namespace

	reviewer_picker::reviewer_picker(QWidget* const aParent)
		: QFrame{ aParent, Qt::Popup }
	{
		setObjectName(QStringLiteral("overviewReviewerPicker"));
		// Its own window: it shows the theme the page shows.
		setAttribute(Qt::WA_WindowPropagation);
		setAccessibleName(QStringLiteral("Request a review"));
		setAccessibleDescription(QStringLiteral("Search for a person, then choose them to ask GitHub for their review."));
		setFrameShape(QFrame::StyledPanel);
		auto* const layout = new QVBoxLayout{ this };
		layout->setContentsMargins(6, 6, 6, 6);
		layout->setSpacing(4);
		Search = new QLineEdit{ this };
		Search->setObjectName(QStringLiteral("overviewReviewerSearch"));
		Search->setAccessibleName(QStringLiteral("Search people or teams by org/slug"));
		Search->setPlaceholderText(QStringLiteral("Login, name or org/team"));
		Search->setClearButtonEnabled(true);
		Search->installEventFilter(this);
		layout->addWidget(Search);
		List = new QListWidget{ this };
		List->setObjectName(QStringLiteral("overviewReviewerList"));
		List->setAccessibleName(QStringLiteral("People who can review"));
		List->setFrameShape(QFrame::NoFrame);
		List->setSelectionMode(QAbstractItemView::SingleSelection);
		List->setMouseTracking(true);
		List->setUniformItemSizes(false);
		List->setItemDelegate(new reviewer_row_delegate{ List });
		List->installEventFilter(this);
		List->setContextMenuPolicy(Qt::CustomContextMenu);
		connect(List, &QListWidget::customContextMenuRequested, this, [this](const QPoint& aPoint) {
			const auto index = QPersistentModelIndex{ List->indexAt(aPoint) };
			if (!index.data(removable_role).toBool()) {
				return;
			}
			List->setCurrentIndex(index);
			auto* menu = new QMenu{ List };
			menu->setObjectName(QStringLiteral("reviewerRequestMenu"));
			menu->setAttribute(Qt::WA_DeleteOnClose);
			const auto login = index.data(login_role).toString();
			menu->addAction(tr("Remove review request for %1").arg(login), this, [this, index, login] {
				// A refresh can replace the entire list while the menu is open.
				if (isVisible() && index.isValid() && index.data(removable_role).toBool() && index.data(login_role).toString() == login) {
					dispatch(reviewer_picker_gesture::kind::remove, login.toStdString());
				}
			});
			menu->popup(List->viewport()->mapToGlobal(aPoint));
		});
		layout->addWidget(List, 1);
		// [[BPR-2601]]. The line, and beside it the one action it may offer.
		auto* const line = new QHBoxLayout{ };
		line->setContentsMargins(2, 0, 0, 0);
		line->setSpacing(8);
		Status = new QLabel{ this };
		Status->setObjectName(QStringLiteral("overviewReviewerStatus"));
		Status->setWordWrap(true);
		Status->setForegroundRole(QPalette::PlaceholderText);
		Status->setTextFormat(Qt::PlainText);
		line->addWidget(Status, 1);
		Rerequest = new QPushButton{ QStringLiteral("Request re-review"), this };
		Rerequest->setObjectName(QStringLiteral("overviewReviewerRerequest"));
		Rerequest->setFocusPolicy(Qt::StrongFocus);
		Rerequest->setAutoDefault(true);
		Rerequest->hide();
		line->addWidget(Rerequest, 0, Qt::AlignVCenter);
		layout->addLayout(line);
		setFixedWidth(340);
		connect(Search, &QLineEdit::textEdited, this, [this](const QString& aText) { dispatch(reviewer_picker_gesture::kind::query, aText.toStdString()); });
		connect(Rerequest, &QPushButton::clicked, this, [this] {
			if (!RerequestLogin.empty()) {
				dispatch(reviewer_picker_gesture::kind::rerequest, RerequestLogin);
			}
		});
		connect(List, &QListWidget::itemClicked, this, [this](QListWidgetItem* const aItem) {
			if (aItem != nullptr && !aItem->data(heading_role).toBool()) {
				dispatch(reviewer_picker_gesture::kind::choose, aItem->data(login_role).toString().toStdString());
			}
		});
	}

	void reviewer_picker::set_dispatch(reviewer_picker_dispatch aDispatch)
	{
		Dispatch = std::move(aDispatch);
	}

	void reviewer_picker::dispatch(const reviewer_picker_gesture::kind aKind, std::string aText)
	{
		if (Dispatch) {
			Dispatch({ .Kind = aKind, .Text = std::move(aText) });
		}
	}

	auto reviewer_picker::status_text(const core::reviewer_picker_state& aState) -> QString
	{
		const auto who = text(aState.NoticeLogin);
		if (aState.Pending) {
			return aState.PendingRemoval ? QStringLiteral("Asking GitHub to remove the review request for %1…").arg(text(*aState.Pending))
										 : QStringLiteral("Asking GitHub for a review from %1…").arg(text(*aState.Pending));
		}
		switch (aState.Notice) {
		case core::reviewer_notice::requested:         return QStringLiteral("Requested a review from %1.").arg(who);
		case core::reviewer_notice::rerequested:       return QStringLiteral("Asked %1 to review again.").arg(who);
		case core::reviewer_notice::already_requested: return QStringLiteral("%1 is already requested to review. Nothing was sent.").arg(who);
		case core::reviewer_notice::already_reviewed:
			return aState.RerequestOffer ? QStringLiteral("%1 already reviewed this pull request. Nothing was sent.").arg(who)
										 : QStringLiteral("%1 already reviewed this pull request.").arg(who);
		case core::reviewer_notice::not_added:     return QStringLiteral("GitHub did not add %1. Only people with access to this repository can review it.").arg(who);
		case core::reviewer_notice::busy:          return QStringLiteral("Waiting for GitHub to answer the last request.");
		case core::reviewer_notice::removed:       return QStringLiteral("Removed the review request for %1.").arg(who);
		case core::reviewer_notice::not_requested: return QStringLiteral("%1 has no review request to remove.").arg(who);
		case core::reviewer_notice::not_removed:   return QStringLiteral("GitHub still lists a review request for %1.").arg(who);
		case core::reviewer_notice::failed:
			switch (aState.NoticeFailure.value_or(core::reviewer_request_failure::connection)) {
			case core::reviewer_request_failure::refused:
				return aState.NoticeRemoval ? QStringLiteral("GitHub did not let you remove the review request for %1.").arg(who)
											: QStringLiteral("GitHub did not let you request a review from %1.").arg(who);
			case core::reviewer_request_failure::target_changed: return aState.NoticeRemoval ? QStringLiteral("The pull request changed on GitHub. Refresh before trying to remove the review request for %1.").arg(who)
																							 : QStringLiteral("The pull request changed on GitHub, so nothing was requested. Refresh and try again.");
			case core::reviewer_request_failure::cancelled: return aState.NoticeRemoval ? QStringLiteral("Removal of the review request for %1 was stopped.").arg(who)
																						: QStringLiteral("The request for %1 was stopped.").arg(who);
			case core::reviewer_request_failure::connection: break;
			}
			return aState.NoticeRemoval
				? QStringLiteral("Could not confirm whether GitHub removed the review request for %1. Refresh to check. No retry was sent.").arg(who)
				: QStringLiteral("The connection could not confirm a review request for %1; it was not sent twice. People shows any request after the next refresh.").arg(who);
		case core::reviewer_notice::none: break;
		}
		if (aState.Searching) {
			return QStringLiteral("Searching…");
		}
		if (aState.SearchFailure) {
			if (aState.Query.contains('/') && *aState.SearchFailure == core::reviewer_request_failure::refused) {
				return QStringLiteral("GitHub refused team search. Check read:org access for this sign-in.");
			}
			switch (*aState.SearchFailure) {
			case core::reviewer_request_failure::refused:        return QStringLiteral("GitHub did not let this account list reviewers.");
			case core::reviewer_request_failure::target_changed: return QStringLiteral("The pull request changed on GitHub. Refresh and try again.");
			case core::reviewer_request_failure::cancelled:      return { };
			case core::reviewer_request_failure::connection:     break;
			}
			return QStringLiteral("GitHub could not be asked. Type again to retry.");
		}
		if (aState.Rows.empty()) {
			return aState.Query.empty() ? QStringLiteral("GitHub suggests no one, and no one else can be asked here.")
										: QStringLiteral("No one who can review matches “%1”.").arg(text(aState.Query));
		}
		return { };
	}

	void reviewer_picker::rebuild(const core::reviewer_picker_state& aState)
	{
		const auto* const current = List->currentItem();
		const auto        keep    = current != nullptr ? current->data(login_role).toString() : QString{ };
		List->clear();
		const auto heading = [this](const QString& aText) {
			auto* const item = new QListWidgetItem{ aText, List };
			item->setData(heading_role, true);
			item->setFlags(Qt::ItemIsEnabled);
			item->setData(Qt::AccessibleTextRole, aText);
		};
		// [[BPR-2601]]. The core lists who is already on the review first;
		// then GitHub's suggestions, then everyone else, each under a heading
		// once more than one group is shown.
		const auto onReview = [](const core::reviewer_row& aRow) { return aRow.Standing != core::reviewer_standing::available; };
		const auto group    = [&onReview](const core::reviewer_row& aRow) { return onReview(aRow) ? 0 : aRow.Candidate.Suggested ? 1
																																 : 2; };
		const auto anyOn    = std::ranges::any_of(aState.Rows, onReview);
		const auto anySuggested
			= std::ranges::any_of(aState.Rows, [&onReview](const core::reviewer_row& aRow) { return !onReview(aRow) && aRow.Candidate.Suggested; });
		const auto headed  = anyOn || anySuggested;
		auto       shown   = -1;
		auto*      restore = static_cast<QListWidgetItem*>(nullptr);
		for (const auto& row : aState.Rows) {
			if (const auto next = group(row); headed && next != shown) {
				heading(next == 0 ? QStringLiteral("On this review") : next == 1 ? QStringLiteral("Suggested")
																				 : QStringLiteral("Everyone who can review"));
				shown = next;
			}
			const auto  pending = aState.Pending && core::same_login(*aState.Pending, row.Candidate.Login);
			auto* const item    = new QListWidgetItem{ List };
			const auto  login   = text(row.Candidate.Login);
			const auto  name    = text(row.Candidate.Name);
			item->setData(login_role, login);
			item->setData(name_role, name);
			item->setData(standing_role, standing_word(row, pending));
			item->setData(removable_role, !aState.Pending && row.Standing == core::reviewer_standing::requested);
			auto spoken = name.isEmpty() ? login : QStringLiteral("%1, %2").arg(login, name);
			if (core::parse_reviewer_team(row.Candidate.Login)) {
				spoken += QStringLiteral(", team");
			}
			if (row.Candidate.Suggested) {
				spoken += QStringLiteral(", suggested");
			}
			item->setData(Qt::AccessibleTextRole, QStringLiteral("%1, %2").arg(spoken, standing_words(row, pending)));
			item->setToolTip(item->data(Qt::AccessibleTextRole).toString());
			if (login == keep) {
				restore = item;
			}
		}
		if (restore != nullptr) {
			List->setCurrentItem(restore);
		}
		auto rows = 0;
		for (int index = 0; index < List->count(); ++index) {
			rows += List->sizeHintForRow(index);
		}
		List->setFixedHeight(std::clamp(rows + 4, 40, 320));
	}

	void reviewer_picker::present(const core::reviewer_picker_state& aState, QWidget* const aAnchor)
	{
		Presenting = true;
		if (!aState.Open) {
			hide();
			Presenting = false;
			return;
		}
		rebuild(aState);
		const auto words = status_text(aState);
		if (Status->text() != words) {
			Status->setText(words);
			Status->setAccessibleName(words);
			QAccessibleEvent changed{ Status, QAccessible::NameChanged };
			QAccessible::updateAccessibility(&changed);
		}
		Status->setVisible(!words.isEmpty());
		RerequestLogin = aState.RerequestOffer.value_or(std::string{ });
		Rerequest->setVisible(aState.RerequestOffer.has_value());
		Rerequest->setAccessibleName(aState.RerequestOffer ? QStringLiteral("Request a re-review from %1").arg(text(*aState.RerequestOffer)) : QString{ });
		adjustSize();
		if (!isVisible()) {
			Search->setText(text(aState.Query));
			if (aAnchor != nullptr) {
				auto place = aAnchor->mapToGlobal(QPoint{ 0, aAnchor->height() + 2 });
				if (const auto* const screen = aAnchor->screen(); screen != nullptr) {
					const auto room = screen->availableGeometry();
					place.setX(std::clamp(place.x(), room.left(), std::max(room.left(), room.right() - width())));
					if (place.y() + height() > room.bottom()) {
						place.setY(aAnchor->mapToGlobal(QPoint{ 0, 0 }).y() - height() - 2);
					}
				}
				move(place);
			}
			show();
			Search->setFocus(Qt::PopupFocusReason);
		}
		Presenting = false;
	}

	auto reviewer_picker::search_field() const noexcept -> QLineEdit*
	{
		return Search;
	}

	auto reviewer_picker::people() const noexcept -> QListWidget*
	{
		return List;
	}

	auto reviewer_picker::status() const noexcept -> QLabel*
	{
		return Status;
	}

	auto reviewer_picker::rerequest_button() const noexcept -> QPushButton*
	{
		return Rerequest;
	}

	auto reviewer_picker::listed_logins() const -> QStringList
	{
		auto logins = QStringList{ };
		for (int index = 0; index < List->count(); ++index) {
			if (!List->item(index)->data(heading_role).toBool()) {
				logins.push_back(List->item(index)->data(login_role).toString());
			}
		}
		return logins;
	}

	void reviewer_picker::move_highlight(const int aStep)
	{
		const auto count = List->count();
		if (count == 0 || aStep == 0) {
			return;
		}
		auto index = List->currentRow();
		if (index < 0) {
			index = aStep > 0 ? -1 : count;
		}
		for (auto next = index + aStep; next >= 0 && next < count; next += aStep) {
			if (!List->item(next)->data(heading_role).toBool()) {
				List->setCurrentRow(next);
				List->scrollToItem(List->item(next));
				return;
			}
		}
	}

	void reviewer_picker::choose_highlighted()
	{
		const auto* const item = List->currentItem();
		if (item != nullptr && !item->data(heading_role).toBool()) {
			dispatch(reviewer_picker_gesture::kind::choose, item->data(login_role).toString().toStdString());
		}
	}

	void reviewer_picker::remove_highlighted()
	{
		const auto* const item = List->currentItem();
		if (item != nullptr && item->data(removable_role).toBool()) {
			dispatch(reviewer_picker_gesture::kind::remove, item->data(login_role).toString().toStdString());
		}
	}

	bool reviewer_picker::eventFilter(QObject* const aObject, QEvent* const aEvent)
	{
		if ((aObject == Search || aObject == List) && aEvent->type() == QEvent::KeyPress) {
			const auto* const key = static_cast<QKeyEvent*>(aEvent);
			switch (key->key()) {
			case Qt::Key_Down:
				move_highlight(1);
				return true;
			case Qt::Key_Up:
				move_highlight(-1);
				return true;
			case Qt::Key_Return:
			case Qt::Key_Enter:
				if (List->currentItem() == nullptr) {
					move_highlight(1);
				}
				choose_highlighted();
				return true;
			case Qt::Key_Escape:
				hide();
				return true;
			case Qt::Key_Delete:
				// From the search field only where Delete would erase nothing.
				if (aObject == List || (!Search->hasSelectedText() && Search->cursorPosition() == Search->text().size())) {
					if (List->currentItem() != nullptr && List->currentItem()->data(removable_role).toBool()) {
						remove_highlighted();
						return true;
					}
				}
				break;
			default:
				break;
			}
		}
		return QFrame::eventFilter(aObject, aEvent);
	}

	void reviewer_picker::keyPressEvent(QKeyEvent* const aEvent)
	{
		if (aEvent->key() == Qt::Key_Escape) {
			hide();
			return;
		}
		QFrame::keyPressEvent(aEvent);
	}

	void reviewer_picker::hideEvent(QHideEvent* const aEvent)
	{
		QFrame::hideEvent(aEvent);
		if (!Presenting) {
			dispatch(reviewer_picker_gesture::kind::close);
		}
	}
} // namespace bpr::qt
