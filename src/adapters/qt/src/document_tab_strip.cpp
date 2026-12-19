#include "bpr/qt/document_tab_strip.hpp"

#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/drawer_parts.hpp"
#include "bpr/qt/keyboard_focus_ring.hpp"
#include "bpr/qt/quiet_tool_button.hpp"
#include "copy_relative_path_action.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStyle>
#include <QTabBar>
#include <QToolButton>
#include <QVariant>
#include <QWheelEvent>

#include <algorithm>
#include <utility>

namespace bpr::qt {
	namespace {
		class equal_tab_bar final : public QTabBar
		{
		public:
			using QTabBar::QTabBar;
			int  Room    = 0;
			int  Minimum = document_tab_strip::minimum_tab_width;
			auto tabSizeHint(int aIndex) const -> QSize override
			{
				const auto total = std::max(1, count());
				return { std::max(Minimum, Room / total + (aIndex < Room % total ? 1 : 0)), document_tab_strip::height_pixels };
			}
			auto minimumTabSizeHint(int aIndex) const -> QSize override { return tabSizeHint(aIndex); }
			/// The widget whose palette the tabs wear: the strip's.
			QWidget* Ground = nullptr;

		protected:
			/// [[BPR-2211]]. The tabs are drawn in the theme's colours. The
			/// macOS style drew them in the system appearance's instead (a
			/// light face and dark words under a Dark profile on a light
			/// system, and the reverse), from a palette of its own that the
			/// profile does not reach. The tab in front wears the page's
			/// ground, the code's, and its words; a tab behind sits on the
			/// strip in the quiet ink, a hairline between tabs. The close
			/// buttons and a tab's controls are the bar's own children and
			/// draw themselves.
			void paintEvent(QPaintEvent* const aEvent) override
			{
				const auto& colours = Ground != nullptr ? Ground->palette() : palette();
				auto        painter = QPainter{ this };
				painter.fillRect(aEvent->rect(), colours.color(QPalette::Window));
				auto rule = colours.color(QPalette::WindowText);
				rule.setAlphaF(0.16F);
				const auto current = currentIndex();
				for (auto index = 0; index < count(); ++index) {
					const auto box = tabRect(index);
					if (!box.intersects(aEvent->rect())) {
						continue;
					}
					const auto front = index == current;
					if (front) {
						painter.fillRect(box, colours.color(QPalette::Base));
						painter.fillRect(QRect{ box.left(), box.top(), 1, box.height() }, rule);
						painter.fillRect(QRect{ box.right(), box.top(), 1, box.height() }, rule);
					} else if (index + 1 != current && index + 1 < count()) {
						painter.fillRect(QRect{ box.right(), box.top() + 8, 1, std::max(0, box.height() - 16) }, rule);
					}
					// The words and glyph stand between the tab's own buttons.
					auto left  = box.left() + 10;
					auto right = box.right() - 10;
					for (const auto side : { QTabBar::LeftSide, QTabBar::RightSide }) {
						if (const auto* const button = tabButton(index, side); button != nullptr && button->isVisible()) {
							if (side == QTabBar::LeftSide) {
								left = std::max(left, button->geometry().right() + 6);
							} else {
								right = std::min(right, button->geometry().left() - 6);
							}
						}
					}
					const auto glyph   = tabIcon(index);
					const auto room    = std::max(0, right - left + 1 - (glyph.isNull() ? 0 : 22));
					const auto metrics = fontMetrics();
					const auto words   = metrics.elidedText(tabText(index), elideMode(), room);
					const auto wide    = metrics.horizontalAdvance(words) + (glyph.isNull() ? 0 : 22);
					auto       x       = left + std::max(0, (right - left + 1 - wide) / 2);
					const auto ink     = colours.color(front ? QPalette::Text : QPalette::PlaceholderText);
					if (!glyph.isNull()) {
						// The glyph is a one-colour mark in its words' ink.
						const auto scale = devicePixelRatioF();
						auto       mark  = glyph.pixmap(QSize{ 16, 16 }, scale, isEnabled() ? QIcon::Normal : QIcon::Disabled);
						{
							auto tint = QPainter{ &mark };
							tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
							tint.fillRect(QRect{ QPoint{ 0, 0 }, mark.deviceIndependentSize().toSize() }, ink);
						}
						painter.drawPixmap(QPoint{ x, box.top() + (box.height() - 16) / 2 }, mark);
						x += 22;
					}
					painter.setFont(font());
					painter.setPen(ink);
					painter.drawText(QRect{ x, box.top(), std::max(0, right - x + 1), box.height() }, Qt::AlignLeft | Qt::AlignVCenter, words);
					if (front && hasFocus()) {
						painter.setPen(QPen{ focus_ring_colour(colours, QPalette::Base), focus_ring_width });
						painter.setBrush(Qt::NoBrush);
						painter.drawRect(QRectF{ box }.adjusted(1.5, 1.5, -1.5, -1.5));
					}
				}
			}
		};
		/// Look ask-v007 (owner: "I think we need a different icon for the tab
		/// header, because that one reaads as though this report is going to
		/// do something with the agent. It should read as this is a report not
		/// a file."): a report's tab wears a page with a folded corner and
		/// lines of text, in the tab's ink, not the agent's sparkle.
		[[nodiscard]] auto report_glyph(const QPalette& aPalette) -> QIcon
		{
			auto icon = QIcon{ };
			for (const auto mode : { QIcon::Normal, QIcon::Disabled }) {
				auto pixmap = QPixmap{ 32, 32 };
				pixmap.setDevicePixelRatio(2.0);
				pixmap.fill(Qt::transparent);
				auto painter = QPainter{ &pixmap };
				painter.setRenderHint(QPainter::Antialiasing, true);
				auto ink = aPalette.color(mode == QIcon::Normal ? QPalette::Active : QPalette::Disabled, QPalette::WindowText);
				ink.setAlphaF(0.8F);
				painter.setPen(QPen{ ink, 1.1, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin });
				auto page = QPainterPath{ };
				page.moveTo(3.5, 1.5);
				page.lineTo(9.5, 1.5);
				page.lineTo(12.5, 4.5);
				page.lineTo(12.5, 14.5);
				page.lineTo(3.5, 14.5);
				page.closeSubpath();
				painter.drawPath(page);
				painter.drawLine(QPointF{ 9.5, 1.5 }, QPointF{ 9.5, 4.5 });
				painter.drawLine(QPointF{ 9.5, 4.5 }, QPointF{ 12.5, 4.5 });
				// The report's lines: a heading and two of text.
				painter.drawLine(QPointF{ 5.5, 7.0 }, QPointF{ 9.0, 7.0 });
				painter.drawLine(QPointF{ 5.5, 9.5 }, QPointF{ 10.5, 9.5 });
				painter.drawLine(QPointF{ 5.5, 12.0 }, QPointF{ 10.5, 12.0 });
				painter.end();
				icon.addPixmap(pixmap, mode);
			}
			return icon;
		}

