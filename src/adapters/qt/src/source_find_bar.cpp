#include "bpr/qt/source_find_bar.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/keyboard_shortcuts.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "find_button.hpp"
#include <QAccessible>
#include <QApplication>
#include <QHBoxLayout>
#include <QInputMethodEvent>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QPlainTextEdit>
#include <QSignalBlocker>
#include <QTimer>
#include <QToolButton>
#include <algorithm>
#include <cmath>

namespace bpr::qt {
	namespace {
		/// The panel's corner radius and the field's, in logical pixels.
		constexpr qreal panel_radius = 6.0;
		constexpr qreal field_radius = 4.0;
		/// The query field grows with a multi-line query up to this many lines.
		constexpr int maximum_query_lines = 4;
		/// [[BPR-2672]]. The panel's margin, and the gap between the query's row and the replace row.
		constexpr int panel_margin = 5;
		constexpr int replace_gap  = 3;

		/// \brief The query box: a rounded input whose border states focus and error.
		class find_field final : public QWidget
		{
		public:
			explicit find_field(QWidget* const aParent)
				: QWidget{ aParent }
			{
				setAttribute(Qt::WA_Hover, false);
			}
			bool   Error = false;
			QColor ErrorColor;

		protected:
			void paintEvent(QPaintEvent* const aEvent) override
			{
				static_cast<void>(aEvent);
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto* focused = QApplication::focusWidget();
				const bool  within  = focused != nullptr && focused->parentWidget() == this && qobject_cast<const QPlainTextEdit*>(focused) != nullptr;
				auto        edge    = palette().color(QPalette::Active, QPalette::Mid);
				auto        weight  = 1.0;
				if (Error && ErrorColor.isValid()) {
					edge   = ErrorColor;
					weight = 1.5;
				} else if (within) {
					edge = palette().color(QPalette::Active, QPalette::Highlight);
				}
				painter.setPen(QPen{ edge, weight });
				painter.setBrush(palette().color(QPalette::Active, QPalette::Base));
				const auto inset = weight / 2.0;
				painter.drawRoundedRect(QRectF{ rect() }.adjusted(inset, inset, -inset, -inset), field_radius, field_radius);
			}
		};

		[[nodiscard]] auto option_shortcut(const Qt::Key aKey) -> QString
		{
			return QKeySequence{ QKeyCombination{ Qt::AltModifier, aKey } }.toString(QKeySequence::NativeText);
		}
	} // namespace

