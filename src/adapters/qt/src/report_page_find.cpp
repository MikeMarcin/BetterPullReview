#include "report_page_find.hpp"

#include "bpr/core/feedback_report.hpp"
#include "bpr/qt/source_find_bar.hpp"
#include "markdown_document.hpp"

#include <QAbstractButton>
#include <QBoxLayout>
#include <QEvent>
#include <QLabel>
#include <QPainter>
#include <QPlainTextEdit>
#include <QRegularExpression>
#include <QScrollArea>
#include <QScrollBar>
#include <QTextCursor>
#include <QTextEdit>

#include <algorithm>
#include <iterator>
#include <tuple>
#include <utility>

namespace bpr::qt {
	namespace {
		/// A page holds a few hundred parts; a query matching more than this
		/// is not one a person steps through.
		constexpr auto maximum_matches = std::size_t{ 5000U };

		/// \brief The outline round the part holding the match in front.
		class match_outline final : public QWidget
		{
		public:
			explicit match_outline(QWidget* const aParent)
				: QWidget{ aParent }
			{
				setObjectName(QStringLiteral("reportFindOutline"));
				setAttribute(Qt::WA_TransparentForMouseEvents);
				setAttribute(Qt::WA_NoSystemBackground);
				setFocusPolicy(Qt::NoFocus);
				hide();
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				painter.setPen(QPen{ palette().color(QPalette::Active, QPalette::Highlight), 1.5 });
				painter.setBrush(Qt::NoBrush);
				painter.drawRoundedRect(QRectF{ rect() }.adjusted(0.75, 0.75, -0.75, -0.75), 4.0, 4.0);
			}
		};

		/// \brief One part's words, and where each is in the widget's own text.
		struct part_text
		{
			/// The words as read: without the zero-width breaks a path carries.
			QString Read;
			/// For each position of `Read`, its position in the widget's text.
			std::vector<int> At;
		};

		[[nodiscard]] auto read(const QString& aShown) -> part_text
		{
			auto text = part_text{ };
			text.Read.reserve(aShown.size());
			text.At.reserve(static_cast<std::size_t>(aShown.size()) + 1U);
			for (qsizetype index = 0; index < aShown.size(); ++index) {
				const auto unit = aShown.at(index);
				if (unit == QChar{ 0x200B }) {
					continue;
				}
				// A paragraph or line separator reads as a space: a match
				// never spans it as one word.
				text.Read.push_back(unit == QChar::ParagraphSeparator || unit == QChar::LineSeparator || unit == QLatin1Char{ '\n' } ? QChar{ QLatin1Char{ ' ' } } : unit);
				text.At.push_back(static_cast<int>(index));
			}
			text.At.push_back(static_cast<int>(aShown.size()));
			return text;
		}

		/// \brief The text a widget shows, as its own selection counts it;
		/// nothing for a widget that shows no words of the page's.
		[[nodiscard]] auto shown_text(const QWidget& aPart) -> std::optional<QString>
		{
			if (const auto* const label = qobject_cast<const QLabel*>(&aPart); label != nullptr) {
				if (label->text().isEmpty()) {
					return std::nullopt;
				}
				const auto rich = label->textFormat() == Qt::RichText || (label->textFormat() == Qt::AutoText && Qt::mightBeRichText(label->text()));
				if (!rich) {
					return label->text();
				}
				// The label's words may be an agent's or GitHub's: read them
				// over the document that loads no resource they name.
				auto document = detail::markdown_document{ };
				document.setHtml(label->text());
				return document.toPlainText();
			}
			if (const auto* const body = qobject_cast<const QTextEdit*>(&aPart); body != nullptr) {
				return body->isReadOnly() ? std::optional{ body->toPlainText() } : std::nullopt;
			}
			if (const auto* const lines = qobject_cast<const QPlainTextEdit*>(&aPart); lines != nullptr) {
				return lines->isReadOnly() ? std::optional{ lines->toPlainText() } : std::nullopt;
			}
			if (const auto* const button = qobject_cast<const QAbstractButton*>(&aPart); button != nullptr) {
				auto words = button->text();
				words.remove(QLatin1Char{ '&' });
				return words.isEmpty() ? std::nullopt : std::optional{ words };
			}
			return std::nullopt;
		}
	} // namespace