		constexpr int pill_padding = 6;
		constexpr int pill_height  = 16;
		constexpr int close_side   = 18;

		/// \brief [[BPR-2639]]. A tab's close control: a cross the strip
		/// draws itself, on every tab, at rest as under the pointer.
		///
		/// \details The owner, of Feedback's report: "I can't even figure out
		/// how to close it." The strip had left the control to the platform's
		/// style. macOS draws a document tab's close button only while the
		/// pointer is over that tab, and in the system appearance's colours
		/// rather than the theme's ([[BPR-2211]]), so a tab at rest showed no
		/// way to close it. This one is drawn in the tab's own ink: the words'
		/// ink on the tab in front, the quiet ink on a tab behind, with a
		/// wash under the pointer. The keyboard closes the active tab with
		/// the window's Close Tab, so it is not a stop of its own.
		class tab_close_button final : public QAbstractButton
		{
		public:
			tab_close_button(const QWidget& aGround, const bool aFront, QWidget* aParent)
				: QAbstractButton{ aParent }
				, Ground{ &aGround }
				, Front{ aFront }
			{
				setObjectName(QStringLiteral("documentTabCloseButton"));
				setFocusPolicy(Qt::NoFocus);
				setAttribute(Qt::WA_Hover, true);
				setCursor(Qt::ArrowCursor);
				setFixedSize(close_side, close_side);
			}