	source_find_bar::source_find_bar(QWidget* const aParent, const bool aFiles)
		: QWidget{ aParent }
		, Files{ aFiles }
		, ErrorColor{ to_presentation_color(builtin_appearance_palette(core::appearance_variant::light)[core::index_of(core::appearance_role::state_defect)]) }
	{
		setObjectName(QStringLiteral("sourceFindBar"));
		setAccessibleName(QStringLiteral("Find in source"));
		auto* row = new QHBoxLayout{ this };
		row->setContentsMargins(Files ? QMargins{ 0, 0, 0, 0 } : QMargins{ panel_margin, panel_margin, panel_margin, panel_margin });
		row->setSpacing(2);

		Field        = new find_field{ this };
		auto* inside = new QHBoxLayout{ Field };
		inside->setContentsMargins(6, 2, 2, 2);
		inside->setSpacing(1);
		Query = new QPlainTextEdit{ Field };
		Query->setObjectName(QStringLiteral("sourceFindQuery"));
		Query->setAccessibleName(QStringLiteral("Find query"));
		Query->setAccessibleDescription(QStringLiteral("Find source text. Enter next match; Shift+Enter previous; Ctrl+Enter newline; Option+W toggles Whole Word; Option+L toggles Find in Selection; Escape closes Find."));
		Query->setPlaceholderText(QStringLiteral("Find"));
		Query->setTabChangesFocus(true);
		Query->setFrameShape(QFrame::NoFrame);
		Query->setLineWrapMode(QPlainTextEdit::NoWrap);
		Query->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		Query->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		Query->document()->setDocumentMargin(2);
		Query->setMinimumWidth(48);
		Query->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		Query->installEventFilter(this);
		Query->viewport()->setAutoFillBackground(false);
		inside->addWidget(Query, 1, Qt::AlignTop);

		const auto button = [this](QWidget* const aHost, const find_glyph aGlyph, const QString& aName, const QString& aDescription, const bool aToggle) {
			auto* control = new find_button{ aHost, aGlyph };
			control->setObjectName(aName);
			control->setAccessibleName(aDescription);
			control->setToolTip(aDescription);
			control->setCheckable(aToggle);
			control->installEventFilter(this);
			return control;
		};
		Case  = button(Field, find_glyph::match_case, QStringLiteral("sourceFindCase"), QStringLiteral("Match case"), true);
		Word  = button(Field, find_glyph::whole_word, QStringLiteral("sourceFindWord"), QStringLiteral("Whole word"), true);
		Regex = button(Field, find_glyph::regular_expression, QStringLiteral("sourceFindRegex"), QStringLiteral("Regular expression"), true);
		Case->setToolTip(QStringLiteral("Match Case"));
		Word->setToolTip(QStringLiteral("Match Whole Word (%1)").arg(option_shortcut(Qt::Key_W)));
		Regex->setToolTip(QStringLiteral("Use Regular Expression"));
		for (auto* control : { Case, Word, Regex }) {
			inside->addWidget(control, 0, Qt::AlignTop);
		}
		row->addWidget(Field, 1);

		Count = new QLabel{ this };
		Count->setTextFormat(Qt::PlainText);
		Count->setObjectName(QStringLiteral("sourceFindStatus"));
		Count->setAccessibleName(QStringLiteral("Find match status"));
		Count->setAlignment(Qt::AlignLeft | Qt::AlignVCenter);
		Count->setContentsMargins(4, 0, 2, 0);
		row->addWidget(Count);
		Previous  = button(this, find_glyph::previous, QStringLiteral("sourceFindPrevious"), QStringLiteral("Previous match"), false);
		Next      = button(this, find_glyph::next, QStringLiteral("sourceFindNext"), QStringLiteral("Next match"), false);
		Selection = button(this, find_glyph::selection, QStringLiteral("sourceFindSelection"), QStringLiteral("Find in Selection"), true);
		Close     = button(this, find_glyph::close, QStringLiteral("sourceFindClose"), QStringLiteral("Close Find"), false);
		Previous->setToolTip(QStringLiteral("Previous Match (Shift+Enter)"));
		Next->setToolTip(QStringLiteral("Next Match (Enter)"));
		Close->setToolTip(QStringLiteral("Close (Escape)"));
		Selection->setToolTip(QStringLiteral("Find in Selection (%1)").arg(option_shortcut(Qt::Key_L)));
		for (auto* control : { Previous, Next, Selection, Close }) {
			row->addWidget(control, 0, Qt::AlignTop);
		}

		Debounce = new QTimer{ this };
		Debounce->setSingleShot(true);
		Debounce->setInterval(150);
		connect(Debounce, &QTimer::timeout, this, [this] {
			if (Dispatch) {
				Dispatch(source_find_gesture::edit);
			}
		});
		connect(Query, &QPlainTextEdit::textChanged, this, [this] {
			fit_query_height();
			schedule();
		});
		for (auto* control : { Case, Word, Regex }) {
			connect(control, &QToolButton::toggled, this, [this] { flush(); });
		}
		connect(Selection, &QToolButton::toggled, this, [this] {
			if (Dispatch) {
				Dispatch(source_find_gesture::selection);
			}
		});
		connect(Previous, &QToolButton::clicked, this, [this] {
			flush();
			if (Dispatch) {
				Dispatch(source_find_gesture::previous);
			}
		});
		connect(Next, &QToolButton::clicked, this, [this] {
			flush();
			if (Dispatch) {
				Dispatch(source_find_gesture::next);
			}
		});
		connect(Close, &QToolButton::clicked, this, [this] {
			Debounce->stop();
			if (Dispatch) {
				Dispatch(source_find_gesture::close);
			}
		});
		// The field's border follows keyboard focus into and out of the query.
		connect(qApp, &QApplication::focusChanged, Field, [this] {
			Field->update();
			if (ReplaceField != nullptr) {
				ReplaceField->update();
			}
		});
		if (Files) {
			setObjectName(QStringLiteral("sourceFilesBar"));
			Query->setObjectName(QStringLiteral("sourceFilesQuery"));
			Query->setAccessibleName(QStringLiteral("Find in Files query"));
			Query->setAccessibleDescription(QStringLiteral("Search full changed files. Enter searches now; Ctrl+Enter newline; Option+W toggles Whole Word; Escape returns to source."));
			Query->setPlaceholderText(QStringLiteral("Search"));
			// Close stays: it hands the drawer back to the tab it showed before.
			Close->setToolTip(QStringLiteral("Close Search"));
			Close->setAccessibleName(QStringLiteral("Close Search"));
			for (QWidget* control : { static_cast<QWidget*>(Count), static_cast<QWidget*>(Previous), static_cast<QWidget*>(Next), static_cast<QWidget*>(Selection) }) {
				control->hide();
			}
		}
		adapt_font();
		set_status(QStringLiteral("Type to find"), QString{ }, false);
		hide();
	}
	void source_find_bar::adapt_font()
	{
		setFont(QApplication::font());
		Count->setMinimumWidth(count_width());
		fit_query_height();
		updateGeometry();
	}
	auto source_find_bar::count_width() const -> int
	{
		const auto metrics = fontMetrics();
		if (!Compact) {
			return metrics.horizontalAdvance(QStringLiteral("99 of 999")) + 7;
		}
		auto measured = metrics.horizontalAdvance(Count->text());
		if (Projection.CurrentMatch && Projection.Summary.Matches) {
			// Reserve every possible current ordinal for this accepted result,
			// including proportional digits and crossing a digit boundary.
			auto digitWidth = 0;
			for (const auto digit : QStringLiteral("0123456789")) {
				digitWidth = std::max(digitWidth, metrics.horizontalAdvance(digit));
			}
			const auto digits = static_cast<int>(QString::number(Projection.Summary.Matches).size());
			const auto suffix = Projection.Status == core::source_search_status::result_limit ? QStringLiteral("+") : Projection.Status == core::source_search_status::partial ? QStringLiteral("?")
																																											   : QString{ };
			measured          = std::max(measured, 2 * digits * digitWidth + metrics.horizontalAdvance(QStringLiteral(" of ") + suffix));
		}
		return measured + 7;
	}
	auto source_find_bar::fit_field_height(QPlainTextEdit& aField) -> bool
	{
		const auto lines   = std::clamp(aField.document()->blockCount(), 1, maximum_query_lines);
		const auto spacing = aField.fontMetrics().lineSpacing();
		const auto margin  = static_cast<int>(std::ceil(aField.document()->documentMargin()));
		const auto height  = std::max(find_control_side(fontMetrics()), lines * spacing + 2 * margin + 2);
		aField.setVerticalScrollBarPolicy(aField.document()->blockCount() > maximum_query_lines ? Qt::ScrollBarAsNeeded : Qt::ScrollBarAlwaysOff);
		if (aField.height() == height && aField.minimumHeight() == height) {
			return false;
		}
		aField.setFixedHeight(height);
		return true;
	}
	void source_find_bar::fit_query_height()
	{
		auto changed = fit_field_height(*Query);
		if (Replacement != nullptr) {
			changed = fit_field_height(*Replacement) || changed;
		}
		if (changed && !Files && layout() != nullptr) {
			// Its owner places it; a taller query only makes it taller.
			place_replace_row();
			layout()->activate();
			resize(width(), sizeHint().height());
		}
	}
	auto source_find_bar::preferred_width() const -> int
	{
		const auto metrics = fontMetrics();
		const auto side    = find_control_side(metrics);
		const auto field   = metrics.averageCharWidth() * 22 + 3 * side + 12;
		const auto base    = field + Count->minimumWidth() + 4 + 4 * side + 4 * 2 + 10 + (ReplaceOffered ? side + 2 : 0);
		if (ReplaceRow == nullptr || !replacing()) {
			return base;
		}
		// [[BPR-2672]]. With the replace row: room for its two actions in
		// their own words beside a replacement as wide as the query.
		return std::max(base, 2 * panel_margin + side + 2 + field + ReplaceOne->sizeHint().width() + ReplaceAll->sizeHint().width() + 2 * 4);
	}
	auto source_find_bar::fit_to(const int aAvailable) -> int
	{
		if (Files) {
			return minimumSizeHint().width();
		}
		const auto measure = [this] {
			layout()->invalidate();
			return minimumSizeHint().width();
		};
		Compact = false;
		layout()->setSpacing(2);
		adapt_font();
		Selection->setVisible(!Page);
		if (measure() <= aAvailable) {
			return minimumSizeHint().width();
		}
		Compact = true;
		layout()->setSpacing(0);
		adapt_font();
		if (measure() <= aAvailable) {
			return minimumSizeHint().width();
		}
		Selection->setVisible(false);
		return measure();
	}
	void source_find_bar::resizeEvent(QResizeEvent* const aEvent)
	{
		QWidget::resizeEvent(aEvent);
		place_replace_row();
	}
	auto source_find_bar::replace_row_width() const -> int
	{
		// What the row needs past the bar's own margins: the chevron's
		// inset, a field as narrow as the query can be, and its two actions.
		if (ReplaceRow == nullptr || !replacing()) {
			return 0;
		}
		const auto inset = ReplaceToggle->sizeHint().width() + layout()->spacing();
		return 2 * panel_margin + inset + Field->minimumSizeHint().width() + ReplaceOne->minimumSizeHint().width() + ReplaceAll->minimumSizeHint().width() + 2 * 4;
	}
	auto source_find_bar::sizeHint() const -> QSize
	{
		const auto hint = QWidget::sizeHint();
		return { std::max(hint.width(), replace_row_width()), hint.height() };
	}
	auto source_find_bar::minimumSizeHint() const -> QSize
	{
		const auto hint = QWidget::minimumSizeHint();
		return { std::max(hint.width(), replace_row_width()), hint.height() };
	}
	void source_find_bar::place_replace_row()
	{
		if (ReplaceRow == nullptr || layout() == nullptr) {
			return;
		}
		// Room for the row under the query's row, inside the panel's margin.
		const auto shown  = replacing();
		const auto height = ReplaceRow->sizeHint().height();
		const auto bottom = panel_margin + (shown ? height + replace_gap : 0);
		if (auto margins = layout()->contentsMargins(); margins.bottom() != bottom) {
			margins.setBottom(bottom);
			layout()->setContentsMargins(margins);
		}
		if (!shown) {
			return;
		}
		// Under the query's field: the same left edge, and the same width
		// while the two actions leave it that.
		layout()->activate();
		const auto left  = Field->x();
		const auto width = std::max(0, this->width() - panel_margin - left);
		// The two actions keep their own words while the replacement keeps
		// its least width; a narrower bar shortens Replace All first.
		const auto whole   = ReplaceOne->sizeHint().width() + ReplaceAll->sizeHint().width() + 2 * 4;
		const auto least   = ReplaceOne->minimumSizeHint().width() + ReplaceAll->minimumSizeHint().width() + 2 * 4;
		const auto minimum = Field->minimumSizeHint().width();
		auto       wanted  = std::min(Field->width(), width - whole);
		if (wanted < minimum) {
			wanted = std::max(minimum, std::min(Field->width(), width - least));
		}
		if (ReplaceField->width() != wanted || ReplaceField->minimumWidth() != wanted) {
			ReplaceField->setFixedWidth(wanted);
		}
		ReplaceRow->setGeometry(left, this->height() - panel_margin - height, width, height);
	}
	void source_find_bar::changeEvent(QEvent* const aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (aEvent->type() == QEvent::ApplicationFontChange) {
			adapt_font();
		}
		if (aEvent->type() == QEvent::PaletteChange) {
			update();
		}
	}
	void source_find_bar::paintEvent(QPaintEvent* const aEvent)
	{
		static_cast<void>(aEvent);
		if (Files) {
			return;
		}
		// A floating panel over the code: the window surface, one hairline in
		// the theme's rule colour, rounded so it reads as lifted off the text.
		// The rule colour is drawn a quarter of the way toward the text: on a
		// dark theme Mid is darker than the surface and would vanish into the
		// code behind the panel.
		auto       painter = QPainter{ this };
		const auto rule    = palette().color(QPalette::Active, QPalette::Mid);
		const auto text    = palette().color(QPalette::Active, QPalette::WindowText);
		const auto edge    = QColor::fromRgbF((rule.redF() * 3.0F + text.redF()) / 4.0F, (rule.greenF() * 3.0F + text.greenF()) / 4.0F, (rule.blueF() * 3.0F + text.blueF()) / 4.0F);
		painter.setRenderHint(QPainter::Antialiasing, true);
		painter.setPen(QPen{ edge, 1.0 });
		painter.setBrush(palette().color(QPalette::Active, QPalette::Window));
		painter.drawRoundedRect(QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5), panel_radius, panel_radius);
	}
	void source_find_bar::adopt_appearance(const appearance_profile& aProfile)
	{
		ErrorColor                                  = aProfile.color(core::appearance_role::state_defect);
		static_cast<find_field*>(Field)->ErrorColor = ErrorColor;
		Field->update();
		if (ReplaceField != nullptr) {
			static_cast<find_field*>(ReplaceField)->ErrorColor = ErrorColor;
		}
	}
	void source_find_bar::schedule()
	{
		SeedError.clear();
		// Obsolete decorations disappear immediately, before the typing debounce.
		Projection.Matches.reset();
		Projection.CurrentMatch.reset();
		const auto searching = Query->toPlainText().isEmpty() ? QStringLiteral("Type to find") : QStringLiteral("Searching…");
		set_status(searching, QString{ }, false);
		Previous->setEnabled(false);
		Next->setEnabled(false);
		if (Dispatch) {
			Dispatch(source_find_gesture::query_dirty);
		}
		set_status(searching, QString{ }, false);
		if (!Composing) {
			Debounce->start();
		}
	}
	void source_find_bar::cancel_pending() { Debounce->stop(); }
	void source_find_bar::flush()
	{
		Debounce->stop();
		if (!Composing && Dispatch) {
			Dispatch(source_find_gesture::edit);
		}
	}
	auto source_find_bar::toggle_option(const source_find_option aOption) -> bool
	{
		auto* control = option_button(aOption);
		if (control == nullptr || !control->isEnabled()) {
			return false;
		}
		control->toggle();
		return true;
	}
	auto source_find_bar::handle_option_key(const QKeyEvent& aKey) -> bool
	{
		if ((aKey.modifiers() & ~Qt::KeypadModifier) != Qt::AltModifier) {
			return false;
		}
		switch (aKey.key()) {
		// Option+C and Option+R stay the window's Comment and Compose review
		// (owner, 2026-10-14), so only Whole Word and Find in Selection have keys.
		case Qt::Key_W: return toggle_option(source_find_option::whole_word);
		case Qt::Key_L:
			if (Files || Page || !Selection->isEnabled()) {
				return false;
			}
			Selection->toggle();
			return true;
		default: return false;
		}
	}
	auto source_find_bar::eventFilter(QObject* const aWatched, QEvent* const aEvent) -> bool
	{
		if (aWatched == Query && aEvent->type() == QEvent::InputMethod) {
			Composing = !static_cast<QInputMethodEvent*>(aEvent)->preeditString().isEmpty();
			if (Composing) {
				Debounce->stop();
			} else {
				Debounce->start();
			}
		}
		const bool keyed = aEvent->type() == QEvent::KeyPress || aEvent->type() == QEvent::ShortcutOverride;
		if (keyed) {
			// Option+W and Option+L would otherwise type "∑" or "¬" into the query.
			const auto& key = *static_cast<QKeyEvent*>(aEvent);
			if ((key.modifiers() & ~Qt::KeypadModifier) == Qt::AltModifier && (key.key() == Qt::Key_W || (!Files && key.key() == Qt::Key_L))) {
				aEvent->accept();
				if (aEvent->type() == QEvent::KeyPress) {
					static_cast<void>(handle_option_key(key));
				}
				return true;
			}
		}
		if (aWatched != Query && aWatched != Replacement && keyed && static_cast<QKeyEvent*>(aEvent)->key() == Qt::Key_Escape) {
			aEvent->accept();
			if (aEvent->type() == QEvent::KeyPress) {
				if (!Files) {
					Debounce->stop();
				}
				if (Dispatch) {
					Dispatch(Files ? source_find_gesture::escape : source_find_gesture::close);
				}
			}
			return true;
		}
		// [[BPR-2672]]. In the replacement: Return replaces the match in
		// front, and the newline and Escape are the query's.
		if (aWatched == Replacement && Replacement != nullptr && keyed) {
			auto* key = static_cast<QKeyEvent*>(aEvent);
			if (key->key() == Qt::Key_Escape || key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
				aEvent->accept();
				if (aEvent->type() == QEvent::ShortcutOverride) {
					return true;
				}
				if (key->key() == Qt::Key_Escape) {
					Debounce->stop();
					if (Dispatch) {
						Dispatch(source_find_gesture::close);
					}
				} else if ((key->modifiers().testFlag(Qt::ControlModifier)
#if defined(Q_OS_MACOS)
							|| key->modifiers().testFlag(Qt::MetaModifier)
#endif
								)) {
					Replacement->insertPlainText(QStringLiteral("\n"));
				} else {
					flush();
					if (ReplaceOne->isEnabled() && Replace) {
						Replace(source_replace_gesture::replace);
					}
				}
				return true;
			}
		}
		if (aWatched == Query && keyed) {
			auto* key = static_cast<QKeyEvent*>(aEvent);
			if (key->key() == Qt::Key_Escape || key->key() == Qt::Key_Return || key->key() == Qt::Key_Enter) {
				aEvent->accept();
				if (aEvent->type() == QEvent::ShortcutOverride) {
					return true;
				}
				if (key->key() == Qt::Key_Escape) {
					if (!Files) {
						Debounce->stop();
					}
					if (Dispatch) {
						Dispatch(Files ? source_find_gesture::escape : source_find_gesture::close);
					}
				} else if ((key->modifiers().testFlag(Qt::ControlModifier)
#if defined(Q_OS_MACOS)
							|| key->modifiers().testFlag(Qt::MetaModifier)
#endif
								)) {
					Query->insertPlainText(QStringLiteral("\n"));
				} else {
					const bool pending = Debounce->isActive();
					flush();
					if (!Files && !pending && Dispatch) {
						Dispatch(key->modifiers().testFlag(Qt::ShiftModifier) ? source_find_gesture::previous : source_find_gesture::next);
					}
				}
				return true;
			}
		}
		return QWidget::eventFilter(aWatched, aEvent);
	}
	void source_find_bar::seed(const QString& aText, const bool aLiteral)
	{
		SeedError.clear();
		if (aText.size() > static_cast<qsizetype>(core::maximum_source_search_query_bytes)) {
			SeedError = QStringLiteral("Selection exceeds the 4 KiB query limit");
			present(Projection);
			Query->setFocus(Qt::ShortcutFocusReason);
			Query->selectAll();
			return;
		}
		auto text = aText;
		if (aLiteral && Regex->isChecked()) {
			text.clear();
			for (const auto scalar : aText) {
				if (QStringLiteral("\\.^$|?*+()[]{}").contains(scalar)) {
					text += QLatin1Char('\\');
				}
				text += scalar;
			}
		}
		if (text.toUtf8().size() > static_cast<qsizetype>(core::maximum_source_search_query_bytes)) {
			SeedError = QStringLiteral("Selection exceeds the 4 KiB query limit");
			present(Projection);
		} else if (!aText.isEmpty()) {
			const auto blocked = QSignalBlocker{ Query };
			Query->setPlainText(text);
			fit_query_height();
		}
		Query->setFocus(Qt::ShortcutFocusReason);
		Query->selectAll();
	}
	void source_find_bar::set_scope(const core::source_search_target aTarget, const bool aHasSelection, QString aReason)
	{
		ScopeText = aTarget == core::source_search_target::left ? QStringLiteral("Earlier") : aTarget == core::source_search_target::right ? QStringLiteral("Later")
																																		   : QStringLiteral("Unified");
		setAccessibleDescription(ScopeText + QStringLiteral(" source"));
		Selection->setEnabled(aHasSelection || Selection->isChecked());
		Selection->setToolTip(aHasSelection ? QStringLiteral("Find in Selection") : QStringLiteral("Find in Selection: %1").arg(std::move(aReason)));
	}
	void source_find_bar::set_page_scope(const QString& aName)
	{
		// The same panel over a page of words: no pattern language and no
		// selection scope, which are a source pane's.
		Page      = true;
		ScopeText = aName;
		setAccessibleName(tr("Find in the %1").arg(aName));
		setAccessibleDescription(aName);
		Query->setAccessibleDescription(tr("Find words in the %1. Enter next match; Shift+Enter previous; Option+W toggles Whole Word; Escape closes Find.").arg(aName));
		Regex->hide();
		Selection->hide();
		Selection->setEnabled(false);
	}
	void source_find_bar::set_replace_scope(const QString& aName)
	{
		set_page_scope(aName);
		if (ReplaceRow != nullptr) {
			return;
		}
		ReplaceOffered = true;
		// The replace row's chevron, before the query's field. Made here, so
		// a bar that replaces nothing (a pane's, a page's) has no such control.
		ReplaceToggle = new find_button{ this, find_glyph::disclosure };
		ReplaceToggle->setObjectName(QStringLiteral("sourceFindReplaceToggle"));
		ReplaceToggle->setCheckable(true);
		ReplaceToggle->installEventFilter(this);
		static_cast<QBoxLayout*>(layout())->insertWidget(0, ReplaceToggle, 0, Qt::AlignTop);
		connect(ReplaceToggle, &QToolButton::toggled, this, [this](const bool aShown) { set_replacing(aShown); });
		ReplaceToggle->setAccessibleName(tr("Replace"));
		ReplaceToggle->setToolTip(tr("Replace (%1)").arg(shortcut_key(shortcut_command::find_replace).toString(QKeySequence::NativeText)));
		Query->setAccessibleDescription(tr("Find text in the %1. Enter next match; Shift+Enter previous; Ctrl+Enter newline; Option+W toggles Whole Word; Escape closes Find.").arg(aName));
		ReplaceRow = new QWidget{ this };
		ReplaceRow->setObjectName(QStringLiteral("sourceFindReplaceRow"));
		auto* const line = new QHBoxLayout{ ReplaceRow };
		line->setContentsMargins(0, 0, 0, 0);
		line->setSpacing(4);
		ReplaceField       = new find_field{ ReplaceRow };
		auto* const inside = new QHBoxLayout{ ReplaceField };
		inside->setContentsMargins(6, 2, 2, 2);
		inside->setSpacing(1);
		Replacement = new QPlainTextEdit{ ReplaceField };
		Replacement->setObjectName(QStringLiteral("sourceFindReplacement"));
		Replacement->setAccessibleName(tr("Replacement"));
		Replacement->setAccessibleDescription(tr("What a match becomes. Enter replaces the match in front; Ctrl+Enter newline; Escape closes Find."));
		Replacement->setPlaceholderText(tr("Replace"));
		Replacement->setTabChangesFocus(true);
		Replacement->setFrameShape(QFrame::NoFrame);
		Replacement->setLineWrapMode(QPlainTextEdit::NoWrap);
		Replacement->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		Replacement->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		Replacement->document()->setDocumentMargin(2);
		Replacement->setMinimumWidth(48);
		Replacement->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
		Replacement->installEventFilter(this);
		Replacement->viewport()->setAutoFillBackground(false);
		inside->addWidget(Replacement, 1, Qt::AlignTop);
		static_cast<find_field*>(ReplaceField)->ErrorColor = ErrorColor;
		line->addWidget(ReplaceField, 0, Qt::AlignTop);
		ReplaceOne = new quiet_push_button{ tr("Replace"), ReplaceRow };
		ReplaceOne->setObjectName(QStringLiteral("sourceFindReplaceOne"));
		ReplaceAll = new quiet_push_button{ tr("Replace All"), ReplaceRow };
		ReplaceAll->setObjectName(QStringLiteral("sourceFindReplaceAll"));
		static_cast<quiet_push_button*>(ReplaceAll)->set_short_text(tr("All"));
		for (auto* const action : { ReplaceOne, ReplaceAll }) {
			action->setFocusPolicy(Qt::TabFocus);
			action->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			action->installEventFilter(this);
			line->addWidget(action, 0, Qt::AlignVCenter);
		}
		line->addStretch(1);
		connect(Replacement, &QPlainTextEdit::textChanged, this, [this] { fit_query_height(); });
		connect(ReplaceOne, &QPushButton::clicked, this, [this] {
			flush();
			if (Replace) {
				Replace(source_replace_gesture::replace);
			}
		});
		connect(ReplaceAll, &QPushButton::clicked, this, [this] {
			flush();
			if (Replace) {
				Replace(source_replace_gesture::replace_all);
			}
		});
		// Tab goes from the query to its replacement, then to the two actions.
		QWidget::setTabOrder(Query, Replacement);
		QWidget::setTabOrder(Replacement, ReplaceOne);
		QWidget::setTabOrder(ReplaceOne, ReplaceAll);
		ReplaceRow->hide();
		set_replace_available(false, false);
		fit_query_height();
	}
	void source_find_bar::set_replacing(const bool aReplacing)
	{
		if (ReplaceRow == nullptr || !ReplaceToggle->isEnabled()) {
			return;
		}
		if (ReplaceToggle->isChecked() != aReplacing) {
			// Its toggle comes back here.
			ReplaceToggle->setChecked(aReplacing);
			return;
		}
		if (ReplaceRow->isHidden() != aReplacing) {
			return;
		}
		ReplaceRow->setVisible(aReplacing);
		ReplaceToggle->setToolTip((aReplacing ? tr("Hide Replace (%1)") : tr("Replace (%1)")).arg(shortcut_key(shortcut_command::find_replace).toString(QKeySequence::NativeText)));
		fit_field_height(*Replacement);
		place_replace_row();
		layout()->activate();
		updateGeometry();
		resize(std::max(width(), minimumSizeHint().width()), sizeHint().height());
		place_replace_row();
		if (!aReplacing && Replacement->hasFocus()) {
			Query->setFocus(Qt::OtherFocusReason);
		}
		if (Replace) {
			Replace(source_replace_gesture::toggled);
		}
	}
	auto source_find_bar::replacing() const -> bool { return ReplaceRow != nullptr && !ReplaceRow->isHidden(); }
	void source_find_bar::set_replace_available(const bool aOne, const bool aAll, const QString& aReason)
	{
		if (ReplaceRow == nullptr) {
			return;
		}
		ReplaceOne->setEnabled(aOne);
		ReplaceAll->setEnabled(aAll);
		ReplaceOne->setToolTip(aReason.isEmpty() ? tr("Replace the match in front (Enter)") : aReason);
		ReplaceAll->setToolTip(aReason.isEmpty() ? tr("Replace every match") : aReason);
		// A text that cannot be edited has no replace row to open.
		const auto usable = aReason.isEmpty();
		if (!usable && replacing()) {
			set_replacing(false);
		}
		ReplaceToggle->setEnabled(usable);
		if (!usable) {
			ReplaceToggle->setToolTip(aReason);
		} else if (!replacing()) {
			ReplaceToggle->setToolTip(tr("Replace (%1)").arg(shortcut_key(shortcut_command::find_replace).toString(QKeySequence::NativeText)));
		}
	}
	auto source_find_bar::replacement() const -> std::string { return Replacement == nullptr ? std::string{ } : Replacement->toPlainText().toUtf8().toStdString(); }
	auto source_find_bar::replacement_editor() const -> QPlainTextEdit* { return Replacement; }
	auto source_find_bar::replace_toggle() const -> QToolButton* { return ReplaceToggle; }
	auto source_find_bar::replace_button() const -> QPushButton* { return ReplaceOne; }
	auto source_find_bar::replace_all_button() const -> QPushButton* { return ReplaceAll; }
	void source_find_bar::say(const QString& aWords, const QString& aShort)
	{
		set_status(aWords, aShort, false);
		Count->setAccessibleDescription(ScopeText + QStringLiteral(". ") + aWords);
		auto announcement = QAccessibleAnnouncementEvent{ Count, Count->accessibleDescription() };
		announcement.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
		QAccessible::updateAccessibility(&announcement);
	}
	auto source_find_bar::query() const -> std::string
	{
		if (Query->document()->characterCount() - 1 > static_cast<int>(core::maximum_source_search_query_bytes)) {
			return std::string(core::maximum_source_search_query_bytes + 1U, ' ');
		}
		return Query->toPlainText().toUtf8().toStdString();
	}
	auto source_find_bar::options() const -> core::source_search_options { return { .MatchCase = Case->isChecked(), .WholeWord = Word->isChecked(), .RegularExpression = Regex->isChecked() }; }
	auto source_find_bar::in_selection() const -> bool { return Selection->isChecked(); }
	void source_find_bar::clear_selection()
	{
		const auto blocked = QSignalBlocker{ Selection };
		Selection->setChecked(false);
		Selection->update();
	}
	void source_find_bar::reset_query()
	{
		SeedError.clear();
		Debounce->stop();
		const auto queryBlock = QSignalBlocker{ Query };
		Query->clear();
		fit_query_height();
		for (auto* control : { Case, Word, Regex, Selection }) {
			const auto block = QSignalBlocker{ control };
			control->setChecked(false);
			control->update();
		}
		set_status(QStringLiteral("Type to find"), QString{ }, false);
		hide();
	}
	auto source_find_bar::query_editor() const -> QPlainTextEdit* { return Query; }
	auto source_find_bar::status_text() const -> QString { return StatusText; }
	auto source_find_bar::count_text() const -> QString { return Count->text(); }
	auto source_find_bar::error_state() const -> bool { return Error; }
	auto source_find_bar::option_button(const source_find_option aOption) const -> QToolButton*
	{
		switch (aOption) {
		case source_find_option::match_case:         return Case;
		case source_find_option::whole_word:         return Word;
		case source_find_option::regular_expression: return Regex;
		}
		return nullptr;
	}
	auto source_find_bar::projection() const -> const application::source_search_projection& { return Projection; }
	void source_find_bar::set_status(QString aWords, QString aShort, const bool aError)
	{
		StatusText = std::move(aWords);
		// The count area is compact: an empty query shows nothing there, and a
		// long sentence shows its short form with the whole of it as a tooltip.
		const auto shown = aShort.isEmpty() ? (StatusText == QStringLiteral("Type to find") ? QString{ } : StatusText) : std::move(aShort);
		Count->setText(shown);
		if (Compact) {
			Count->setMinimumWidth(count_width());
		}
		Count->setToolTip(shown == StatusText ? QString{ } : StatusText);
		if (Error != aError) {
			Error                                  = aError;
			static_cast<find_field*>(Field)->Error = aError;
			Field->update();
		}
		Field->setToolTip(aError ? StatusText : QString{ });
	}
	void source_find_bar::present(const application::source_search_projection& aProjection)
	{
		Projection   = aProjection;
		auto words   = QStringLiteral("Type to find");
		auto compact = QString{ };
		auto error   = false;
		switch (aProjection.Status) {
		case core::source_search_status::searching: words = QStringLiteral("Searching…"); break;
		case core::source_search_status::invalid_pattern:
			words   = QStringLiteral("Invalid regular expression");
			compact = QStringLiteral("Invalid");
			error   = true;
			break;
		case core::source_search_status::unsupported_pattern:
			words   = QStringLiteral("Unsupported regular expression");
			compact = QStringLiteral("Unsupported");
			error   = true;
			break;
		case core::source_search_status::invalid_input:
			words   = QStringLiteral("Query exceeds 4 KiB or is invalid text");
			compact = QStringLiteral("Too long");
			error   = true;
			break;
		case core::source_search_status::unavailable:
			words   = QStringLiteral("Source unavailable");
			compact = QStringLiteral("Unavailable");
			break;
		case core::source_search_status::failure:
			words   = QStringLiteral("Search failed; edit the query to retry");
			compact = QStringLiteral("Failed");
			break;
		case core::source_search_status::resource_limit:
			words   = QStringLiteral("Search resource limit; narrow the query");
			compact = QStringLiteral("Too complex");
			break;
		case core::source_search_status::result_limit:
			words   = QStringLiteral("%1 shown; limit reached; %2").arg(aProjection.Summary.Matches).arg(Files ? tr("narrow query or files") : tr("narrow query"));
			compact = aProjection.CurrentMatch ? QStringLiteral("%1 of %2+").arg(*aProjection.CurrentMatch + 1U).arg(aProjection.Summary.Matches) : QStringLiteral("%1+").arg(aProjection.Summary.Matches);
			break;
		case core::source_search_status::cancelled: words = QStringLiteral("Search stopped"); break;
		case core::source_search_status::partial:
			words   = QStringLiteral("%1 matches; incomplete").arg(aProjection.Summary.Matches);
			compact = aProjection.CurrentMatch ? QStringLiteral("%1 of %2?").arg(*aProjection.CurrentMatch + 1U).arg(aProjection.Summary.Matches) : QStringLiteral("%1?").arg(aProjection.Summary.Matches);
			break;
		default:
			if (aProjection.NoResults) {
				words = QStringLiteral("No results");
			} else if (aProjection.Summary.Matches) {
				words = QStringLiteral("%1 of %2").arg(aProjection.CurrentMatch.value_or(0U) + 1U).arg(aProjection.Summary.Matches);
			}
			break;
		}
		if (!SeedError.isEmpty()) {
			words   = SeedError;
			compact = QStringLiteral("Too long");
			error   = true;
		} else if (aProjection.Wrapped) {
			if (compact.isEmpty()) {
				compact = words;
			}
			words += QStringLiteral("; wrapped");
		}
		Previous->setEnabled(aProjection.CurrentMatch.has_value());
		Next->setEnabled(aProjection.CurrentMatch.has_value());
		if (StatusText != words || Error != error) {
			set_status(words, compact, error);
			Count->setAccessibleDescription(ScopeText + (Page ? QStringLiteral(". ") : QStringLiteral(" source. ")) + words);
			if (!Files) {
				auto announcement = QAccessibleAnnouncementEvent{ Count, Count->accessibleDescription() };
				announcement.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
				QAccessible::updateAccessibility(&announcement);
			}
		}
	}
}
