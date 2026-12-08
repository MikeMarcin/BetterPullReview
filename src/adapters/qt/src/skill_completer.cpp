#include "bpr/qt/skill_completer.hpp"

#include "bpr/core/prompt_features.hpp"

#include <QAbstractItemView>
#include <QApplication>
#include <QKeyEvent>
#include <QListWidget>
#include <QPainter>
#include <QPlainTextEdit>
#include <QScreen>
#include <QScrollBar>
#include <QStyledItemDelegate>
#include <QTextBlock>

#include <algorithm>
#include <utility>

namespace bpr::qt {
	namespace {
		constexpr int source_role      = Qt::UserRole + 1;
		constexpr int description_role = Qt::UserRole + 2;
		constexpr int kind_role        = Qt::UserRole + 3;
		constexpr int origin_role      = Qt::UserRole + 4;

		[[nodiscard]] auto text_of(const std::string& aText) -> QString { return QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size())); }

		/// Each row: the name to insert, where the skill came from beside it,
		/// and its description on a second, quieter line. Colors and fonts
		/// come from the row's own style option, so selection, focus and the
		/// appearance stay native.
		class skill_row_delegate final : public QStyledItemDelegate
		{
		public:
			using QStyledItemDelegate::QStyledItemDelegate;

			void paint(QPainter* aPainter, const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const override
			{
				auto option = aOption;
				initStyleOption(&option, aIndex);
				const auto name = option.text;
				option.text.clear();
				const auto* const widget = option.widget;
				auto* const       style  = widget != nullptr ? widget->style() : QApplication::style();
				style->drawControl(QStyle::CE_ItemViewItem, &option, aPainter, widget);
				const bool selected = (option.state & QStyle::State_Selected) != 0;
				// [[BPR-2223]]. A Feature the Result cannot carry reads as
				// disabled, in the palette's own disabled text.
				const bool enabled = (aIndex.flags() & Qt::ItemIsEnabled) != 0;
				const auto text    = option.palette.color(enabled ? QPalette::Active : QPalette::Disabled, selected ? QPalette::HighlightedText : QPalette::Text);
				auto       quiet   = text;
				quiet.setAlphaF(selected ? 0.85F : 0.62F);
				const auto area = option.rect.adjusted(10, 5, -10, -5);
				auto       bold = option.font;
				bold.setWeight(QFont::DemiBold);
				const auto boldMetrics = QFontMetrics{ bold };
				const auto metrics     = QFontMetrics{ option.font };
				aPainter->save();
				// The name, and on the right which kind of skill it is; then
				// where it came from and what it is for.
				const auto kind      = aIndex.data(kind_role).toString();
				const auto kindWidth = metrics.horizontalAdvance(kind) + 12;
				aPainter->setFont(bold);
				aPainter->setPen(text);
				aPainter->drawText(QRect{ area.left(), area.top(), area.width() - kindWidth, boldMetrics.height() }, Qt::AlignLeft | Qt::AlignVCenter,
								   boldMetrics.elidedText(name, Qt::ElideRight, area.width() - kindWidth));
				aPainter->setFont(option.font);
				aPainter->setPen(quiet);
				aPainter->drawText(QRect{ area.right() - kindWidth, area.top(), kindWidth, boldMetrics.height() }, Qt::AlignRight | Qt::AlignVCenter, kind);
				aPainter->drawText(QRect{ area.left(), area.top() + boldMetrics.height() + 2, area.width(), metrics.height() }, Qt::AlignLeft | Qt::AlignVCenter,
								   metrics.elidedText(aIndex.data(origin_role).toString(), Qt::ElideMiddle, area.width()));
				const auto description = aIndex.data(description_role).toString();
				if (!description.isEmpty()) {
					aPainter->drawText(QRect{ area.left(), area.top() + boldMetrics.height() + metrics.height() + 4, area.width(), metrics.height() }, Qt::AlignLeft | Qt::AlignVCenter,
									   metrics.elidedText(description, Qt::ElideRight, area.width()));
				}
				aPainter->restore();
			}

			[[nodiscard]] auto sizeHint(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const -> QSize override
			{
				const auto metrics = QFontMetrics{ aOption.font };
				const auto lines   = aIndex.data(description_role).toString().isEmpty() ? 2 : 3;
				return { 360, 10 + lines * metrics.height() + (lines - 1) * 2 + 2 };
			}
		};
	}

	skill_completer::skill_completer(QPlainTextEdit* const aEditor)
		: QObject{ aEditor }
		, Editor{ aEditor }
	{
		Popup = new QListWidget{ };
		Popup->setObjectName(QStringLiteral("skillCompletion"));
		Popup->setAccessibleName(tr("Skills and Features"));
		Popup->setAccessibleDescription(tr("Up and Down choose a skill or a Feature, Tab or Return inserts it, Escape closes the list. A Feature this prompt can't carry is listed disabled with its reason."));
		// A tool tip window shows above the field and never takes its focus,
		// so typing goes on in the field while the list is open.
		Popup->setWindowFlags(Qt::ToolTip | Qt::FramelessWindowHint);
		Popup->setAttribute(Qt::WA_ShowWithoutActivating);
		Popup->setFocusPolicy(Qt::NoFocus);
		Popup->setSelectionMode(QAbstractItemView::SingleSelection);
		Popup->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		Popup->setUniformItemSizes(true);
		Popup->setItemDelegate(new skill_row_delegate{ Popup });
		connect(Popup, &QListWidget::itemClicked, this, [this](QListWidgetItem* aItem) { accept_row(Popup->row(aItem)); });
		Editor->installEventFilter(this);
		connect(Editor, &QPlainTextEdit::textChanged, this, [this] { refresh(); });
		connect(Editor, &QPlainTextEdit::cursorPositionChanged, this, [this] { refresh(); });
	}

	skill_completer::~skill_completer() { delete Popup; }

	void skill_completer::present(std::vector<core::skill_entry> aCatalog)
	{
		Catalog = std::move(aCatalog);
		refresh();
	}

	void skill_completer::set_prompt_names(prompt_names_source aSource, prompt_chosen aChosen)
	{
		PromptSource = std::move(aSource);
		PromptChosen = std::move(aChosen);
	}

	void skill_completer::set_result(const std::optional<core::prompt_result> aResult)
	{
		if (Result == aResult) {
			return;
		}
		Result = aResult;
		if (!Popup->isHidden()) {
			refresh();
		}
	}

	auto skill_completer::row_enabled(const int aRow) const -> bool
	{
		const auto* const item = Popup->item(aRow);
		return item != nullptr && (item->flags() & Qt::ItemIsEnabled) != 0;
	}

	auto skill_completer::next_enabled(const int aRow, const int aStep) const -> int
	{
		const auto count = Popup->count();
		for (int step = 1; step <= count; ++step) {
			const auto row = ((aRow + step * aStep) % count + count) % count;
			if (row_enabled(row)) {
				return row;
			}
		}
		return -1;
	}

	auto skill_completer::rows() const -> QStringList
	{
		auto shown = QStringList{ };
		if (Popup->isHidden()) {
			return shown;
		}
		for (int row = 0; row < Popup->count(); ++row) {
			if (PromptContext) {
				shown.push_back(Popup->item(row)->text() + QStringLiteral(" (Prompt)"));
				continue;
			}
			auto source = Popup->item(row)->data(source_role).toString();
			if (!row_enabled(row)) {
				source += QStringLiteral(", unavailable: ") + Popup->item(row)->data(description_role).toString();
			}
			shown.push_back(Popup->item(row)->text() + QStringLiteral(" (") + source + QStringLiteral(")"));
		}
		return shown;
	}

	void skill_completer::accept_current()
	{
		if (Popup->isHidden() || Popup->count() == 0) {
			return;
		}
		// No row highlighted: the first that may be chosen, the closest match.
		const auto row = row_enabled(Popup->currentRow()) ? Popup->currentRow() : next_enabled(-1, 1);
		if (row < 0) {
			// Every row is disabled (a tour chat's `/bpr:`): the list closes
			// and the text stays as typed.
			close_popup();
			return;
		}
		accept_row(row);
	}

	auto skill_completer::eventFilter(QObject* const aWatched, QEvent* const aEvent) -> bool
	{
		if (aWatched == Editor && aEvent->type() == QEvent::FocusOut) {
			close_popup();
		}
		if (aWatched != Editor || aEvent->type() != QEvent::KeyPress || Popup->isHidden()) {
			return QObject::eventFilter(aWatched, aEvent);
		}
		const auto* const key = static_cast<QKeyEvent*>(aEvent);
		switch (key->key()) {
		case Qt::Key_Down:
			if (const auto row = next_enabled(Popup->currentRow(), 1); row >= 0) {
				Popup->setCurrentRow(row);
			}
			return true;
		case Qt::Key_Up:
			if (const auto row = next_enabled(Popup->currentRow() < 0 ? Popup->count() : Popup->currentRow(), -1); row >= 0) {
				Popup->setCurrentRow(row);
			}
			return true;
		case Qt::Key_Return:
		case Qt::Key_Enter:
			accept_current();
			return true;
		case Qt::Key_Tab:
			// Plain Tab completes, as Return does. A Tab with a modifier
			// (Control-Tab is Next tab) and Shift+Tab, which arrives as
			// Backtab, stay the field's and the window's.
			if ((key->modifiers() & ~Qt::KeypadModifier) != Qt::NoModifier) {
				return QObject::eventFilter(aWatched, aEvent);
			}
			accept_current();
			return true;
		case Qt::Key_Escape:
			close_popup();
			return true;
		default:
			return QObject::eventFilter(aWatched, aEvent);
		}
	}

	void skill_completer::refresh()
	{
		if (Inserting) {
			return;
		}
		const auto text   = Editor->toPlainText();
		const auto cursor = Editor->textCursor();
		if (cursor.hasSelection() || !Editor->isVisible()) {
			close_popup();
			return;
		}
		const auto before = text.left(cursor.position()).toUtf8();
		const auto bytes  = text.toUtf8();
		// [[BPR-2148]] (Q6). `/p ` and words name this place's prompts; `/`
		// alone and `/p` without its space stay the skills'.
		PromptContext = PromptSource ? core::prompt_name_completion_at(std::string_view{ bytes.constData(), static_cast<std::size_t>(bytes.size()) }, static_cast<std::size_t>(before.size())) : std::nullopt;
		if (PromptContext) {
			refresh_prompts();
			return;
		}
		Prompts.clear();
		Popup->setAccessibleName(tr("Skills and Features"));
		Popup->setAccessibleDescription(tr("Up and Down choose a skill or a Feature, Tab or Return inserts it, Escape closes the list. A Feature this prompt can't carry is listed disabled with its reason."));
		Context  = core::skill_completion_at(std::string_view{ bytes.constData(), static_cast<std::size_t>(bytes.size()) }, static_cast<std::size_t>(before.size()));
		Rows     = Context ? core::complete_skill_references(Context->Prefix, Catalog) : std::vector<core::skill_completion>{ };
		Features = Context ? core::complete_feature_references(Context->Prefix, Result) : std::vector<core::feature_completion>{ };
		if (Rows.empty() && Features.empty()) {
			close_popup();
			return;
		}
		Popup->clear();
		for (const auto& row : Rows) {
			const auto& entry = Catalog[row.Entry];
			auto* const item  = new QListWidgetItem{ QStringLiteral("/") + text_of(row.Insert), Popup };
			item->setData(source_role, entry.Source == core::skill_source::personal ? tr("Personal, %1").arg(text_of(entry.Origin)) : tr("Repository, %1").arg(text_of(entry.Origin)));
			item->setData(origin_role, text_of(entry.Origin));
			item->setData(kind_role, entry.Source == core::skill_source::personal ? tr("Personal") : row.Shadowed ? tr("Repository, hidden by yours")
																												  : tr("Repository"));
			item->setData(description_role, text_of(entry.Description));
			item->setToolTip(text_of(entry.Description));
		}
		// [[BPR-2223]]. The Features, after the skills: what the core lists
		// and why one cannot be chosen, in its words.
		for (const auto& row : Features) {
			const auto* const feature = core::find_prompt_feature(row.Name);
			auto* const       item    = new QListWidgetItem{ QStringLiteral("/") + text_of(row.Insert), Popup };
			item->setData(source_role, tr("BetterPullReview"));
			item->setData(kind_role, tr("BetterPullReview"));
			item->setData(origin_role, feature != nullptr ? tr("Feature: %1").arg(QString::fromUtf8(feature->Label.data(), static_cast<qsizetype>(feature->Label.size()))) : tr("Feature"));
			auto description = feature != nullptr ? QString::fromUtf8(feature->Description.data(), static_cast<qsizetype>(feature->Description.size())) : QString{ };
			if (row.Refusal && Result) {
				description = text_of(core::feature_refusal_text(*row.Refusal, *Result, row.Name));
				item->setFlags(item->flags() & ~Qt::ItemIsEnabled);
			}
			item->setData(description_role, description);
			item->setToolTip(description);
			item->setData(Qt::AccessibleDescriptionRole, description);
		}
		Popup->setCurrentRow(next_enabled(-1, 1));
		place_popup();
	}

	void skill_completer::refresh_prompts()
	{
		Context.reset();
		Rows.clear();
		Features.clear();
		const auto offers = PromptSource();
		Prompts.clear();
		for (const auto index : core::complete_prompt_names(PromptContext->Words, offers)) {
			Prompts.push_back(offers[index]);
		}
		if (Prompts.empty()) {
			close_popup();
			return;
		}
		Popup->setAccessibleName(tr("Suggested prompts"));
		Popup->setAccessibleDescription(tr("Up and Down choose a suggested prompt, Tab or Return puts it in the question field in place of what you typed, Escape closes the list. Nothing is sent."));
		Popup->clear();
		for (const auto& offer : Prompts) {
			const auto  expansion = text_of(offer.Expansion.Text);
			auto* const item      = new QListWidgetItem{ text_of(offer.Label), Popup };
			item->setData(source_role, tr("Prompt"));
			item->setData(kind_role, tr("Prompt"));
			// What it puts in the field: its first line, then how.
			item->setData(origin_role, expansion.section(QLatin1Char{ '\n' }, 0, 0));
			item->setData(description_role, tr("Puts it in the question field. Nothing is sent."));
			item->setToolTip(expansion);
			item->setData(Qt::AccessibleDescriptionRole, expansion);
		}
		Popup->setCurrentRow(0);
		place_popup();
	}

	void skill_completer::place_popup()
	{
		const auto rowHeight = Popup->sizeHintForRow(0);
		const auto visible   = std::min<int>(Popup->count(), 5);
		const auto width     = std::max(420, Editor->width() / 2);
		Popup->resize(width, visible * rowHeight + 2 * Popup->frameWidth() + 2);
		auto place = Editor->viewport()->mapToGlobal(Editor->cursorRect().bottomLeft() + QPoint{ 0, 4 });
		if (const auto* const screen = Editor->screen(); screen != nullptr) {
			const auto room = screen->availableGeometry();
			if (place.y() + Popup->height() > room.bottom()) {
				place.setY(Editor->viewport()->mapToGlobal(Editor->cursorRect().topLeft()).y() - Popup->height() - 4);
			}
			place.setX(std::clamp(place.x(), room.left(), std::max(room.left(), room.right() - Popup->width())));
		}
		Popup->move(place);
		Popup->show();
	}

	void skill_completer::close_popup()
	{
		Context.reset();
		Rows.clear();
		Features.clear();
		PromptContext.reset();
		Prompts.clear();
		Popup->hide();
	}

	void skill_completer::accept_row(const int aRow)
	{
		if (PromptContext) {
			if (aRow < 0 || static_cast<std::size_t>(aRow) >= Prompts.size()) {
				return;
			}
			// [[BPR-2148]] (Q6). The typed `/p …` goes; the chat puts the
			// prompt's expansion where it began, as a draft.
			const auto key    = text_of(Prompts[static_cast<std::size_t>(aRow)].Id);
			const auto text   = Editor->toPlainText().toUtf8();
			const auto begin  = static_cast<int>(QString::fromUtf8(text.constData(), static_cast<qsizetype>(PromptContext->Begin)).size());
			auto       cursor = Editor->textCursor();
			cursor.setPosition(begin, QTextCursor::KeepAnchor);
			Inserting = true;
			cursor.removeSelectedText();
			Editor->setTextCursor(cursor);
			close_popup();
			if (PromptChosen) {
				PromptChosen(key);
			}
			Inserting = false;
			return;
		}
		if (!Context || aRow < 0 || static_cast<std::size_t>(aRow) >= Rows.size() + Features.size() || !row_enabled(aRow)) {
			return;
		}
		const auto row    = static_cast<std::size_t>(aRow);
		const auto insert = row < Rows.size() ? Rows[row].Insert : Features[row - Rows.size()].Insert;
		auto       cursor = Editor->textCursor();
		const auto prefix = text_of(Context->Prefix);
		// The typed prefix is ASCII (letters, digits, `-` and `:`), so its
		// length in UTF-16 is its length in bytes.
		cursor.setPosition(cursor.position() - static_cast<int>(prefix.size()), QTextCursor::KeepAnchor);
		const auto next     = Editor->document()->characterAt(cursor.selectionEnd());
		const auto trailing = next == QLatin1Char(' ') || next == QLatin1Char('\t') ? QString{ } : QStringLiteral(" ");
		Inserting           = true;
		cursor.insertText(text_of(insert) + trailing);
		Editor->setTextCursor(cursor);
		Inserting = false;
		close_popup();
	}
}