	report_page_find::report_page_find(QWidget& aPage, QScrollArea& aScroll, QWidget& aRow, const QString& aName)
		: QObject{ &aPage }
		, Page{ aPage }
		, Scroll{ aScroll }
		, Row{ aRow }
	{
		Bar = new source_find_bar{ &aRow };
		Bar->set_page_scope(aName);
		Bar->setObjectName(QStringLiteral("reportFindBar"));
		auto* const row = new QHBoxLayout{ &aRow };
		row->setContentsMargins(20, 6, 20, 6);
		row->setSpacing(0);
		row->addStretch(1);
		row->addWidget(Bar, 0, Qt::AlignTop);
		aRow.hide();
		Bar->Dispatch = [this](const source_find_gesture aGesture) {
			switch (aGesture) {
			case source_find_gesture::edit:     search(false); break;
			case source_find_gesture::next:     step(true); break;
			case source_find_gesture::previous: step(false); break;
			case source_find_gesture::close:
			case source_find_gesture::escape:   close(); break;
			case source_find_gesture::query_dirty:
				// What is marked is of the query before this keystroke.
				unmark();
				break;
			case source_find_gesture::selection:
			case source_find_gesture::document_changed: break;
			}
		};
		aRow.installEventFilter(this);
		aPage.installEventFilter(this);
	}

	void report_page_find::open()
	{
		Row.show();
		place_bar();
		Bar->show();
		// The query typed before is offered again, selected.
		Bar->seed(QString{ }, true);
		search(true);
	}

	void report_page_find::close(const bool aReturnFocus)
	{
		if (!shown()) {
			return;
		}
		unmark();
		Matches.clear();
		Current.reset();
		Wrapped = false;
		Bar->cancel_pending();
		Bar->hide();
		Row.hide();
		// The keyboard returns to the page it was taken from.
		if (aReturnFocus) {
			Scroll.setFocus(Qt::OtherFocusReason);
		}
		if (Changed) {
			Changed();
		}
	}

	void report_page_find::set_changed(std::function<void()> aChanged) { Changed = std::move(aChanged); }

	auto report_page_find::shown() const -> bool { return !Row.isHidden(); }

	void report_page_find::step(const bool aForward)
	{
		if (!shown()) {
			return;
		}
		// A query typed and not yet found is found first: its first match
		// is the answer to the press.
		if (const auto options = Bar->options(); Bar->query() != Searched || options.MatchCase != SearchedCase || options.WholeWord != SearchedWord) {
			Bar->cancel_pending();
			search(false);
			return;
		}
		// A part the page rebuilt since is gone: found again first.
		if (std::ranges::any_of(Matches, [](const match& aMatch) { return aMatch.Part.isNull(); })) {
			search(true);
		}
		const auto stepped = core::step_report_find(Matches.size(), Current, aForward);
		Current            = stepped.At;
		Wrapped            = stepped.Wrapped;
		present();
		mark();
		if (Changed) {
			Changed();
		}
	}

	void report_page_find::page_changed()
	{
		if (shown() && !Searching) {
			search(true);
		}
	}

	auto report_page_find::current_part() const -> QWidget* { return Current && *Current < Matches.size() ? Matches[*Current].Part.data() : nullptr; }

	auto report_page_find::current_text() const -> QString { return Current && *Current < Matches.size() ? Matches[*Current].Text : QString{ }; }

	auto report_page_find::eventFilter(QObject* const aWatched, QEvent* const aEvent) -> bool
	{
		if ((aWatched == &Row || aWatched == &Page) && aEvent->type() == QEvent::Resize && shown()) {
			place_bar();
		}
		if (aWatched == Marked.data() && (aEvent->type() == QEvent::Move || aEvent->type() == QEvent::Resize || aEvent->type() == QEvent::Hide || aEvent->type() == QEvent::Show)) {
			place_outline();
		}
		return QObject::eventFilter(aWatched, aEvent);
	}

