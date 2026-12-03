#include "bpr/qt/chat_header_view.hpp"

#include "conversation_glyphs.hpp"
#include "pull_request_overview_support.hpp"
#include "side_chat_parts.hpp"

#include "bpr/qt/drawer_parts.hpp"
#include "bpr/qt/keyboard_shortcuts.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/quiet_tool_button.hpp"

#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QResizeEvent>
#include <QShortcut>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace bpr::qt {
	namespace {
		[[nodiscard]] auto heading(QLabel* const aLabel) -> eliding_heading& { return *static_cast<eliding_heading*>(aLabel); }
	}

	chat_header_view::chat_header_view(const names& aNames, QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(aNames.Row);
		Row = new QHBoxLayout{ this };
		Row->setContentsMargins(0, 0, 0, 0);
		Row->setSpacing(4);

		// What the chat is about, and where: one line each, each ending in
		// an ellipsis where the row is narrow (owner, attended review
		// 2026-11-24, of a title wrapped over five lines: "Those buttons are
		// unreadable and thats not even the narrowest width").
		auto* const about = new QVBoxLayout{ };
		about->setContentsMargins(0, 0, 0, 0);
		about->setSpacing(1);
		Subject = new eliding_heading{ this };
		Subject->setObjectName(aNames.Subject);
		Subject->setTextFormat(Qt::PlainText);
		Subject->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		auto heavy = Subject->font();
		heavy.setWeight(QFont::DemiBold);
		Subject->setFont(heavy);
		Place = new eliding_heading{ this };
		Place->setObjectName(aNames.Place);
		Place->setTextFormat(Qt::PlainText);
		Place->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		side_chat::quiet(side_chat::small(Place));
		Place->hide();
		about->addWidget(Subject);
		about->addWidget(Place);
		Row->addLayout(about, 1);

		Show = new quiet_push_button{ tr("Show"), this };
		Show->setObjectName(aNames.Show);
		Show->setFlat(true);
		Show->setFocusPolicy(Qt::TabFocus);
		Show->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
		Show->hide();
		Row->addWidget(Show, 0, Qt::AlignTop);

		History = make_drawer_tool(this, drawer_icon(drawer_glyph::history, palette()), tr("History"), aNames.History);
		History->hide();
		Copy = make_drawer_tool(this, drawer_icon(drawer_glyph::copy, palette()), tr("Copy conversation"), aNames.Copy);
		Copy->setFocusPolicy(Qt::TabFocus);
		Copy->hide();
		Close = make_drawer_tool(this, drawer_icon(drawer_glyph::close, palette()), tr("Close the chat"), aNames.Close);
		Close->setFocusPolicy(Qt::TabFocus);
		Close->hide();
		// Expand: the app's Expand glyph (the review sheet's Expand to a
		// page, the Tour tab's Expand to the tour page), and its Restore.
		Expand = make_drawer_tool(this, conversation_icon(conversation_glyph::maximize, palette()), tr("Expand the chat"), aNames.Expand);
		Expand->setFocusPolicy(Qt::TabFocus);
		Expand->hide();
		Row->addWidget(History, 0, Qt::AlignTop);
		Row->addWidget(Copy, 0, Qt::AlignTop);
		Row->addWidget(Expand, 0, Qt::AlignTop);
		Row->addWidget(Close, 0, Qt::AlignTop);
		// The keys act wherever the keyboard is in the chat this row heads,
		// and nowhere else: the drafts bind the same Maximize key in theirs.
		auto* const chat = aParent != nullptr ? aParent : static_cast<QWidget*>(this);
		ExpandKey        = new QShortcut{ shortcut_key(shortcut_command::expand_chat), chat };
		ExpandKey->setObjectName(aNames.Expand + QStringLiteral("Key"));
		ExpandKey->setContext(Qt::WidgetWithChildrenShortcut);
		ExpandKey->setEnabled(false);
		RestoreKey = new QShortcut{ shortcut_key(shortcut_command::restore_chat), chat };
		RestoreKey->setObjectName(aNames.Expand + QStringLiteral("Escape"));
		RestoreKey->setContext(Qt::WidgetWithChildrenShortcut);
		RestoreKey->setEnabled(false);
		connect(Expand, &QToolButton::clicked, this, [this] { send_expansion(core::chat_expansion_gesture::toggle); });
		connect(ExpandKey, &QShortcut::activated, this, [this] { send_expansion(core::chat_expansion_gesture::toggle); });
		connect(RestoreKey, &QShortcut::activated, this, [this] { send_expansion(core::chat_expansion_gesture::restore); });

		connect(Show, &QPushButton::clicked, this, [this] {
			// Show goes to the code: an expanded chat steps back from it first.
			if (Header.Expansion == core::chat_expansion_offer::restore) {
				send_expansion(core::chat_expansion_gesture::reveal_code);
			}
			if (Dispatch.Show) {
				Dispatch.Show();
			}
		});
		connect(Copy, &QToolButton::clicked, this, [this] {
			if (Dispatch.CopyConversation) {
				Dispatch.CopyConversation();
			}
		});
		connect(Close, &QToolButton::clicked, this, [this] {
			if (Dispatch.Close) {
				Dispatch.Close();
			}
		});
		present(core::chat_header{ });
	}

	void chat_header_view::set_dispatch(dispatch aDispatch) { Dispatch = std::move(aDispatch); }

	void chat_header_view::set_expansion_dispatch(std::function<void(core::chat_expansion_gesture)> aDispatch) { ExpansionDispatch = std::move(aDispatch); }

	void chat_header_view::send_expansion(const core::chat_expansion_gesture aGesture) const
	{
		if (ExpansionDispatch && Header.Expansion != core::chat_expansion_offer::none) {
			ExpansionDispatch(aGesture);
		}
	}

	void chat_header_view::set_measured_body(QWidget* const aBody)
	{
		if (Body != nullptr) {
			Body->removeEventFilter(this);
		}
		Body = aBody;
		if (Body != nullptr && Body->layout() != nullptr) {
			BodyMargins = Body->layout()->contentsMargins();
			Body->installEventFilter(this);
		}
		measure_body();
	}

	auto chat_header_view::readable_measure(const QWidget& aBody) -> int { return std::max(560, aBody.fontMetrics().averageCharWidth() * 100); }

	void chat_header_view::measure_body()
	{
		if (Body == nullptr || Body->layout() == nullptr) {
			return;
		}
		// Expanded, the transcript and the question field keep a line a
		// person can read, centred under the row; at its own width the
		// column keeps the margins it was built with, and nothing moves.
		const auto room = Body->width() - BodyMargins.left() - BodyMargins.right();
		const auto side = Header.Expansion == core::chat_expansion_offer::restore ? std::max(0, (room - readable_measure(*Body)) / 2) : 0;
		const auto want = QMargins{ BodyMargins.left() + side, BodyMargins.top(), BodyMargins.right() + side, BodyMargins.bottom() };
		if (Body->layout()->contentsMargins() != want) {
			Body->layout()->setContentsMargins(want);
		}
	}

	auto chat_header_view::eventFilter(QObject* const aWatched, QEvent* const aEvent) -> bool
	{
		if (aWatched == Body && (aEvent->type() == QEvent::Resize || aEvent->type() == QEvent::FontChange || aEvent->type() == QEvent::StyleChange)) {
			measure_body();
		}
		return QWidget::eventFilter(aWatched, aEvent);
	}

	void chat_header_view::set_tips(const tips& aTips)
	{
		Tips = aTips;
		Show->setToolTip(Tips.Show);
		Close->setToolTip(Tips.Close.isEmpty() ? tr("Close the chat") : Tips.Close);
	}

	void chat_header_view::present(const core::chat_header& aHeader)
	{
		using action = core::chat_header_action;
		if (Presented && Header == aHeader) {
			return;
		}
		Presented = true;
		Header    = aHeader;
		heading(Subject).present(QString::fromStdString(Header.Title), QString::fromStdString(Header.TitleNote));
		heading(Place).present(QString::fromStdString(Header.Place), QString{ });
		Place->setVisible(!Header.Place.empty());

		// Core's choice of the row's tools; none is shown or hidden by the
		// chat that wears the row.
		ShowWords = Header.Show == core::chat_show::in_code ? tr("Show in code") : tr("Show");
		Show->setVisible(Header.Show != core::chat_show::none);
		History->setVisible(Header.Tool == core::chat_header_tool::history && Header.offers(action::history));
		Copy->setVisible(Header.Tool == core::chat_header_tool::copy_conversation && Header.offers(action::copy_conversation));
		Close->setVisible(Header.Close);
		Expand->setVisible(Header.Expansion != core::chat_expansion_offer::none);
		ExpandKey->setEnabled(Header.Expansion != core::chat_expansion_offer::none);
		RestoreKey->setEnabled(Header.Expansion == core::chat_expansion_offer::restore);

		History->setToolTip(Header.offers(action::show_every_run) ? tr("History: this chat's sessions, New session and every run") : tr("History: this chat's sessions, and New session"));
		History->setAccessibleName(tr("History"));
		const auto copies = tr("Copy this conversation as text");
		Copy->setToolTip(Header.ToolNote.empty() ? copies : copies + QStringLiteral(". ") + QString::fromStdString(Header.ToolNote));
		Copy->setAccessibleName(tr("Copy conversation"));
		Close->setAccessibleName(tr("Close the chat"));
		const auto restores = Header.Expansion == core::chat_expansion_offer::restore;
		const auto key      = shortcut_key(shortcut_command::expand_chat).toString(QKeySequence::NativeText);
		Expand->setIcon(conversation_icon(restores ? conversation_glyph::minimize : conversation_glyph::maximize, palette()));
		Expand->setToolTip(restores ? tr("Restore the chat beside the code  %1 or Esc").arg(key) : tr("Expand the chat over the code  %1").arg(key));
		Expand->setAccessibleName(restores ? tr("Restore the chat") : tr("Expand the chat"));
		measure_body();
		fit();
	}

	auto chat_header_view::shown_title() const -> QString { return heading(Subject).shown_text(); }

	auto chat_header_view::title_cut() const -> bool { return heading(Subject).elided(); }

	void chat_header_view::repaint_glyphs()
	{
		History->setIcon(drawer_icon(drawer_glyph::history, palette()));
		Copy->setIcon(drawer_icon(drawer_glyph::copy, palette()));
		Close->setIcon(drawer_icon(drawer_glyph::close, palette()));
		Expand->setIcon(conversation_icon(Header.Expansion == core::chat_expansion_offer::restore ? conversation_glyph::minimize : conversation_glyph::maximize, palette()));
	}

	void chat_header_view::resizeEvent(QResizeEvent* const aEvent)
	{
		QWidget::resizeEvent(aEvent);
		fit();
	}

	void chat_header_view::changeEvent(QEvent* const aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (aEvent->type() == QEvent::PaletteChange && History != nullptr) {
			repaint_glyphs();
		}
	}

	void chat_header_view::fit()
	{
		// Show in code is said whole while the part beside it keeps room for
		// its number and a few words; in a narrower row it is Show, with the
		// whole of it in its tooltip. Nothing in the row is ever cut.
		Show->setText(ShowWords);
		if (Show->isHidden() || Header.Show != core::chat_show::in_code) {
			return;
		}
		auto tools = Show->sizeHint().width();
		for (const auto* const tool : { static_cast<const QWidget*>(History), static_cast<const QWidget*>(Copy), static_cast<const QWidget*>(Expand), static_cast<const QWidget*>(Close) }) {
			if (!tool->isHidden()) {
				tools += tool->sizeHint().width() + Row->spacing();
			}
		}
		const auto margins = Row->contentsMargins();
		const auto room    = width() - margins.left() - margins.right() - tools - Row->spacing();
		if (room < Subject->fontMetrics().horizontalAdvance(QStringLiteral("Stop 00, a few words…"))) {
			Show->setText(tr("Show"));
		}
	}
}
