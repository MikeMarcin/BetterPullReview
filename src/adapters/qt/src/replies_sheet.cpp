#include "bpr/qt/replies_sheet.hpp"

#include <QApplication>
#include <QEvent>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QTextEdit>
#include <QVBoxLayout>

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

/// \file
/// \brief RFC-BPR-0145 AC07 ([[BPR-2573]]). The replies sheet's widgets.
namespace bpr::qt {
	namespace {
		[[nodiscard]] auto text_of(const std::string& aText) -> QString
		{
			return QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size()));
		}

		[[nodiscard]] auto dark(const QWidget& aWidget) -> bool
		{
			return aWidget.palette().color(QPalette::Window).lightness() < 128;
		}

		[[nodiscard]] auto login_words(const std::string& aLogin) -> QString
		{
			return aLogin.empty() ? replies_sheet::tr("Someone") : text_of(aLogin);
		}

		[[nodiscard]] auto disposition_words(const core::feedback_disposition aDisposition) -> QString
		{
			switch (aDisposition) {
			case core::feedback_disposition::fix:                  return replies_sheet::tr("Fix");
			case core::feedback_disposition::reply_only:           return replies_sheet::tr("Reply only");
			case core::feedback_disposition::wont_change:          return replies_sheet::tr("Won't change");
			case core::feedback_disposition::already_addressed:    return replies_sheet::tr("Already addressed");
			case core::feedback_disposition::not_from_this_change: return replies_sheet::tr("Not from this change");
			}
			return { };
		}

		/// The chip's ink: fixing is the green of a change made, a reply the
		/// teal of an answer, declining and the rest the quiet ink.
		[[nodiscard]] auto disposition_ink(const core::feedback_disposition aDisposition, const QWidget& aWidget) -> QColor
		{
			const auto night = dark(aWidget);
			switch (aDisposition) {
			case core::feedback_disposition::fix:               return night ? QColor{ 63, 185, 80 } : QColor{ 26, 127, 55 };
			case core::feedback_disposition::reply_only:        return night ? QColor{ 57, 197, 207 } : QColor{ 10, 116, 128 };
			case core::feedback_disposition::already_addressed: return night ? QColor{ 88, 166, 255 } : QColor{ 9, 105, 218 };
			case core::feedback_disposition::wont_change:
			case core::feedback_disposition::not_from_this_change:
				break;
			}
			return aWidget.palette().color(QPalette::PlaceholderText);
		}

		[[nodiscard]] auto held_ink(const QWidget& aWidget) -> QColor
		{
			return dark(aWidget) ? QColor{ 210, 153, 34 } : QColor{ 154, 103, 0 };
		}

		void outline(QLabel& aLabel, const QColor& aInk)
		{
			aLabel.setStyleSheet(QStringLiteral("QLabel { color: %1; border: 1px solid %1; border-radius: 9px; padding: 0px 8px; }").arg(aInk.name()));
		}

		[[nodiscard]] auto quiet(const QString& aText, QWidget* aParent, const QString& aName) -> QLabel*
		{
			auto* const label = new QLabel{ aText, aParent };
			label->setObjectName(aName);
			label->setTextFormat(Qt::PlainText);
			label->setForegroundRole(QPalette::PlaceholderText);
			return label;
		}

		/// A text button with no frame, as the frames drew Hold back and Discard.
		[[nodiscard]] auto text_button(const QString& aText, QWidget* aParent, const QString& aName) -> QPushButton*
		{
			auto* const button = new QPushButton{ aText, aParent };
			button->setObjectName(aName);
			button->setFlat(true);
			button->setCursor(Qt::PointingHandCursor);
			button->setFocusPolicy(Qt::StrongFocus);
			return button;
		}

		/// The comment answered, cut to a reading length.
		[[nodiscard]] auto answered_words(const std::string& aBody) -> QString
		{
			constexpr auto most  = qsizetype{ 400 };
			auto           words = text_of(aBody).trimmed();
			if (words.size() > most) {
				words = words.left(most).trimmed() + QChar{ 0x2026 };
			}
			return words;
		}

		/// Sends unsaved words when the editor loses the keyboard.
		class focus_out_filter final : public QObject
		{
		public:
			focus_out_filter(QObject* aParent, std::function<void()> aOnLeave)
				: QObject(aParent)
				, OnLeave(std::move(aOnLeave))
			{
			}

		protected:
			auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override
			{
				if (aEvent->type() == QEvent::FocusOut && OnLeave) {
					OnLeave();
				}
				return QObject::eventFilter(aWatched, aEvent);
			}

		private:
			std::function<void()> OnLeave;
		};
	} // namespace

	struct replies_sheet::card
	{
		core::reply_view_entry             Entry;
		QFrame*                            Frame       = nullptr;
		QLabel*                            Author      = nullptr;
		QLabel*                            Place       = nullptr;
		QLabel*                            Disposition = nullptr;
		QLabel*                            Answered    = nullptr;
		QFrame*                            Code        = nullptr;
		QFrame*                            Draft       = nullptr;
		QLabel*                            Held        = nullptr;
		QTextEdit*                         Editor      = nullptr;
		QPushButton*                       Hold        = nullptr;
		QPushButton*                       Discard     = nullptr;
		std::vector<core::reply_code_line> CodeShown;
	};

	replies_sheet::replies_sheet(QWidget* aParent)
		: QFrame(aParent)
	{
		setObjectName(QStringLiteral("repliesSheet"));
		setAccessibleName(tr("Replies"));
		setFrameShape(QFrame::StyledPanel);
		setAutoFillBackground(true);
		setBackgroundRole(QPalette::Window);
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(0, 0, 0, 0);
		column->setSpacing(0);

		// The sheet's head: its name, what it holds and what will be sent, Done.
		auto* const head = new QWidget{ this };
		head->setObjectName(QStringLiteral("repliesSheetHead"));
		auto* const headRow = new QHBoxLayout{ head };
		headRow->setContentsMargins(18, 12, 12, 12);
		headRow->setSpacing(10);
		auto* const title = new QLabel{ tr("Replies"), head };
		title->setObjectName(QStringLiteral("repliesSheetTitle"));
		auto titleFont = title->font();
		titleFont.setPointSizeF(titleFont.pointSizeF() * 1.25);
		titleFont.setWeight(QFont::DemiBold);
		title->setFont(titleFont);
		headRow->addWidget(title);
		Summary = quiet(QString{ }, head, QStringLiteral("repliesSheetSummary"));
		Summary->setWordWrap(true);
		headRow->addWidget(Summary, 1);
		DoneButton = new QPushButton{ tr("Done"), head };
		DoneButton->setObjectName(QStringLiteral("repliesSheetDone"));
		DoneButton->setToolTip(tr("Close the replies. What you wrote is kept; nothing is sent."));
		connect(DoneButton, &QPushButton::clicked, this, [this] {
			commit_edits();
			if (Dispatch.Done) {
				Dispatch.Done();
			}
		});
		headRow->addWidget(DoneButton);
		column->addWidget(head);
		auto* const rule = new QFrame{ this };
		rule->setFrameShape(QFrame::HLine);
		rule->setFrameShadow(QFrame::Plain);
		rule->setForegroundRole(QPalette::Mid);
		column->addWidget(rule);

		auto* const scroll = new QScrollArea{ this };
		scroll->setObjectName(QStringLiteral("repliesSheetScroll"));
		scroll->setWidgetResizable(true);
		scroll->setFrameShape(QFrame::NoFrame);
		scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		Cards = new QWidget{ scroll };
		Cards->setObjectName(QStringLiteral("repliesSheetCards"));
		CardColumn = new QVBoxLayout{ Cards };
		CardColumn->setContentsMargins(18, 14, 18, 18);
		CardColumn->setSpacing(10);
		Empty = quiet(tr("No draft replies on this pull request. A reply you write in a conversation shows here, ready to read with the rest."), Cards,
					  QStringLiteral("repliesSheetEmpty"));
		Empty->setWordWrap(true);
		CardColumn->addWidget(Empty);
		CardColumn->addStretch(1);
		scroll->setWidget(Cards);
		column->addWidget(scroll, 1);
	}

	void replies_sheet::set_dispatch(dispatch aDispatch)
	{
		Dispatch = std::move(aDispatch);
	}

	auto replies_sheet::summary() const -> QString
	{
		return Summary->text();
	}

	void replies_sheet::present(const core::replies_view& aView, const std::uint64_t aNumber)
	{
		Shown            = aView;
		Number           = aNumber;
		const auto total = static_cast<int>(aView.Entries.size());
		auto       words = Number == 0U ? tr("%n draft replies", nullptr, total) : tr("%n draft replies on #%1", nullptr, total).arg(Number);
		if (total > 0) {
			words += QStringLiteral(": ") + tr("%n will be sent", nullptr, static_cast<int>(aView.ToSend));
			if (aView.HeldBack > 0U) {
				words += QStringLiteral(", ") + tr("%n held back", nullptr, static_cast<int>(aView.HeldBack));
			}
		}
		Summary->setText(words + QLatin1Char{ '.' });
		Empty->setVisible(aView.Entries.empty());

		// Cards no longer listed go; the rest are updated where they are.
		for (auto at = CardsById.begin(); at != CardsById.end();) {
			const auto listed = std::ranges::any_of(aView.Entries, [&](const core::reply_view_entry& aEntry) { return aEntry.Id.value() == at->first; });
			if (listed) {
				++at;
				continue;
			}
			auto* const frame = at->second->Frame;
			CardColumn->removeWidget(frame);
			frame->hide();
			frame->deleteLater();
			at = CardsById.erase(at);
		}
		// In the view's order: taken out of the column and put back, so the
		// widget with the keyboard keeps it.
		for (const auto& [id, held] : CardsById) {
			CardColumn->removeWidget(held->Frame);
		}
		auto index = 1;
		for (const auto& entry : aView.Entries) {
			const auto found = CardsById.find(entry.Id.value());
			auto&      shown = found == CardsById.end() ? make_card(entry) : *found->second;
			update_card(shown, entry);
			CardColumn->insertWidget(index++, shown.Frame);
		}
		// Tab walks the replies in the order they are read.
		QWidget* previous = DoneButton;
		for (const auto& entry : aView.Entries) {
			auto& shown = *CardsById.at(entry.Id.value());
			for (QWidget* const next : { static_cast<QWidget*>(shown.Editor), static_cast<QWidget*>(shown.Hold), static_cast<QWidget*>(shown.Discard) }) {
				setTabOrder(previous, next);
				previous = next;
			}
		}
	}

	auto replies_sheet::make_card(const core::reply_view_entry& aEntry) -> card&
	{
		auto  made  = std::make_unique<card>();
		auto& shown = *made;
		shown.Entry = aEntry;
		shown.Frame = new QFrame{ Cards };
		shown.Frame->setObjectName(QStringLiteral("repliesSheetReply"));
		shown.Frame->setProperty("bprDraft", QVariant::fromValue<qulonglong>(aEntry.Id.value()));
		shown.Frame->setFrameShape(QFrame::StyledPanel);
		auto* const lines = new QVBoxLayout{ shown.Frame };
		lines->setContentsMargins(14, 10, 14, 12);
		lines->setSpacing(6);

		// Who raised it and where, the disposition at the right.
		auto* const top = new QHBoxLayout{ };
		top->setSpacing(8);
		shown.Author = new QLabel{ shown.Frame };
		shown.Author->setObjectName(QStringLiteral("repliesSheetRaisedBy"));
		shown.Author->setTextFormat(Qt::PlainText);
		auto authorFont = shown.Author->font();
		authorFont.setWeight(QFont::DemiBold);
		shown.Author->setFont(authorFont);
		top->addWidget(shown.Author);
		shown.Place = quiet(QString{ }, shown.Frame, QStringLiteral("repliesSheetPlace"));
		shown.Place->setTextInteractionFlags(Qt::TextSelectableByMouse);
		top->addWidget(shown.Place, 1);
		shown.Disposition = new QLabel{ shown.Frame };
		shown.Disposition->setObjectName(QStringLiteral("repliesSheetDisposition"));
		shown.Disposition->setTextFormat(Qt::PlainText);
		top->addWidget(shown.Disposition, 0, Qt::AlignTop);
		lines->addLayout(top);

		// The comment answered, then the code it is on.
		shown.Answered = new QLabel{ shown.Frame };
		shown.Answered->setObjectName(QStringLiteral("repliesSheetAnswered"));
		shown.Answered->setTextFormat(Qt::PlainText);
		shown.Answered->setWordWrap(true);
		shown.Answered->setTextInteractionFlags(Qt::TextSelectableByMouse);
		lines->addWidget(shown.Answered);
		shown.Code = new QFrame{ shown.Frame };
		shown.Code->setObjectName(QStringLiteral("repliesSheetCode"));
		shown.Code->setAutoFillBackground(true);
		shown.Code->setBackgroundRole(QPalette::AlternateBase);
		auto* const codeLines = new QVBoxLayout{ shown.Code };
		codeLines->setContentsMargins(0, 4, 0, 4);
		codeLines->setSpacing(0);
		lines->addWidget(shown.Code);

		// The draft beneath, inset on the agent's rule, with its gestures.
		shown.Draft = new QFrame{ shown.Frame };
		shown.Draft->setObjectName(QStringLiteral("repliesSheetDraft"));
		shown.Draft->setFrameShape(QFrame::StyledPanel);
		auto* const draftLines = new QVBoxLayout{ shown.Draft };
		draftLines->setContentsMargins(10, 6, 6, 8);
		draftLines->setSpacing(4);
		auto* const draftTop = new QHBoxLayout{ };
		draftTop->setSpacing(6);
		auto* const draftLabel = quiet(tr("Your reply"), shown.Draft, QStringLiteral("repliesSheetDraftLabel"));
		draftTop->addWidget(draftLabel);
		shown.Held = new QLabel{ tr("Held back"), shown.Draft };
		shown.Held->setObjectName(QStringLiteral("repliesSheetHeldBack"));
		shown.Held->setToolTip(tr("Stays a draft and is not sent with the rest."));
		draftTop->addWidget(shown.Held);
		draftTop->addStretch(1);
		shown.Hold = text_button(tr("Send with the rest"), shown.Draft, QStringLiteral("repliesSheetHold"));
		// Wide enough for either of its words, so letting a reply go never
		// cuts them or moves Discard.
		shown.Hold->setMinimumWidth(shown.Hold->sizeHint().width());
		shown.Hold->setText(tr("Hold back"));
		draftTop->addWidget(shown.Hold);
		shown.Discard = text_button(tr("Discard"), shown.Draft, QStringLiteral("repliesSheetDiscard"));
		shown.Discard->setToolTip(tr("Delete this reply. It was never sent."));
		draftTop->addWidget(shown.Discard);
		draftLines->addLayout(draftTop);
		shown.Editor = new QTextEdit{ shown.Draft };
		shown.Editor->setObjectName(QStringLiteral("repliesSheetEditor"));
		shown.Editor->setAcceptRichText(false);
		shown.Editor->setTabChangesFocus(true);
		shown.Editor->setFrameShape(QFrame::NoFrame);
		shown.Editor->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
		shown.Editor->setAccessibleDescription(tr("Edit the reply here. It is saved when you leave it."));
		draftLines->addWidget(shown.Editor);
		lines->addWidget(shown.Draft);

		const auto id = aEntry.Id;
		connect(shown.Editor->document(), &QTextDocument::contentsChanged, shown.Editor, [this, editor = shown.Editor] { fit_editor(*editor); });
		// Leaving the reply saves its words: the keyboard gone from its words,
		// its Hold back and its Discard (which carry or drop them) together.
		auto* const leave = new focus_out_filter{ shown.Frame, [this, id] {
													 const auto found = CardsById.find(id.value());
													 if (found == CardsById.end()) {
														 return;
													 }
													 auto* const next = QApplication::focusWidget();
													 const auto& held = *found->second;
													 if (next != held.Editor && next != held.Hold && next != held.Discard) {
														 commit(*found->second);
													 }
												 } };
		for (QWidget* const part : { static_cast<QWidget*>(shown.Editor), static_cast<QWidget*>(shown.Hold), static_cast<QWidget*>(shown.Discard) }) {
			part->installEventFilter(leave);
		}
		connect(shown.Hold, &QPushButton::clicked, this, [this, id] {
			const auto found = CardsById.find(id.value());
			if (found == CardsById.end() || !Dispatch.HoldBack) {
				return;
			}
			Dispatch.HoldBack(id, !found->second->Entry.HeldBack, found->second->Editor->toPlainText().toStdString());
		});
		connect(shown.Discard, &QPushButton::clicked, this, [this, id] {
			if (Dispatch.Discard) {
				Dispatch.Discard(id);
			}
		});
		shown.Editor->setPlainText(text_of(aEntry.Body));
		auto& kept = *made;
		CardsById.emplace(aEntry.Id.value(), std::move(made));
		return kept;
	}

	void replies_sheet::update_card(card& aCard, const core::reply_view_entry& aEntry)
	{
		aCard.Entry = aEntry;
		aCard.Author->setText(aEntry.ThreadRead ? login_words(aEntry.RaisedBy) : tr("A conversation this read does not hold"));
		auto place = text_of(aEntry.Path);
		if (aEntry.FileLevel) {
			place += place.isEmpty() ? tr("the file") : tr(", the file");
		} else if (aEntry.Line) {
			place += QStringLiteral(":%1").arg(*aEntry.Line);
		} else if (aEntry.Outdated) {
			place += (place.isEmpty() ? QString{ } : QStringLiteral(", ")) + tr("outdated");
		}
		aCard.Place->setText(place);
		aCard.Place->setVisible(!place.isEmpty());
		if (aEntry.Disposition) {
			aCard.Disposition->setText(disposition_words(*aEntry.Disposition));
			outline(*aCard.Disposition, disposition_ink(*aEntry.Disposition, *this));
			aCard.Disposition->setToolTip(tr("Your plan for this item, chosen in Feedback."));
		}
		aCard.Disposition->setVisible(aEntry.Disposition.has_value());
		const auto answered = aEntry.AnsweredBody.empty()
			? QString{ }
			: (aEntry.AnsweredAuthor == aEntry.RaisedBy ? answered_words(aEntry.AnsweredBody) : login_words(aEntry.AnsweredAuthor) + QStringLiteral(": ") + answered_words(aEntry.AnsweredBody));
		aCard.Answered->setText(answered);
		aCard.Answered->setVisible(!answered.isEmpty());

		if (aCard.CodeShown != aEntry.Code) {
			aCard.CodeShown       = aEntry.Code;
			auto* const codeLines = static_cast<QVBoxLayout*>(aCard.Code->layout());
			while (auto* const item = codeLines->takeAt(0)) {
				if (auto* const widget = item->widget(); widget != nullptr) {
					widget->deleteLater();
				}
				delete item;
			}
			const auto font   = QFontDatabase::systemFont(QFontDatabase::FixedFont);
			auto       washed = palette().color(QPalette::Highlight);
			washed.setAlpha(dark(*this) ? 70 : 45);
			const auto widest = aEntry.Code.empty() ? 0U : std::ranges::max(aEntry.Code, { }, &core::reply_code_line::Number).Number;
			const auto digits = static_cast<int>(QString::number(widest).size());
			for (const auto& line : aEntry.Code) {
				auto* const row = new QLabel{ aCard.Code };
				row->setObjectName(line.Commented ? QStringLiteral("repliesSheetCodeCommented") : QStringLiteral("repliesSheetCodeLine"));
				row->setTextFormat(Qt::PlainText);
				row->setFont(font);
				row->setTextInteractionFlags(Qt::TextSelectableByMouse);
				row->setContentsMargins(10, 1, 10, 1);
				auto text = text_of(line.Text);
				text.replace(QLatin1Char{ '\t' }, QStringLiteral("    "));
				row->setText(QStringLiteral("%1  %2").arg(line.Number, digits).arg(text));
				if (line.Commented) {
					row->setAutoFillBackground(true);
					auto rowPalette = row->palette();
					rowPalette.setColor(QPalette::Window, washed);
					row->setPalette(rowPalette);
				}
				codeLines->addWidget(row);
			}
		}
		aCard.Code->setVisible(!aEntry.Code.empty());

		// Held back: marked in amber and quieter, still editable.
		aCard.Held->setVisible(aEntry.HeldBack);
		outline(*aCard.Held, held_ink(*this));
		aCard.Hold->setText(aEntry.HeldBack ? tr("Send with the rest") : tr("Hold back"));
		aCard.Hold->setToolTip(aEntry.HeldBack ? tr("Send this reply with the rest when you post replies.") : tr("Keep this reply as a draft; it is not sent with the rest."));
		aCard.Hold->setAccessibleName(aEntry.HeldBack ? tr("Send this reply with the rest") : tr("Hold this reply back"));
		aCard.Discard->setAccessibleName(tr("Discard this reply"));
		aCard.Editor->setAccessibleName(aEntry.ThreadRead ? tr("Reply to %1").arg(login_words(aEntry.RaisedBy)) : tr("Reply"));
		aCard.Frame->setProperty("bprHeldBack", aEntry.HeldBack);
		aCard.Frame->setForegroundRole(aEntry.HeldBack ? QPalette::PlaceholderText : QPalette::WindowText);
		// A reply let go takes the theme's own ink again, so it follows a
		// change of theme; a held one is drawn quieter in the theme's ink.
		if (aEntry.HeldBack) {
			auto draftPalette = QPalette{ };
			draftPalette.setColor(QPalette::Text, palette().color(QPalette::PlaceholderText));
			aCard.Editor->setPalette(draftPalette);
		} else {
			aCard.Editor->setPalette(QPalette{ });
		}
		// The saved words, unless the reply is being written here.
		if (!aCard.Editor->hasFocus() && aCard.Editor->toPlainText() != text_of(aEntry.Body)) {
			aCard.Editor->setPlainText(text_of(aEntry.Body));
		}
		fit_editor(*aCard.Editor);
	}

	void replies_sheet::fit_editor(QTextEdit& aEditor) const
	{
		// As tall as its words, from two lines to ten; past that it scrolls.
		const auto line  = aEditor.fontMetrics().lineSpacing();
		const auto width = std::max(120, aEditor.viewport()->width() > 40 ? aEditor.viewport()->width() : Cards->width() - 80);
		aEditor.document()->setTextWidth(width);
		const auto words  = static_cast<int>(aEditor.document()->size().height());
		const auto margin = static_cast<int>(aEditor.document()->documentMargin());
		aEditor.setFixedHeight(std::clamp(words, 2 * line + 2 * margin, 10 * line + 2 * margin) + 4);
	}

	void replies_sheet::commit(card& aCard)
	{
		auto words = aCard.Editor->toPlainText().toStdString();
		if (words == aCard.Entry.Body || !Dispatch.Edit) {
			return;
		}
		Dispatch.Edit(aCard.Entry.Id, std::move(words));
	}

	void replies_sheet::commit_edits()
	{
		for (const auto& entry : Shown.Entries) {
			if (const auto found = CardsById.find(entry.Id.value()); found != CardsById.end()) {
				commit(*found->second);
			}
		}
	}

	void replies_sheet::focus_first()
	{
		if (!Shown.Entries.empty()) {
			if (auto* const editor = editor_for(Shown.Entries.front().Id); editor != nullptr) {
				editor->setFocus(Qt::TabFocusReason);
				return;
			}
		}
		DoneButton->setFocus(Qt::TabFocusReason);
	}

	void replies_sheet::keyPressEvent(QKeyEvent* aEvent)
	{
		if (aEvent->key() == Qt::Key_Escape) {
			DoneButton->click();
			aEvent->accept();
			return;
		}
		QFrame::keyPressEvent(aEvent);
	}

	void replies_sheet::changeEvent(QEvent* aEvent)
	{
		QFrame::changeEvent(aEvent);
		// The colours a card picked from the theme are picked again when the
		// theme changes (light, dark or high contrast).
		if (aEvent->type() == QEvent::PaletteChange || aEvent->type() == QEvent::StyleChange) {
			for (auto& [id, shown] : CardsById) {
				const auto entry = shown->Entry;
				update_card(*shown, entry);
			}
		}
	}

	auto replies_sheet::card_for(const core::review_draft_id aDraft) const -> QFrame*
	{
		const auto found = CardsById.find(aDraft.value());
		return found == CardsById.end() ? nullptr : found->second->Frame;
	}

	auto replies_sheet::editor_for(const core::review_draft_id aDraft) const -> QTextEdit*
	{
		const auto found = CardsById.find(aDraft.value());
		return found == CardsById.end() ? nullptr : found->second->Editor;
	}

	auto replies_sheet::hold_button_for(const core::review_draft_id aDraft) const -> QPushButton*
	{
		const auto found = CardsById.find(aDraft.value());
		return found == CardsById.end() ? nullptr : found->second->Hold;
	}

	auto replies_sheet::discard_button_for(const core::review_draft_id aDraft) const -> QPushButton*
	{
		const auto found = CardsById.find(aDraft.value());
		return found == CardsById.end() ? nullptr : found->second->Discard;
	}
} // namespace bpr::qt