	void report_page_find::search(const bool aKeepCurrent)
	{
		Searching           = true;
		const auto previous = Current;
		unmark();
		Matches.clear();
		Current.reset();
		Wrapped            = false;
		const auto options = Bar->options();
		Searched           = Bar->query();
		SearchedCase       = options.MatchCase;
		SearchedWord       = options.WholeWord;
		const auto query   = QString::fromStdString(Searched);
		if (!query.isEmpty()) {
			auto pattern = QRegularExpression::escape(query);
			if (options.WholeWord) {
				pattern = QStringLiteral("(?<![\\p{L}\\p{N}_])%1(?![\\p{L}\\p{N}_])").arg(pattern);
			}
			const auto expression = QRegularExpression{ pattern, options.MatchCase ? QRegularExpression::UseUnicodePropertiesOption : QRegularExpression::UseUnicodePropertiesOption | QRegularExpression::CaseInsensitiveOption };
			// The page's parts in reading order: the head, the list, the foot.
			struct placed
			{
				int      Zone = 0;
				QPoint   At;
				QWidget* Part = nullptr;
			};
			auto              parts = std::vector<placed>{ };
			const auto* const list  = Scroll.widget();
			for (auto* const part : Page.findChildren<QWidget*>()) {
				if (Row.isAncestorOf(part) || part == Outline.data() || !part->isVisibleTo(&Page)) {
					continue;
				}
				if (!shown_text(*part)) {
					continue;
				}
				if (list != nullptr && list->isAncestorOf(part)) {
					parts.push_back({ .Zone = 1, .At = part->mapTo(list, QPoint{ 0, 0 }), .Part = part });
				} else {
					const auto at = part->mapTo(&Page, QPoint{ 0, 0 });
					parts.push_back({ .Zone = at.y() < Scroll.mapTo(&Page, QPoint{ 0, 0 }).y() ? 0 : 2, .At = at, .Part = part });
				}
			}
			std::ranges::stable_sort(parts, [](const placed& aLeft, const placed& aRight) {
				return std::tuple{ aLeft.Zone, aLeft.At.y(), aLeft.At.x() } < std::tuple{ aRight.Zone, aRight.At.y(), aRight.At.x() };
			});
			// Parts on one line read from its start to its end, whatever
			// their tops: a button beside a label begins a pixel or two
			// higher. A line is the first part's height; a part whose middle
			// is inside it is on it.
			for (auto first = parts.begin(); first != parts.end();) {
				const auto bottom = first->At.y() + first->Part->height();
				auto       last   = std::next(first);
				while (last != parts.end() && last->Zone == first->Zone && last->At.y() + (last->Part->height() / 2) < bottom) {
					++last;
				}
				std::stable_sort(first, last, [](const placed& aLeft, const placed& aRight) { return aLeft.At.x() < aRight.At.x(); });
				first = last;
			}
			for (const auto& part : parts) {
				const auto text  = read(*shown_text(*part.Part));
				auto       found = expression.globalMatch(text.Read);
				while (found.hasNext() && Matches.size() < maximum_matches) {
					const auto hit = found.next();
					if (hit.capturedLength() <= 0) {
						continue;
					}
					const auto first = text.At[static_cast<std::size_t>(hit.capturedStart())];
					const auto last  = text.At[static_cast<std::size_t>(hit.capturedEnd() - 1)] + 1;
					Matches.push_back({ .Part = part.Part, .Start = first, .Length = last - first, .Text = hit.captured() });
				}
			}
			if (!Matches.empty()) {
				Current = aKeepCurrent && previous ? std::min(*previous, Matches.size() - 1U) : std::size_t{ 0U };
			}
		}
		present();
		mark();
		Searching = false;
		if (Changed) {
			Changed();
		}
	}

	void report_page_find::present()
	{
		auto shownNow            = application::source_search_projection{ };
		shownNow.Query           = Bar->query();
		shownNow.Options         = Bar->options();
		shownNow.Input           = shownNow.Query.empty() ? core::source_search_input::empty : core::source_search_input::ready;
		shownNow.Status          = shownNow.Query.empty() ? core::source_search_status::idle : core::source_search_status::complete;
		shownNow.Summary.Matches = static_cast<std::uint32_t>(Matches.size());
		shownNow.CurrentMatch    = Current ? std::optional{ static_cast<std::uint32_t>(*Current) } : std::nullopt;
		shownNow.Open            = true;
		shownNow.Wrapped         = Wrapped;
		shownNow.NoResults       = !shownNow.Query.empty() && Matches.empty();
		Bar->present(shownNow);
	}