			[[nodiscard]] auto sizeHint() const -> QSize override { return { close_side, close_side }; }

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				const auto& colours = Ground->palette();
				auto        painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto over = underMouse() || isDown();
				auto       ink  = colours.color(Front || over ? QPalette::Text : QPalette::PlaceholderText);
				if (over) {
					auto wash = colours.color(QPalette::Text);
					wash.setAlphaF(isDown() ? 0.22F : 0.13F);
					painter.setPen(Qt::NoPen);
					painter.setBrush(wash);
					painter.drawRoundedRect(QRectF{ rect() }.adjusted(1.0, 1.0, -1.0, -1.0), 4.0, 4.0);
				} else if (Front) {
					// At rest it is a mark beside the name, not louder than it.
					ink.setAlphaF(0.78F);
				}
				painter.setPen(QPen{ ink, 1.4, Qt::SolidLine, Qt::RoundCap });
				const auto     centre = QRectF{ rect() }.center();
				constexpr auto reach  = 3.4;
				painter.drawLine(centre + QPointF{ -reach, -reach }, centre + QPointF{ reach, reach });
				painter.drawLine(centre + QPointF{ reach, -reach }, centre + QPointF{ -reach, reach });
			}

		private:
			const QWidget* Ground;
			bool           Front;
		};

		/// \brief A tab's own pair, in a pill beside its name.
		class pair_pill final : public QWidget
		{
		public:
			pair_pill(QString aText, QWidget* aParent)
				: QWidget{ aParent }
				, Text{ std::move(aText) }
			{
				setObjectName(QStringLiteral("documentTabPairPill"));
				setAttribute(Qt::WA_TransparentForMouseEvents, true);
				setFocusPolicy(Qt::NoFocus);
				setFixedSize(sizeHint());
			}

			[[nodiscard]] auto text() const -> const QString&
			{
				return Text;
			}

			[[nodiscard]] auto sizeHint() const -> QSize override
			{
				auto small = font();
				small.setPointSizeF(small.pointSizeF() * 0.85);
				small.setBold(true);
				return QSize{ QFontMetrics{ small }.horizontalAdvance(Text) + (2 * pill_padding) + 4, pill_height };
			}

		protected:
			void paintEvent(QPaintEvent* aEvent) override
			{
				static_cast<void>(aEvent);
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				painter.setPen(Qt::NoPen);
				painter.setBrush(palette().color(QPalette::Active, QPalette::Highlight));
				const auto box = QRectF{ 2.0, 0.5, static_cast<qreal>(width()) - 2.5, static_cast<qreal>(height()) - 1.0 };
				painter.drawRoundedRect(box, box.height() / 2.0, box.height() / 2.0);
				auto small = font();
				small.setPointSizeF(small.pointSizeF() * 0.85);
				small.setBold(true);
				painter.setFont(small);
				painter.setPen(palette().color(QPalette::Active, QPalette::HighlightedText));
				painter.drawText(box, Qt::AlignCenter | Qt::TextSingleLine, Text);
			}

		private:
			QString Text;
		};

		/// \brief One line of status, elided at the right to the room it has;
		/// the whole sentence is its tooltip and description.
		class status_line final : public QLabel
		{
		public:
			explicit status_line(QWidget* aParent)
				: QLabel{ aParent }
			{
				setObjectName(QStringLiteral("documentTabStatus"));
				setAccessibleName(QStringLiteral("Comparison status"));
				setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);
				setForegroundRole(QPalette::PlaceholderText);
				setTextFormat(Qt::PlainText);
			}

			[[nodiscard]] auto minimumSizeHint() const -> QSize override
			{
				// [[BPR-1197]]. Even beside a collapsed tab with its own pair,
				// leave room for an ellipsis and a target for the full tooltip.
				return { fontMetrics().horizontalAdvance(QStringLiteral("…")) + 14, fontMetrics().height() };
			}

