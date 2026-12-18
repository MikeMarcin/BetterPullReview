#include "bpr/qt/report_chats_drawer.hpp"

#include "side_chat_parts.hpp"

#include "bpr/qt/agent_feature.hpp"

#include <QAbstractButton>
#include <QEvent>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QPainter>
#include <QPainterPath>
#include <QStackedWidget>
#include <QStringList>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace bpr::qt {
	namespace {
		using side_chat::mixed;
		using side_chat::quiet;
		using side_chat::small;

		/// One line that ends in an ellipsis where the row is too narrow;
		/// `text()` stays whole and the tooltip says it all. It asks for no
		/// width of its own, so it never widens the drawer.
		class elided_line final : public QLabel
		{
		public:
			explicit elided_line(QWidget* aParent)
				: QLabel{ aParent }
			{
				setTextFormat(Qt::PlainText);
				setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
			}

			[[nodiscard]] auto minimumSizeHint() const -> QSize override { return { 1, QLabel::minimumSizeHint().height() }; }

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setPen(palette().color(foregroundRole()));
				painter.setFont(font());
				const auto shown = fontMetrics().elidedText(text(), Qt::ElideRight, contentsRect().width());
				painter.drawText(contentsRect(), static_cast<int>(Qt::AlignVCenter | Qt::AlignLeft) | Qt::TextSingleLine, shown);
			}
		};

		/// The row's gutter: a dot in the agent's accent where the chat has
		/// something new (an answer, a proposal), a ring while it answers,
		/// and nothing where it is read, so every title starts at one edge.
		class activity_mark final : public QWidget
		{
		public:
			explicit activity_mark(QWidget* aParent)
				: QWidget{ aParent }
			{
				setAttribute(Qt::WA_TransparentForMouseEvents);
				setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);
			}

			void set_activity(const core::item_chat_activity aActivity)
			{
				Activity = aActivity;
				update();
			}

			/// As tall as the title's first line, which the mark is centred on:
			/// any shorter and the dot is cut at the bottom.
			[[nodiscard]] auto sizeHint() const -> QSize override { return { diameter() + 2, fontMetrics().height() + 2 }; }

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				if (Activity == core::item_chat_activity::read) {
					return;
				}
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing);
				const auto accent = agent_accent(palette());
				// On the title's first line.
				const auto line  = fontMetrics().height();
				const auto round = QRectF{ 1.0, (line - diameter()) / 2.0 + 1.0, static_cast<qreal>(diameter()), static_cast<qreal>(diameter()) };
				if (Activity == core::item_chat_activity::answering) {
					painter.setPen(QPen{ accent, 1.5 });
					painter.setBrush(Qt::NoBrush);
					painter.drawEllipse(round.adjusted(0.75, 0.75, -0.75, -0.75));
					return;
				}
				painter.setPen(Qt::NoPen);
				painter.setBrush(accent);
				painter.drawEllipse(round);
			}

		private:
			[[nodiscard]] auto diameter() const -> int { return std::max(7, fontMetrics().height() / 2); }

			core::item_chat_activity Activity = core::item_chat_activity::read;
		};

		/// One chat of the report: the finding's title, its place and how
		/// many questions, what is new, and the last thing said. The whole
		/// row is the button; Return and Space open it as a click does.
		class report_chat_row_button final : public QAbstractButton
		{
		public:
			explicit report_chat_row_button(QWidget* aParent)
				: QAbstractButton{ aParent }
			{
				setObjectName(QStringLiteral("reportChatRow"));
				setFocusPolicy(Qt::StrongFocus);
				setAttribute(Qt::WA_Hover);
				setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
				auto* const row = new QHBoxLayout{ this };
				row->setContentsMargins(8, 7, 10, 8);
				row->setSpacing(6);
				Mark = new activity_mark{ this };
				row->addWidget(Mark, 0, Qt::AlignTop);
				auto* const column = new QVBoxLayout{ };
				column->setContentsMargins(0, 0, 0, 0);
				column->setSpacing(1);
				Title = new QLabel{ this };
				Title->setObjectName(QStringLiteral("reportChatTitle"));
				Title->setTextFormat(Qt::PlainText);
				Title->setWordWrap(true);
				Title->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
				column->addWidget(Title);
				Place = new elided_line{ this };
				Place->setObjectName(QStringLiteral("reportChatPlace"));
				quiet(small(Place));
				column->addWidget(Place);
				State = new elided_line{ this };
				State->setObjectName(QStringLiteral("reportChatState"));
				// The accent is set on WindowText; inside a button a label's own
				// role is ButtonText.
				State->setForegroundRole(QPalette::WindowText);
				small(State);
				column->addWidget(State);
				Excerpt = new elided_line{ this };
				Excerpt->setObjectName(QStringLiteral("reportChatExcerpt"));
				quiet(small(Excerpt));
				column->addWidget(Excerpt);
				row->addLayout(column, 1);
				for (auto* const part : findChildren<QWidget*>()) {
					part->setAttribute(Qt::WA_TransparentForMouseEvents);
				}
				restyle();
			}

			void present(const core::report_chat_row& aRow, const report_chats_words& aWords)
			{
				Mark->set_activity(aRow.Activity);
				auto place       = core::report_chat_row{ };
				place.Path       = aRow.Path;
				place.First      = aRow.First;
				place.Last       = aRow.Last;
				const auto title = aRow.Title.empty() ? QObject::tr("Finding at %1").arg(report_chats_drawer::place_words(place, aWords)) : QString::fromStdString(aRow.Title);
				Title->setText(title);
				// Unread and waiting rows stand out by weight too, not only
				// by colour.
				auto strong = font();
				strong.setBold(aRow.Activity == core::item_chat_activity::unread || aRow.Activity == core::item_chat_activity::proposal_waiting);
				Title->setFont(strong);
				Place->setText(report_chats_drawer::place_words(aRow, aWords));
				Place->setVisible(!Place->text().isEmpty());
				// [[BPR-2663]]. The Changes session is runs, not answers: it
				// says a run is going, or that one finished unread.
				const auto session = aRow.Kind == core::report_chat_kind::changes;
				const auto state   = session ? report_chats_drawer::session_activity_words(aRow.Activity) : report_chats_drawer::activity_words(aRow.Activity, aWords);
				State->setText(state);
				State->setVisible(!state.isEmpty());
				const auto excerpt = QString::fromStdString(aRow.Excerpt);
				Excerpt->setText(excerpt.isEmpty() ? QString{ } : aRow.ExcerptAsked ? QObject::tr("You asked: %1").arg(excerpt)
																					: excerpt);
				Excerpt->setVisible(!excerpt.isEmpty());
				setToolTip(Excerpt->text());
				setAccessibleName(session ? QObject::tr("Session: %1").arg(title) : QObject::tr("Chat about %1").arg(title));
				auto description = QStringList{ };
				if (!Place->text().isEmpty()) {
					description.push_back(Place->text());
				}
				if (!state.isEmpty()) {
					description.push_back(state);
				}
				if (!excerpt.isEmpty()) {
					description.push_back(Excerpt->text());
				}
				setAccessibleDescription(description.join(QStringLiteral(". ")));
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto       painter = QPainter{ this };
				const auto ground  = palette().color(QPalette::Active, QPalette::Window);
				const auto text    = palette().color(QPalette::Active, QPalette::WindowText);
				const auto box     = QRectF{ rect() }.adjusted(2.0, 1.0, -2.0, -2.0);
				painter.setRenderHint(QPainter::Antialiasing);
				if (isDown() || underMouse()) {
					auto path = QPainterPath{ };
					path.addRoundedRect(box, 6.0, 6.0);
					painter.fillPath(path, mixed(ground, text, isDown() ? 0.11 : 0.06));
				}
				// A hairline under each row parts it from the next.
				painter.setRenderHint(QPainter::Antialiasing, false);
				painter.fillRect(QRect{ 8, height() - 1, width() - 16, 1 }, mixed(ground, text, 0.12));
				if (hasFocus()) {
					painter.setRenderHint(QPainter::Antialiasing);
					auto path = QPainterPath{ };
					path.addRoundedRect(box.adjusted(1.0, 1.0, -1.0, -1.0), 5.0, 5.0);
					painter.setPen(QPen{ palette().color(QPalette::Active, QPalette::Highlight), 2.0 });
					painter.drawPath(path);
				}
			}

			void keyPressEvent(QKeyEvent* aEvent) override
			{
				if (aEvent->key() == Qt::Key_Return || aEvent->key() == Qt::Key_Enter) {
					click();
					aEvent->accept();
					return;
				}
				QAbstractButton::keyPressEvent(aEvent);
			}

			void changeEvent(QEvent* aEvent) override
			{
				QAbstractButton::changeEvent(aEvent);
				if (aEvent->type() == QEvent::PaletteChange && State != nullptr) {
					restyle();
				}
			}

			[[nodiscard]] auto sizeHint() const -> QSize override { return { 1, layout()->sizeHint().height() }; }
			[[nodiscard]] auto minimumSizeHint() const -> QSize override { return { 1, layout()->minimumSize().height() }; }
			[[nodiscard]] auto hasHeightForWidth() const -> bool override { return true; }
			[[nodiscard]] auto heightForWidth(const int aWidth) const -> int override { return layout()->totalHeightForWidth(aWidth); }

		private:
			/// What is new is said in the agent's accent, as its seam is.
			void restyle()
			{
				auto tinted = State->palette();
				tinted.setColor(QPalette::WindowText, agent_accent(palette()));
				State->setPalette(tinted);
			}

			activity_mark* Mark    = nullptr;
			QLabel*        Title   = nullptr;
			QLabel*        Place   = nullptr;
			QLabel*        State   = nullptr;
			QLabel*        Excerpt = nullptr;
		};
	} // namespace

	auto report_chats_drawer::report_words() -> report_chats_words
	{
		return {
			.Heading         = tr("Chats about this report"),
			.Empty           = tr("No chats yet. Ask follow-up on a finding in the report to start one; it opens here."),
			.NoPlace         = tr("The pull request"),
			.ProposalWaiting = tr("A proposed text waits for Use"),
		};
	}

	auto report_chats_drawer::feedback_words() -> report_chats_words
	{
		return {
			.Heading         = tr("Chats about this feedback"),
			.Empty           = tr("No chats yet. Press Chat on an item in the report to start one; it opens here. Implement and Fix open the agent's work here too."),
			.NoPlace         = tr("The pull request"),
			.ProposalWaiting = tr("A proposed reply waits for Use"),
		};
	}

	auto report_chats_drawer::tour_words() -> report_chats_words
	{
		return {
			.Heading         = tr("Chats about this tour"),
			.Empty           = tr("No chats yet. Press the chat button on the tour or on a stop to start one; it opens here."),
			.NoPlace         = { },
			.ProposalWaiting = tr("A proposed change waits in the tour"),
		};
	}

	void report_chats_drawer::set_words(report_chats_words aWords)
	{
		if (Words == aWords) {
			return;
		}
		Words = std::move(aWords);
		setAccessibleName(Words.Heading);
		Heading->setText(Words.Heading);
		Empty->setText(Words.Empty);
		for (auto index = std::size_t{ 0U }; index < Rows.size() && index < RowButtons.size(); ++index) {
			static_cast<report_chat_row_button*>(RowButtons[index])->present(Rows[index], Words);
		}
	}

	report_chats_drawer::report_chats_drawer(QWidget* const aParent)
		: QWidget{ aParent }
		, Words{ report_words() }
	{
		setObjectName(QStringLiteral("reportChatsDrawer"));
		setAccessibleName(Words.Heading);
		auto* const layout = new QVBoxLayout{ this };
		layout->setContentsMargins(0, 0, 0, 0);
		layout->setSpacing(0);
		Pages = new QStackedWidget{ this };
		Pages->setObjectName(QStringLiteral("reportChatsPages"));
		layout->addWidget(Pages);

		// The list and the empty page are one page: the heading over the
		// rows, or over how to start a chat.
		ListPage = new QWidget{ Pages };
		ListPage->setObjectName(QStringLiteral("reportChatsList"));
		auto* const list = new QVBoxLayout{ ListPage };
		list->setContentsMargins(4, 10, 4, 10);
		list->setSpacing(4);
		Heading = new QLabel{ Words.Heading, ListPage };
		Heading->setObjectName(QStringLiteral("reportChatsHeading"));
		Heading->setTextFormat(Qt::PlainText);
		Heading->setWordWrap(true);
		Heading->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		Heading->setContentsMargins(8, 0, 8, 2);
		auto strong = Heading->font();
		strong.setBold(true);
		Heading->setFont(strong);
		list->addWidget(Heading);
		Empty = new QLabel{ Words.Empty, ListPage };
		Empty->setObjectName(QStringLiteral("reportChatsEmpty"));
		Empty->setTextFormat(Qt::PlainText);
		Empty->setWordWrap(true);
		Empty->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
		Empty->setContentsMargins(8, 0, 8, 0);
		quiet(Empty);
		list->addWidget(Empty);
		RowColumn = new QVBoxLayout{ };
		RowColumn->setContentsMargins(0, 0, 0, 0);
		RowColumn->setSpacing(0);
		list->addLayout(RowColumn);
		list->addStretch(1);
		Pages->addWidget(ListPage);

		ChatHolder = new QWidget{ Pages };
		ChatHolder->setObjectName(QStringLiteral("reportChatHolder"));
		auto* const holding = new QVBoxLayout{ ChatHolder };
		holding->setContentsMargins(0, 0, 0, 0);
		holding->setSpacing(0);
		Pages->addWidget(ChatHolder);
		show_page(core::report_chats_page::empty);
	}

	void report_chats_drawer::set_intents(report_chats_intents aIntents) { Intents = std::move(aIntents); }

	void report_chats_drawer::present(std::vector<core::report_chat_row> aRows)
	{
		const auto same = aRows.size() == Rows.size() && std::ranges::equal(aRows, Rows, { }, &core::report_chat_row::Key, &core::report_chat_row::Key);
		Rows            = std::move(aRows);
		if (!same) {
			for (auto* const button : RowButtons) {
				button->hide();
				button->deleteLater();
			}
			RowButtons.clear();
			for (const auto& row : Rows) {
				auto* const button = new report_chat_row_button{ ListPage };
				connect(button, &QAbstractButton::clicked, this, [this, key = row.Key] {
					if (Intents.Open) {
						Intents.Open(key);
					}
				});
				RowColumn->addWidget(button);
				RowButtons.push_back(button);
			}
		}
		for (auto index = std::size_t{ 0U }; index < Rows.size(); ++index) {
			static_cast<report_chat_row_button*>(RowButtons[index])->present(Rows[index], Words);
		}
		Empty->setVisible(Rows.empty());
	}

	void report_chats_drawer::show_page(const core::report_chats_page aPage)
	{
		Page = aPage;
		Pages->setCurrentWidget(aPage == core::report_chats_page::chat ? ChatHolder : ListPage);
		Empty->setVisible(Rows.empty());
	}

	void report_chats_drawer::hold_chat(QWidget& aChat)
	{
		if (aChat.parentWidget() == ChatHolder) {
			return;
		}
		ChatHolder->layout()->addWidget(&aChat);
	}

	auto report_chats_drawer::row_button(const std::size_t aIndex) const -> QAbstractButton* { return aIndex < RowButtons.size() ? RowButtons[aIndex] : nullptr; }

	auto report_chats_drawer::activity_words(const core::item_chat_activity aActivity) -> QString { return activity_words(aActivity, report_words()); }

	auto report_chats_drawer::activity_words(const core::item_chat_activity aActivity, const report_chats_words& aWords) -> QString
	{
		switch (aActivity) {
		case core::item_chat_activity::read:             return { };
		case core::item_chat_activity::unread:           return tr("New answer");
		case core::item_chat_activity::answering:        return tr("Answering…");
		case core::item_chat_activity::proposal_waiting: return aWords.ProposalWaiting;
		}
		return { };
	}

	auto report_chats_drawer::session_activity_words(const core::item_chat_activity aActivity) -> QString
	{
		switch (aActivity) {
		case core::item_chat_activity::read:             return { };
		case core::item_chat_activity::unread:           return tr("Run finished");
		case core::item_chat_activity::answering:        return tr("Changing files…");
		case core::item_chat_activity::proposal_waiting: return { };
		}
		return { };
	}

	auto report_chats_drawer::place_words(const core::report_chat_row& aRow) -> QString { return place_words(aRow, report_words()); }

	auto report_chats_drawer::place_words(const core::report_chat_row& aRow, const report_chats_words& aWords) -> QString
	{
		// [[BPR-2663]]. The Changes session has no place in the code: it says
		// how many runs it holds.
		if (aRow.Kind == core::report_chat_kind::changes) {
			return aRow.Rounds == 0U ? QString{ } : aRow.Rounds == 1U ? tr("1 run")
																	  : tr("%1 runs").arg(aRow.Rounds);
		}
		auto place = aRow.Path.empty() ? aWords.NoPlace : QString::fromStdString(aRow.Path).section(QLatin1Char{ '/' }, -1);
		if (!aRow.Path.empty() && aRow.First != 0U) {
			place += aRow.Last <= aRow.First ? QStringLiteral(":%1").arg(aRow.First) : QStringLiteral(":%1–%2").arg(aRow.First).arg(aRow.Last);
		}
		if (aRow.Rounds == 0U) {
			return place;
		}
		// A part with no place of its own (the whole tour) says its questions alone.
		if (place.isEmpty()) {
			return aRow.Rounds == 1U ? tr("1 question") : tr("%1 questions").arg(aRow.Rounds);
		}
		return aRow.Rounds == 1U ? tr("%1, 1 question").arg(place) : tr("%1, %2 questions").arg(place).arg(aRow.Rounds);
	}
} // namespace bpr::qt