	void report_page_find::mark()
	{
		unmark();
		auto* const part = current_part();
		if (part == nullptr) {
			return;
		}
		const auto& match = Matches[*Current];
		Marked            = part;
		part->installEventFilter(this);
		// The words themselves where the part can select them.
		if (auto* const label = qobject_cast<QLabel*>(part); label != nullptr) {
			MarkedFlags = static_cast<int>(label->textInteractionFlags());
			MarkedFocus = label->focusPolicy();
			label->setTextInteractionFlags(label->textInteractionFlags() | Qt::TextSelectableByMouse);
			label->setSelection(match.Start, match.Length);
		} else if (auto* const body = qobject_cast<QTextEdit*>(part); body != nullptr) {
			auto cursor = QTextCursor{ body->document() };
			cursor.setPosition(match.Start);
			cursor.setPosition(match.Start + match.Length, QTextCursor::KeepAnchor);
			auto selection   = QTextEdit::ExtraSelection{ };
			selection.cursor = cursor;
			selection.format.setBackground(body->palette().color(QPalette::Active, QPalette::Highlight));
			selection.format.setForeground(body->palette().color(QPalette::Active, QPalette::HighlightedText));
			body->setExtraSelections({ selection });
		} else if (auto* const lines = qobject_cast<QPlainTextEdit*>(part); lines != nullptr) {
			auto cursor = QTextCursor{ lines->document() };
			cursor.setPosition(match.Start);
			cursor.setPosition(match.Start + match.Length, QTextCursor::KeepAnchor);
			auto selection   = QTextEdit::ExtraSelection{ };
			selection.cursor = cursor;
			selection.format.setBackground(lines->palette().color(QPalette::Active, QPalette::Highlight));
			selection.format.setForeground(lines->palette().color(QPalette::Active, QPalette::HighlightedText));
			lines->setExtraSelections({ selection });
		}
		// Into view, with room above it, and outlined so the eye finds it.
		if (Scroll.widget() != nullptr && Scroll.widget()->isAncestorOf(part)) {
			Scroll.ensureWidgetVisible(part, 0, 48);
		}
		place_outline();
	}

	void report_page_find::unmark()
	{
		if (Outline) {
			// Back under the page: a part built again takes its children.
			Outline->hide();
			Outline->setParent(&Page);
		}
		auto* const part = Marked.data();
		Marked.clear();
		if (part == nullptr) {
			MarkedFlags = -1;
			return;
		}
		part->removeEventFilter(this);
		if (auto* const label = qobject_cast<QLabel*>(part); label != nullptr) {
			label->setSelection(0, 0);
			if (MarkedFlags >= 0) {
				label->setTextInteractionFlags(static_cast<Qt::TextInteractionFlags>(MarkedFlags));
				label->setFocusPolicy(MarkedFocus);
			}
		} else if (auto* const body = qobject_cast<QTextEdit*>(part); body != nullptr) {
			body->setExtraSelections({ });
		} else if (auto* const lines = qobject_cast<QPlainTextEdit*>(part); lines != nullptr) {
			lines->setExtraSelections({ });
		}
		MarkedFlags = -1;
	}

	void report_page_find::place_bar()
	{
		// As wide as the pane's Find, or as the row allows.
		const auto margins   = Row.layout() != nullptr ? Row.layout()->contentsMargins() : QMargins{ };
		const auto available = std::max(0, Row.width() - margins.left() - margins.right());
		const auto least     = Bar->fit_to(available);
		Bar->setFixedWidth(std::max(least, std::min(Bar->preferred_width(), available)));
	}

	void report_page_find::place_outline()
	{
		auto* const part = Marked.data();
		if (part == nullptr || !part->isVisibleTo(&Page) || part->parentWidget() == nullptr) {
			if (Outline) {
				Outline->hide();
			}
			return;
		}
		if (!Outline) {
			Outline = new match_outline{ &Page };
		}
		// A sibling of the part, so it scrolls and clips with it.
		if (Outline->parentWidget() != part->parentWidget()) {
			Outline->setParent(part->parentWidget());
		}
		Outline->setGeometry(part->geometry());
		Outline->show();
		Outline->raise();
	}
} // namespace bpr::qt