		protected:
			void paintEvent(QPaintEvent* aEvent) override
			{
				static_cast<void>(aEvent);
				auto painter = QPainter{ this };
				painter.setPen(palette().color(QPalette::Active, foregroundRole()));
				const auto room = contentsRect().adjusted(6, 0, -8, 0);
				painter.drawText(room, Qt::AlignRight | Qt::AlignVCenter | Qt::TextSingleLine,
								 fontMetrics().elidedText(text(), Qt::ElideRight, std::max(1, room.width())));
			}
		};

		[[nodiscard]] auto state_words(const core::document_tab_view_state aState) -> QString
		{
			switch (aState) {
			case core::document_tab_view_state::loading:
				return QStringLiteral("Loading");
			case core::document_tab_view_state::unavailable:
				return QStringLiteral("Unavailable: its file or its comparison is gone");
			case core::document_tab_view_state::idle:
			case core::document_tab_view_state::ready:
				break;
			}
			return { };
		}
	} // namespace

	document_tab_strip::document_tab_strip(QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("documentTabStrip"));
		setAccessibleName(QStringLiteral("Document tabs"));
		setAccessibleDescription(QStringLiteral(
			"One tab per file, comparison and reading position. Ctrl+Tab and "
			"Ctrl+Shift+Tab move between them; the close key closes the active one"));
		setFixedHeight(height_pixels);
		setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
		setBackgroundRole(QPalette::Window);
		setAutoFillBackground(true);

		auto* const layout = new QHBoxLayout{ this };
		layout->setContentsMargins(0, 0, 0, 0);
		layout->setSpacing(0);

		Scroll = new QScrollArea{ this };
		Scroll->setObjectName(QStringLiteral("documentTabScroll"));
		Scroll->setFrameShape(QFrame::NoFrame);
		Scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		Scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		Scroll->setWidgetResizable(false);
		Scroll->setFocusPolicy(Qt::NoFocus);
		Scroll->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
		Scroll->setFixedHeight(height_pixels);
		Scroll->viewport()->installEventFilter(this);
		connect(Scroll->horizontalScrollBar(), &QScrollBar::rangeChanged, this, [this] { if (Bar) { reveal_active(); } });
		auto* const bar = new equal_tab_bar{ Scroll };
		bar->Ground     = this;
		Bar             = bar;
		Bar->installEventFilter(this);
		Bar->setObjectName(QStringLiteral("documentTabBar"));
		Bar->setAccessibleName(QStringLiteral("Document tabs"));
		Bar->setAccessibleDescription(QStringLiteral(
			"This window's tabs: each a file, a comparison and a reading position. "
			"The arrow keys choose one; its menu duplicates, closes, changes its comparison or copies its path"));
		Bar->setDocumentMode(true);
		// [[BPR-2639]]. Each tab's close control is the strip's own
		// (`tab_close_button`), on the side the platform closes a tab from.
		Bar->setTabsClosable(false);
		Bar->setExpanding(false);
		Bar->setUsesScrollButtons(false);
		Bar->setElideMode(Qt::ElideLeft);
		Bar->setDrawBase(false);
		Bar->setMovable(false);
		Bar->setFocusPolicy(Qt::StrongFocus);
		Bar->setContextMenuPolicy(Qt::CustomContextMenu);
		Scroll->setWidget(Bar);
		layout->addWidget(Scroll, 1);

		NewTab = new quiet_tool_button{ this };
		NewTab->setObjectName(QStringLiteral("documentTabNew"));
		NewTab->setAutoRaise(true);
		NewTab->setText(QStringLiteral("+"));
		NewTab->setFocusPolicy(Qt::StrongFocus);
		NewTab->setAccessibleName(QStringLiteral("New tab"));
		NewTab->setAccessibleDescription(QStringLiteral("Opens the active tab's file and comparison in a tab of its own"));
		NewTab->setToolTip(QStringLiteral("New tab: this file and comparison, in a tab of its own"));
		NewTab->setEnabled(false);

		Status = new status_line{ this };
		Status->hide();
		layout->addWidget(Status);
		layout->addWidget(NewTab);
		setMinimumWidth(minimumSizeHint().width());

		connect(Bar, &QTabBar::currentChanged, this, [this](const int aIndex) {
			if (Rebuilding) {
				return;
			}
			if (const auto tab = tab_at(aIndex); tab.has_value()) {
				send(core::activate_tab_intent{ .Tab = *tab });
				reveal_active();
			}
		});
		connect(Bar, &QTabBar::tabCloseRequested, this, [this](const int aIndex) {
			if (const auto tab = tab_at(aIndex); tab.has_value()) {
				send(core::close_tab_intent{ .Tab = *tab });
			}
		});
		connect(Bar, &QWidget::customContextMenuRequested, this, [this](const QPoint& aAt) { open_tab_menu(aAt); });
		connect(NewTab, &QToolButton::clicked, this, [this] {
			if (const auto* const current = active(); current != nullptr) {
				send(core::duplicate_tab_intent{ .Tab = current->Id });
				Bar->setFocus(Qt::OtherFocusReason);
			}
		});
	}

	void document_tab_strip::set_dispatch(document_tab_dispatch aDispatch)
	{
		Dispatch = std::move(aDispatch);
	}

	void document_tab_strip::set_minimum_tab_width(const int aWidth)
	{
		MinimumTab = std::max(48, aWidth);
		setMinimumWidth(minimumSizeHint().width());
		layout_tabs();
	}

	void document_tab_strip::present(std::vector<document_tab_presentation> aTabs)
	{
		if (aTabs == Tabs) {
			return;
		}
		Tabs = std::move(aTabs);
		rebuild();
	}

	void document_tab_strip::set_status(const QString& aText, const bool aNotable)
	{
		Status->setText(aText);
		Status->setToolTip(aText);
		Status->setAccessibleDescription(aText);
		Status->setVisible(aNotable && !aText.isEmpty());
		Status->update();
		layout_tabs();
	}

	auto document_tab_strip::tabs() const noexcept -> const std::vector<document_tab_presentation>&
	{
		return Tabs;
	}

	auto document_tab_strip::tab_bar() const noexcept -> QTabBar*
	{
		return Bar;
	}

	auto document_tab_strip::scroll_area() const noexcept -> QScrollArea* { return Scroll; }

	auto document_tab_strip::new_tab_button() const noexcept -> QToolButton*
	{
		return NewTab;
	}

	auto document_tab_strip::status_label() const noexcept -> QLabel*
	{
		return Status;
	}

	auto document_tab_strip::tab_at(const int aIndex) const -> std::optional<core::document_tab_id>
	{
		if (aIndex < 0 || static_cast<std::size_t>(aIndex) >= Shown.size()) {
			return std::nullopt;
		}
		return Shown[static_cast<std::size_t>(aIndex)];
	}

	auto document_tab_strip::index_of(const core::document_tab_id aTab) const -> std::optional<int>
	{
		const auto found = std::ranges::find(Shown, aTab);
		return found == Shown.end() ? std::nullopt : std::optional{ static_cast<int>(std::distance(Shown.begin(), found)) };
	}

	auto document_tab_strip::close_button_of(const core::document_tab_id aTab) const -> QAbstractButton*
	{
		const auto index = index_of(aTab);
		if (!index) {
			return nullptr;
		}
		for (const auto side : { QTabBar::LeftSide, QTabBar::RightSide }) {
			if (auto* const button = qobject_cast<QAbstractButton*>(Bar->tabButton(*index, side)); button != nullptr && button->objectName() == QStringLiteral("documentTabCloseButton")) {
				return button;
			}
		}
		return nullptr;
	}

	auto document_tab_strip::make_tab_menu(const core::document_tab_id aTab, QWidget* const aParent) -> QMenu*
	{
		const auto found = std::ranges::find(Tabs, aTab, &document_tab_presentation::Id);
		if (found == Tabs.end()) {
			return nullptr;
		}
		const auto& tab  = *found;
		auto*       menu = new QMenu{ aParent };
		menu->setObjectName(QStringLiteral("documentTabMenu"));
		const auto add = [this, menu](const QString& aText, const char* aName, core::document_tab_intent aIntent, const bool aEnabled) {
			auto* const action = menu->addAction(aText);
			action->setObjectName(QString::fromLatin1(aName));
			action->setEnabled(aEnabled);
			connect(action, &QAction::triggered, this, [this, intent = std::move(aIntent)] { send(intent); });
			return action;
		};
		if (tab.Report) {
			add(QStringLiteral("Close Report"), "documentTabClose", core::close_tab_intent{ .Tab = tab.Id }, true);
			return menu;
		}
		if (tab.Tour) {
			add(QStringLiteral("Close Tour"), "documentTabClose", core::close_tab_intent{ .Tab = tab.Id }, true);
			return menu;
		}
		if (tab.Local) {
			// [[BPR-2642]]. A local draft shows one file and has no
			// comparison to choose: the tab closes, and names its path.
			add(QStringLiteral("Close Tab"), "documentTabClose", core::close_tab_intent{ .Tab = tab.Id }, true);
			if (!tab.Path.isEmpty()) {
				menu->addSeparator();
				add_copy_relative_path_action(*menu, tab.Path, QStringLiteral("documentTabCopyRelativePath"));
				// [[BPR-2673]]. The window's own actions for the file on disk
				// (its reveal), beside its path.
				if (MenuExtension) {
					MenuExtension(tab, *menu);
				}
			}
			return menu;
		}
		add(QStringLiteral("Duplicate Tab"), "documentTabDuplicate", core::duplicate_tab_intent{ .Tab = tab.Id }, true);
		add(QStringLiteral("Close Tab"), "documentTabClose", core::close_tab_intent{ .Tab = tab.Id }, true);
		add(QStringLiteral("Close Other Tabs"), "documentTabCloseOthers", core::close_other_tabs_intent{ .Tab = tab.Id }, Tabs.size() > 1U);
		menu->addSeparator();
		add(QStringLiteral("Use the Window's Comparison"), "documentTabReturnToWindow",
			core::return_tab_to_window_comparison_intent{ .Tab = tab.Id }, tab.OwnComparison);
		add(QStringLiteral("Make New Tabs Use This Comparison"), "documentTabMakeWindow",
			core::make_tab_comparison_window_intent{ .Tab = tab.Id }, tab.OwnComparison);
		// [[BPR-2287]]. The tab's file path, from the repository root.
		if (!tab.Path.isEmpty()) {
			menu->addSeparator();
			add_copy_relative_path_action(*menu, tab.Path, QStringLiteral("documentTabCopyRelativePath"));
		}
		if (MenuExtension) {
			menu->addSeparator();
			MenuExtension(tab, *menu);
		}
		return menu;
	}

	void document_tab_strip::add_trailing_control(QWidget* const aControl)
	{
		auto* const row = qobject_cast<QHBoxLayout*>(layout());
		if (aControl == nullptr || row == nullptr) {
			return;
		}
		aControl->setParent(this);
		row->insertWidget(row->indexOf(NewTab), aControl);
	}

	void document_tab_strip::set_active_tab_control(QWidget* const aControl)
	{
		ActiveControl = aControl;
		if (ActiveControl != nullptr) {
			ActiveControl->setParent(this);
			ActiveControl->hide();
		}
		rebuild();
	}

	void document_tab_strip::offer_active_tab_control(const bool aOffered)
	{
		if (ActiveOffered != aOffered) {
			ActiveOffered = aOffered;
			rebuild();
		}
	}

	auto document_tab_strip::sizeHint() const -> QSize
	{
		return QSize{ 240, height_pixels };
	}

	auto document_tab_strip::minimumSizeHint() const -> QSize
	{
		// [[BPR-1251]]. Activating a tab brings all of it into view, so the
		// strip keeps room for one tab at its minimum beside the plus. The
		// strip's horizontal policy is Ignored, which makes a layout read the
		// explicit minimum width, so this is also what the strip sets.
		// RFC-BPR-0117. A holder's trailing control (Explain this file) is not
		// counted: the strip's minimum is what the window's layout was built
		// around, and the tabs scroll sooner instead.
		return QSize{ MinimumTab + (NewTab != nullptr ? NewTab->sizeHint().width() : 0), height_pixels };
	}

	void document_tab_strip::resizeEvent(QResizeEvent* const aEvent)
	{
		QWidget::resizeEvent(aEvent);
		layout_tabs();
	}

	void document_tab_strip::changeEvent(QEvent* const aEvent)
	{
		QWidget::changeEvent(aEvent);
		// The Agent accent is set on a control, not inherited: a trailing run
		// control (Explain this file) wears a changed accent again here.
		if (aEvent->type() == QEvent::PaletteChange || aEvent->type() == QEvent::ApplicationPaletteChange || aEvent->type() == QEvent::ThemeChange) {
			repaint_glyphs();
			for (auto* const control : findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
				if (agent_run_control(*control)) {
					wear_agent_accent(*control, palette());
				}
			}
		}
		if (Bar != nullptr && (aEvent->type() == QEvent::FontChange || aEvent->type() == QEvent::ApplicationFontChange || aEvent->type() == QEvent::StyleChange)) {
			setMinimumWidth(minimumSizeHint().width());
			rebuild();
		}
	}

	void document_tab_strip::repaint_glyphs()
	{
		if (Bar == nullptr) {
			return;
		}
		// [[BPR-2211]]. The tabs wear this strip's palette: drawn again.
		Bar->update();
		const auto glyph = report_glyph(palette());
		const auto route = drawer_icon(drawer_glyph::tour, palette());
		for (auto index = 0; index < Bar->count(); ++index) {
			if (Bar->tabData(index).toString() == QStringLiteral("report")) {
				Bar->setTabIcon(index, glyph);
			} else if (Bar->tabData(index).toString() == QStringLiteral("tour")) {
				Bar->setTabIcon(index, route);
			}
		}
	}

	void document_tab_strip::layout_tabs()
	{
		if (!Scroll || !Bar || Rebuilding) {
			return;
		}
		Status->setMaximumWidth(std::max(24, width() / 3));
		auto*      bar  = static_cast<equal_tab_bar*>(Bar);
		const auto room = std::max(0, Scroll->viewport()->width());
		bar->Room       = room;
		bar->Minimum    = MinimumTab;
		bar->setFixedSize(std::max(room, bar->count() * MinimumTab), height_pixels);
		bar->setExpanding(true);
		bar->updateGeometry();
		reveal_active();
	}
	void document_tab_strip::reveal_active()
	{
		const auto rect = Bar->tabRect(Bar->currentIndex());
		if (!rect.isValid()) {
			return;
		}
		auto* scroll = Scroll->horizontalScrollBar();
		if (rect.left() < scroll->value()) {
			scroll->setValue(rect.left());
		} else if (rect.right() >= scroll->value() + Scroll->viewport()->width()) {
			scroll->setValue(rect.right() + 1 - Scroll->viewport()->width());
		}
	}
	bool document_tab_strip::eventFilter(QObject* aObject, QEvent* aEvent)
	{
		if (aEvent->type() == QEvent::Wheel && (aObject == Bar || aObject == Scroll->viewport())) {
			auto*      wheel  = static_cast<QWheelEvent*>(aEvent);
			const auto pixels = wheel->pixelDelta();
			const auto angle  = wheel->angleDelta();
			const auto delta  = !pixels.isNull() ? (pixels.x() != 0 ? pixels.x() : pixels.y())
												 : (angle.x() != 0 ? angle.x() : angle.y());
			auto*      scroll = Scroll->horizontalScrollBar();
			scroll->setValue(scroll->value() - delta);
			wheel->accept();
			return true;
		}
		if (aObject == Scroll->viewport() && aEvent->type() == QEvent::Resize) {
			layout_tabs();
		}
		// Owner, look report-keeps-v001 ("the report glyph is unreadable on
		// dark theme"): the glyph is a picture drawn in the tab's ink, so it
		// is drawn again whenever the tabs' palette or theme changes; drawn
		// once, it kept the light theme's near-black on the dark strip. Its
		// ink is the strip's: on macOS the style gives the tab bar a palette
		// of its own that a theme change does not reach.
		if (aObject == Bar
			&& (aEvent->type() == QEvent::PaletteChange || aEvent->type() == QEvent::ApplicationPaletteChange || aEvent->type() == QEvent::StyleChange
				|| aEvent->type() == QEvent::ThemeChange)) {
			repaint_glyphs();
		}
		return QWidget::eventFilter(aObject, aEvent);
	}

	auto document_tab_strip::active() const -> const document_tab_presentation*
	{
		const auto found = std::ranges::find(Tabs, true, &document_tab_presentation::Active);
		return found == Tabs.end() ? nullptr : &*found;
	}

	void document_tab_strip::send(const core::document_tab_intent& aIntent) const
	{
		if (Dispatch) {
			Dispatch(aIntent);
		}
	}

	void document_tab_strip::rebuild()
	{
		Rebuilding = true;
		{
			const QSignalBlocker blocker{ Bar };
			// The active tab's control leaves its tab before the tabs go:
			// their buttons go with them.
			if (ActiveControl != nullptr) {
				ActiveControl->hide();
				ActiveControl->setParent(this);
			}
			while (Bar->count() > 0) {
				Bar->removeTab(0);
			}
			Shown.clear();
			const auto pillSide  = static_cast<QTabBar::ButtonPosition>(
									   Bar->style()->styleHint(QStyle::SH_TabBar_CloseButtonPosition, nullptr, Bar))
					== QTabBar::LeftSide
				? QTabBar::RightSide
				: QTabBar::LeftSide;
			const auto closeSide = pillSide == QTabBar::LeftSide ? QTabBar::RightSide : QTabBar::LeftSide;
			auto       current   = -1;
			for (const auto& tab : Tabs) {
				const auto state = state_words(tab.State);
				const auto label = tab.State == core::document_tab_view_state::unavailable
					? QStringLiteral("%1 (unavailable)").arg(tab.Name)
					: tab.Name;
				// docs/design/report-card-v4, defect 4: a report's title is cut
				// at its end, its glyph kept; a path keeps its end (its name).
				// RFC-BPR-0133. The tour's tab wears the drawer's route glyph
				// where a report's has its page.
				const auto document   = tab.Report || tab.Tour;
				const auto shownLabel = document ? Bar->fontMetrics().elidedText(label, Qt::ElideRight, std::max(40, MinimumTab - 72)) : label;
				const auto index      = tab.Report ? Bar->addTab(report_glyph(palette()), shownLabel) : tab.Tour ? Bar->addTab(drawer_icon(drawer_glyph::tour, palette()), shownLabel)
																												 : Bar->addTab(shownLabel);
				if (tab.Report) {
					Bar->setTabData(index, QStringLiteral("report"));
				} else if (tab.Tour) {
					Bar->setTabData(index, QStringLiteral("tour"));
				}
				auto tip = tab.Report ? QStringLiteral("Agent's report: %1").arg(tab.Name) : tab.Tour ? QStringLiteral("%1: the pull request's tour, where you write it").arg(tab.Name)
																									  : tab.Path;
				if (!tab.Pair.isEmpty()) {
					tip.append(QStringLiteral("\n%1 %2").arg(tab.OwnComparison ? QStringLiteral("Its own comparison:") : QStringLiteral("The window's comparison:"), tab.Pair));
				}
				if (!state.isEmpty()) {
					tip.append(QStringLiteral("\n%1").arg(state));
				}
				Bar->setTabToolTip(index, tip);
				auto accessible = tab.Report ? QStringLiteral("Agent's report: %1").arg(tab.Name) : tab.Tour ? QStringLiteral("%1, the pull request's tour").arg(tab.Name)
																											 : tab.Name;
				if (tab.OwnComparison && !tab.Pair.isEmpty()) {
					accessible.append(QStringLiteral(", comparing %1").arg(tab.Pair));
				}
				if (!state.isEmpty()) {
					accessible.append(QStringLiteral(", %1").arg(state.toLower()));
				}
				Bar->setAccessibleTabName(index, accessible);
				const auto pill    = tab.OwnComparison && !tab.OwnPair.isEmpty();
				const auto control = tab.Active && !document && ActiveControl != nullptr && ActiveOffered;
				if (control) {
					auto* const holder = new QWidget{ Bar };
					holder->setObjectName(QStringLiteral("documentTabActiveControls"));
					auto* const row = new QHBoxLayout{ holder };
					row->setContentsMargins(0, 0, 0, 0);
					row->setSpacing(4);
					if (pill) {
						row->addWidget(new pair_pill{ tab.OwnPair, holder });
					}
					ActiveControl->setParent(holder);
					row->addWidget(ActiveControl);
					ActiveControl->show();
					Bar->setTabButton(index, pillSide, holder);
				} else if (pill) {
					Bar->setTabButton(index, pillSide, new pair_pill{ tab.OwnPair, Bar });
				}
				// [[BPR-2639]]. Every tab's close control, a file's, a report's
				// and the tour's alike, shown at rest.
				{
					auto* const close = new tab_close_button{ *this, tab.Active, Bar };
					const auto  what  = tab.Tour ? QStringLiteral("Close tour") : tab.Report ? QStringLiteral("Close report")
																							 : QStringLiteral("Close tab");
					close->setToolTip(what);
					close->setAccessibleName(QStringLiteral("Close %1").arg(tab.Name));
					close->setProperty("bprDocumentTab", QVariant::fromValue<qulonglong>(tab.Id.value()));
					connect(close, &QAbstractButton::clicked, this, [this, id = tab.Id] { send(core::close_tab_intent{ .Tab = id }); });
					Bar->setTabButton(index, closeSide, close);
				}
				Shown.push_back(tab.Id);
				if (tab.Active) {
					current = index;
				}
			}
			if (current >= 0) {
				Bar->setCurrentIndex(current);
			}
		}
		// A local draft's file has no second view to open beside it.
		NewTab->setEnabled(active() != nullptr && !active()->Local);
		Rebuilding = false;
		layout_tabs();
		updateGeometry();
	}

	void document_tab_strip::open_tab_menu(const QPoint& aAt)
	{
		const auto tab = tab_at(Bar->tabAt(aAt));
		if (!tab.has_value()) {
			return;
		}
		// [[BPR-1034]]. A heap menu that deletes itself on close, opened with
		// popup(): anything that destroys the window while it is open takes
		// the menu with it, and no frame here waits for it.
		auto* const menu = make_tab_menu(*tab, this);
		if (menu == nullptr) {
			return;
		}
		menu->setAttribute(Qt::WA_DeleteOnClose);
		menu->popup(Bar->mapToGlobal(aAt));
	}

} // namespace bpr::qt
