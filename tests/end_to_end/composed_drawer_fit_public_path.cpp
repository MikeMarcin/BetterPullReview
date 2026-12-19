/// \file
/// \brief The right drawer of the composed window never pans sideways and
/// never cuts a control off, in every state its courses reach.
///
/// \details Owner, attended review 2026-11-25, of the tour chat at its
/// narrowest: "No, doesnt look like your screenshots.", and of the card of a
/// session that read an earlier head: "This made the drawer have a horizontal
/// scroll which should have been disallowed by our tests."
///
/// Both looks had been drawn and measured in a window nothing composed: the
/// tour chat as a window of its own, 300 pixels wide, and the Agent tab in a
/// workbench window with no application behind it. The application's window
/// puts the tour chat in the Tour tab's second column, beside a tour that
/// keeps 340 pixels, in a drawer whose handle a person drags; the tour's own
/// agent sets the chat's prompts, code font and notices. A course over the
/// parts alone could pass while the window a person opens did not.
///
/// This course is the application: the desktop composition on
/// returning-review-v1, signed in, with the Fixture agent, driven through the
/// window's own gestures. It walks the right drawer through its states:
///
/// - Comments, with the pull request's threads, and beside a review's report
///   in front, where it holds no file's comments but the report's chats:
///   how to start one, a finding's chat opened by its Ask follow-up and
///   answered, and the list of chats after it closes;
/// - the Agent tab ready, answered, with a review's report, with a turn
///   running over a pending list, with the report of a run that stopped
///   before answering and with that run's log shown, and, after the pull
///   request's head moves, with the card of a transcript replay that read the
///   earlier head, the card of a question refused because its session's
///   workspace was not moved, and the new session that card's New session
///   opens, with the refused question running in it and then answered;
/// - the Tour tab with nothing drafted, while Draft Tour runs, with the
///   draft's proposal waiting (each proposed stop with its choices, before
///   any is applied), with a proposed text being edited, with Reset tour
///   asked and done, and with one proposed stop added while the other waits;
/// - the Tour tab's route, a stop being written and its removal asked, and
///   its chat column: about a stop with nothing asked yet, answered, a turn
///   running over a pending list, a suggested rewrite of the stop, that
///   suggestion being edited, and the stop's Enhance done outside the chat;
///   about the whole tour as its own chat toggle opens it after Draft Tour,
///   answered, and with a proposed revision; that revision's parts waiting on
///   the stops they change (a new explanation, read and edited, and a
///   removal); and about a stop whose session read the earlier head.
///
/// It also holds the drawer to what its cards promise. A suggested prompt
/// waits, greyed, with what to choose first as its tooltip, while the card
/// asks which revision to go on with, before a question and after a refused
/// one, and a question typed meanwhile stays in the field. That card's New
/// session opens an empty session at the head under review and sends the
/// refused question there; the session it left keeps its transcript in
/// History. A run that stopped reports on the question field with Resend and
/// its log. The first question of the whole tour's chat after Draft Tour, and
/// of a stop's chat after its Enhance, starts from that answer, and the chat
/// says so until it is asked (the Fixture agent's reply says it was given the
/// answer). A suggestion in a tour chat offers a pencil, a trash and Accept.
/// Words typed while the Agent tab's or a stop's turn runs make the one
/// composer's Send Queue (or Steer) with Stop beside it, and with the field
/// emptied the Agent tab's Send is Stop (RFC-BPR-0130 stage 2).
///
/// A state is what the window shows between two gestures, not only where a
/// flow ends. The owner, 2026-11-25, of the proposal Draft Tour leaves before
/// Apply all, its buttons cut to "dit tex": "It still looks exactly the same
/// this must be an offscreen vs on screen render issue". It was not: this
/// course's render of that state, drawn off screen, is the window on screen
/// to the pixel. The course had pressed Apply all on its way to the route, so
/// that state was neither measured nor drawn.
///
/// Finding cards no report holds join it: an answer that is not a review brings
/// them under it in the Agent tab, open and then one dismissed. The first
/// one's Ask follow-up opens the side chat about that finding, the column
/// beside the code, which is answered and then given each width it can have.
///
/// In each state the drawer is dragged by its handle to 280, 300, 340 and 420
/// pixels. The chat column is the Tour tab's second: there the drawer is
/// first dragged as narrow as it goes and then the column itself is given
/// those widths (it is never narrower than its own minimum). At every width:
///
/// - no scroll area in the drawer shows a horizontal scroll bar, has sideways
///   range (a trackpad pans a scroll area whose bar is turned off) or holds
///   content wider than its viewport;
/// - every button and label shown lies inside the drawer and inside the
///   scrolled content it belongs to;
/// - no button is narrower than its words, and no label that does not wrap or
///   shorten its words is narrower than them;
/// - no two buttons lie over one another;
/// - no button's face and no text field is cut by a part that holds it: a
///   row laid out shorter than its buttons, or a card still as tall as the
///   words a field replaced, clips them where no scrolling brings them back;
/// - nothing lies over what a scroll area scrolls: no label or button that is
///   not the area's own is drawn inside its viewport;
/// - a chat's transcript, which keeps itself at its end, draws its top edge
///   exactly while turns are scrolled under it, so a turn cut at the top is
///   seen to go on above and never reads as covered by the header; where the
///   cut falls depends on every height above it, so it cannot be laid out
///   away. At its start the transcript draws none;
/// - the Agent tab's header is its one row: its transcript starts directly
///   under it, and what a session says of itself (that it was carried over,
///   or cannot be picked up) is a notice on the question field;
/// - no label, button or menu item says the words RFC-BPR-0130 replaced:
///   "Native continuation", "Transcript replay", "Native:", "Private history
///   and runs";
/// - every chat wears RFC-BPR-0130's one header row (`chat_header_view`):
///   its title on one line, cut with an ellipsis and whole in its tooltip,
///   every part of the row inside it, no New session button in it, and no
///   revision chip, cost line under a composer or agent glyph left over.
///
/// Owner, attended review 2026-11-25, of a question refused after a push, in
/// a 280 pixel drawer: its first line was "partly hidden under the Native
/// continuation line". Nothing lay over it. The transcript held the session's
/// earlier turns too, some 1,700 pixels more than its viewport, and was at its
/// end, so the viewport's top fell where it fell: inside that question's
/// bubble, directly under a line of words that stood at the drawer's edge in
/// the transcript's own ink with nothing drawn between. The owner
/// then, of that line: "I thought we were getting rid of 'Native
/// continuation' altogether".
///
/// The text zoom (View > Zoom In, Zoom Out and Actual Size with the keyboard
/// in a conversation, or a report in front) is held to the same rules: the
/// Agent tab, Comments, a report, the side chat about an item and a tour's
/// chat are judged again at twice the size, and nothing inside a zoomed
/// conversation may stay at the interface's size. Each zoom is stepped by the
/// window's own commands from where the keyboard is, and leaves the
/// comparison's code as it was.
///
/// A code block is code: it keeps its lines and pans inside its own frame
/// until its Wrap is pressed. The block itself is held to the rules above;
/// only the text inside its frame may be wider than the frame.
///
/// CTest runs the course at 100% and 200%. `BPR_COMPOSED_DRAWER_RENDER_ROOT`,
/// when set, receives the drawer as drawn in each state at each width, in a
/// folder named for the platform and style that drew it, as
/// `<tag>-<scheme>-<scale>-<state>-<width>.png` (`BPR_COMPOSED_DRAWER_RENDER_TAG`,
/// else "drawer"), and the whole window at each state's narrowest width as
/// `…-window.png`. Run under the native look (`BPR_NATIVE_LOOK=1`, Cocoa) the
/// same binary draws what the application's own window draws: the window is
/// told it is the active one, as the window a person looks at is, and run
/// without `QT_SCALE_FACTOR` it draws at the display's own scale.
/// `BPR_COMPOSED_DRAWER_REPORT`, when set, makes the run report every fault
/// and finish, for a before-and-after record, instead of failing on them.
///
///     composed_drawer_fit_public_path FIXTURE_AGENT

#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/window_system_keys.hpp"
#include "agent_setup_ready.hpp"
#include "bpr/app/profile_desktop.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_pending_list.hpp"
#include "bpr/qt/agent_report_view.hpp"
#include "bpr/qt/agent_session_menu.hpp"
#include "bpr/qt/agent_suggestion_list.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/chat_composer.hpp"
#include "bpr/qt/chat_header_view.hpp"
#include "bpr/qt/chat_history_menu.hpp"
#include "bpr/qt/chat_transcript_view.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/disclosure_button.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/item_side_chat.hpp"
#include "bpr/qt/markdown_body_view.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/quiet_tool_button.hpp"
#include "bpr/qt/report_chats_drawer.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/side_chat_panel.hpp"
#include "bpr/qt/stick_to_bottom.hpp"
#include "bpr/qt/text_zoom.hpp"
#include "bpr/qt/tour_agent_panel.hpp"
#include "bpr/qt/tour_side_chat.hpp"
#include "bpr/qt/transcript_edge.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"
#include "public_path_poll.hpp"
#include "stub_claude_search.hpp"

#include <QAbstractButton>
#include <QAbstractScrollArea>
#include <QAction>
#include <QApplication>
#include <QByteArrayView>
#include <QComboBox>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QGuiApplication>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QPoint>
#include <QPointer>
#include <QPushButton>
#include <QRect>
#include <QScrollArea>
#include <QScrollBar>
#include <QSplitter>
#include <QStyle>
#include <QStyleHints>
#include <QStyleOptionButton>
#include <QTabBar>
#include <QTemporaryDir>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;
	using access = app::detail::github_application_fixture_access;

	template <typename Predicate>
	void wait(Predicate aPredicate, const std::string& aMessage)
	{
		if (!e2e::wait_until_plain(aPredicate, e2e::extended_agent_budget)) {
			throw std::runtime_error{ aMessage };
		}
	}

	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			throw std::runtime_error{ aMessage };
		}
	}

	/// Lets the window run for `aMilliseconds`: posted layout requests, the
	/// chats' own deferred fitting and the splitter's width publications.
	void settle_for(const int aMilliseconds)
	{
		auto elapsed = QElapsedTimer{ };
		elapsed.start();
		while (elapsed.elapsed() < aMilliseconds) {
			// A widget a refresh replaced is gone, as it is under the
			// application's own event loop.
			QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
			QApplication::processEvents(QEventLoop::AllEvents, 10);
		}
	}

	void settle() { settle_for(60); }

	/// [[BPR-2528]]. Lets the window run until every part \p aRoot shows
	/// holds still: two settles in a row leave each visible part where it
	/// was. A width change is laid out over several turns (the layout, then
	/// each chat's deferred fit of its texts, then the layout again), and a
	/// slow build may not finish them inside one settle. Bounded at five
	/// seconds; what still moves then is judged as it stands. Returns how
	/// long it took.
	auto settle_until_still(const QWidget& aRoot) -> qint64
	{
		const auto shape = [&aRoot] {
			auto parts = std::vector<QRect>{ };
			for (const auto* const part : aRoot.findChildren<QWidget*>()) {
				if (part->isVisibleTo(&aRoot)) {
					parts.emplace_back(part->mapTo(&aRoot, QPoint{ 0, 0 }), part->size());
				}
			}
			return parts;
		};
		auto elapsed = QElapsedTimer{ };
		elapsed.start();
		settle();
		auto before = shape();
		while (elapsed.elapsed() < 5000) {
			settle();
			auto after = shape();
			if (after == before) {
				break;
			}
			before = std::move(after);
		}
		return elapsed.elapsed();
	}

	[[nodiscard]] auto describe(const QWidget& aWidget) -> QString
	{
		auto words = QString::fromLatin1(aWidget.metaObject()->className());
		if (!aWidget.objectName().isEmpty()) {
			words += QStringLiteral(" '%1'").arg(aWidget.objectName());
		} else if (!aWidget.accessibleName().isEmpty()) {
			words += QStringLiteral(" '%1'").arg(aWidget.accessibleName());
		}
		if (const auto* const button = qobject_cast<const QAbstractButton*>(&aWidget); button != nullptr && !button->text().isEmpty()) {
			words += QStringLiteral(" \"%1\"").arg(button->text().left(40));
		}
		if (const auto* const label = qobject_cast<const QLabel*>(&aWidget); label != nullptr && !label->text().isEmpty()) {
			words += QStringLiteral(" \"%1\"").arg(label->text().left(40));
		}
		return words;
	}

	/// \brief Whether \p aArea is the text inside a code block's frame, or a
	/// field holding code: code keeps its lines, so it alone may be wider than
	/// its frame.
	[[nodiscard]] auto shows_code(const QAbstractScrollArea& aArea) -> bool
	{
		for (const auto* parent = static_cast<const QWidget*>(&aArea); parent != nullptr; parent = parent->parentWidget()) {
			const auto name = parent->objectName();
			// RFC-BPR-0133. A tour stop's own lines on its card are code too.
			if (name == QStringLiteral("markdownCodeBlock") || name == QStringLiteral("threadDraftChangeRows") || name == QStringLiteral("tourStopLines") || name == QStringLiteral("tourStopCardLines")) {
				return true;
			}
		}
		return false;
	}

	/// \brief Every way \p aSurface pans sideways: a horizontal scroll bar
	/// shown, sideways range, or scrolled content wider than its viewport.
	[[nodiscard]] auto pans_sideways(const QWidget& aSurface) -> QStringList
	{
		auto found = QStringList{ };
		for (const auto* const area : aSurface.findChildren<QAbstractScrollArea*>()) {
			if (!area->isVisibleTo(&aSurface) || area->viewport()->width() <= 0 || shows_code(*area)) {
				continue;
			}
			const auto* const bar = area->horizontalScrollBar();
			if (bar->isVisible() || bar->maximum() > bar->minimum()) {
				auto name = describe(*area);
				for (auto* parent = area->parentWidget(); parent != nullptr && parent != &aSurface; parent = parent->parentWidget()) {
					if (!parent->objectName().isEmpty()) {
						name += QStringLiteral(" in %1").arg(describe(*parent));
						break;
					}
				}
				if (const auto* const reader = qobject_cast<const QTextEdit*>(area); reader != nullptr) {
					const auto* const document = reader->document();
					name += QStringLiteral(" (viewport %1, text width %2, ideal width %3, code frames %4)")
								.arg(reader->viewport()->width())
								.arg(document->textWidth())
								.arg(document->idealWidth())
								.arg(reader->findChildren<QWidget*>(QStringLiteral("markdownCodeBlock")).size());
				}
				if (bar->isVisible()) {
					found.push_back(QStringLiteral("%1 shows a horizontal scroll bar").arg(name));
				}
				if (bar->maximum() > bar->minimum()) {
					found.push_back(QStringLiteral("%1 pans %2 px sideways").arg(name).arg(bar->maximum() - bar->minimum()));
				}
			}
			const auto* const scroll = qobject_cast<const QScrollArea*>(area);
			if (scroll == nullptr || scroll->widget() == nullptr || !scroll->widget()->isVisible() || scroll->widget()->width() <= scroll->viewport()->width()) {
				continue;
			}
			// Name what forces the width, innermost first, so the failure
			// says what to wrap or shorten.
			const auto* const content = scroll->widget();
			const auto        reach   = [content](const QWidget& aPart) { return aPart.mapTo(content, QPoint{ 0, 0 }).x() + std::max(aPart.minimumWidth(), aPart.minimumSizeHint().width()); };
			const auto        limit   = scroll->viewport()->width();
			auto              past    = QStringList{ };
			for (const auto* const child : content->findChildren<QWidget*>()) {
				if (!child->isVisible() || reach(*child) <= limit || past.size() >= 6) {
					continue;
				}
				const auto inner = std::ranges::any_of(child->findChildren<QWidget*>(), [&](const QWidget* aInner) { return aInner->isVisible() && reach(*aInner) > limit; });
				if (!inner) {
					past.push_back(QStringLiteral("%1 reaches %2").arg(describe(*child)).arg(reach(*child)));
				}
			}
			found.push_back(QStringLiteral("%1's content is %2 wide in a %3 px viewport (%4)").arg(describe(*area)).arg(content->width()).arg(limit).arg(past.join(QStringLiteral(", "))));
		}
		return found;
	}

	/// \brief What bounds a control sideways: the content of the nearest
	/// scroll area between it and the surface, or the surface.
	[[nodiscard]] auto bound_of(const QWidget& aChild, const QWidget& aSurface) -> const QWidget*
	{
		for (const auto* parent = aChild.parentWidget(); parent != nullptr && parent != &aSurface; parent = parent->parentWidget()) {
			const auto* const owner = parent->parentWidget();
			if (const auto* const scroll = qobject_cast<const QScrollArea*>(owner != nullptr ? owner->parentWidget() : nullptr); scroll != nullptr && scroll->widget() == parent) {
				return parent;
			}
			if (const auto* const area = qobject_cast<const QAbstractScrollArea*>(owner); area != nullptr && area->viewport() == parent) {
				return parent;
			}
		}
		return &aSurface;
	}

	/// \brief Where a control is drawn in \p aSurface. A push button the
	/// platform style draws is larger than its face (the macOS style keeps
	/// room round a bezel), so two such widgets may overlap where their faces
	/// do not. A quiet chip paints its whole rect: laid out by a bezel it
	/// does not have, it is drawn over its neighbour.
	[[nodiscard]] auto face_of(const QWidget& aControl) -> QRect
	{
		auto              face  = aControl.rect();
		const auto* const quiet = dynamic_cast<const qt::quiet_push_button*>(&aControl);
		const auto        chip  = quiet != nullptr && !quiet->text().isEmpty() && !quiet->isDefault() && quiet->menu() == nullptr;
		if (const auto* const push = qobject_cast<const QPushButton*>(&aControl); push != nullptr && !chip) {
			auto option = QStyleOptionButton{ };
			option.initFrom(push);
			if (const auto item = push->style()->subElementRect(QStyle::SE_PushButtonLayoutItem, &option, push); item.isValid()) {
				face = item;
			}
		}
		return face;
	}

	[[nodiscard]] auto face_in(const QWidget& aControl, const QWidget& aSurface) -> QRect
	{
		return face_of(aControl).translated(aControl.mapTo(&aSurface, QPoint{ 0, 0 }));
	}

	/// \brief The part between \p aControl and what scrolls it that cuts its
	/// face, if one does. A viewport clips what can be scrolled back into
	/// view; any other part that is smaller than what it holds cuts it for
	/// good (a row given the height of a bezel its chips do not have).
	[[nodiscard]] auto cut_by(const QWidget& aControl, const QWidget& aSurface) -> const QWidget*
	{
		for (const auto* part = aControl.parentWidget(); part != nullptr && part != &aSurface; part = part->parentWidget()) {
			if (const auto* const area = qobject_cast<const QAbstractScrollArea*>(part->parentWidget()); area != nullptr && area->viewport() == part) {
				return nullptr;
			}
			if (!part->rect().contains(face_of(aControl).translated(aControl.mapTo(part, QPoint{ 0, 0 })))) {
				return part;
			}
		}
		return nullptr;
	}

	/// \brief Every button and label \p aSurface shows that is cut off, too
	/// narrow for its words, or lying over another button.
	[[nodiscard]] auto cut_off(const QWidget& aSurface) -> QStringList
	{
		auto found   = QStringList{ };
		auto buttons = std::vector<const QAbstractButton*>{ };
		for (const auto* const child : aSurface.findChildren<QWidget*>()) {
			const auto* const button = qobject_cast<const QAbstractButton*>(child);
			const auto* const label  = qobject_cast<const QLabel*>(child);
			if ((button == nullptr && label == nullptr) || !child->isVisibleTo(&aSurface) || child->width() <= 0 || child->visibleRegion().isEmpty()) {
				continue;
			}
			// A tooltip a part of the drawer raised (the destination of the
			// link Tab reached) is a window of its own, placed on the screen:
			// the drawer does not lay it out and cannot cut it.
			if (child->window() != aSurface.window()) {
				continue;
			}
			if (const auto* const area = qobject_cast<const QAbstractScrollArea*>(child->parentWidget() != nullptr ? child->parentWidget()->parentWidget() : nullptr); area != nullptr && shows_code(*area)) {
				continue;
			}
			// In the drawer, and in the scrolled content it belongs to.
			const auto inDrawer = QRect{ child->mapTo(&aSurface, QPoint{ 0, 0 }), child->size() };
			if (inDrawer.left() < 0 || inDrawer.right() >= aSurface.width()) {
				found.push_back(QStringLiteral("%1 spans %2..%3 of the drawer's %4").arg(describe(*child)).arg(inDrawer.left()).arg(inDrawer.right() + 1).arg(aSurface.width()));
			} else if (const auto* const bound = bound_of(*child, aSurface); bound != &aSurface) {
				const auto left = child->mapTo(bound, QPoint{ 0, 0 }).x();
				if (left < 0 || left + child->width() > bound->width()) {
					found.push_back(QStringLiteral("%1 spans %2..%3 of %4's %5").arg(describe(*child)).arg(left).arg(left + child->width()).arg(describe(*bound)).arg(bound->width()));
				}
			}
			if (button != nullptr) {
				const auto* const tool = qobject_cast<const QToolButton*>(button);
				// A tool button that shows words or an arrow is one of the
				// profile's own (a quiet chip, a disclosure): a plain one is
				// the platform style's to draw, which under the macOS style
				// is a bezel in the system's grey whatever the profile.
				if (tool != nullptr && (tool->arrowType() != Qt::NoArrow || (!tool->text().isEmpty() && tool->toolButtonStyle() != Qt::ToolButtonIconOnly))
					&& dynamic_cast<const qt::quiet_tool_button*>(tool) == nullptr && dynamic_cast<const qt::disclosure_button*>(tool) == nullptr) {
					found.push_back(QStringLiteral("%1 is drawn by the platform style, not as the profile's quiet chip").arg(describe(*tool)));
				}
				const auto words = !button->text().isEmpty() && (tool == nullptr || tool->toolButtonStyle() != Qt::ToolButtonIconOnly);
				// A button that wraps its words needs its longest word.
				if (words && button->width() < button->minimumSizeHint().width()) {
					found.push_back(QStringLiteral("%1 is %2 wide, its words need %3").arg(describe(*button)).arg(button->width()).arg(button->minimumSizeHint().width()));
				}
				if (words && button->hasHeightForWidth() && button->height() < button->heightForWidth(button->width())) {
					found.push_back(QStringLiteral("%1 is %2 tall, its words need %3").arg(describe(*button)).arg(button->height()).arg(button->heightForWidth(button->width())));
				}
				if (const auto* const part = cut_by(*button, aSurface); part != nullptr) {
					const auto face = face_of(*button).translated(button->mapTo(part, QPoint{ 0, 0 }));
					found.push_back(QStringLiteral("%1's face (%2,%3 %4x%5) is cut by %6, which is %7x%8")
										.arg(describe(*button))
										.arg(face.left())
										.arg(face.top())
										.arg(face.width())
										.arg(face.height())
										.arg(describe(*part))
										.arg(part->width())
										.arg(part->height()));
				}
				buttons.push_back(button);
			}
			// A label that neither wraps nor shortens its words (its size
			// policy then lets it be any width) shows them whole.
			if (label != nullptr && !label->wordWrap() && !label->text().isEmpty() && label->pixmap().isNull() && label->sizePolicy().horizontalPolicy() != QSizePolicy::Ignored
				&& label->width() < label->minimumSizeHint().width()) {
				found.push_back(QStringLiteral("%1 is %2 wide, its words need %3").arg(describe(*label)).arg(label->width()).arg(label->minimumSizeHint().width()));
			}
		}
		for (const auto* const bar : aSurface.findChildren<QTabBar*>(QStringLiteral("workbenchTrayTabs"))) {
			if (!bar->isVisibleTo(&aSurface)) {
				continue;
			}
			const auto offset = bar->mapTo(&aSurface, QPoint{ 0, 0 }).x();
			for (auto index = 0; index < bar->count(); ++index) {
				const auto tab = bar->tabRect(index);
				if (bar->isTabVisible(index) && (!bar->rect().contains(tab) || offset + tab.left() < 0 || offset + tab.right() >= aSurface.width())) {
					found.push_back(QStringLiteral("Right tray cuts off the %1 tab (%2..%3 in a %4-wide bar at %5)").arg(bar->accessibleTabName(index)).arg(tab.left()).arg(tab.right()).arg(bar->width()).arg(offset));
				}
			}
		}
		// A field of text is whole inside what holds it, too.
		for (const auto* const field : aSurface.findChildren<QPlainTextEdit*>()) {
			if (!field->isVisibleTo(&aSurface) || field->visibleRegion().isEmpty()) {
				continue;
			}
			if (const auto* const part = cut_by(*field, aSurface); part != nullptr) {
				found.push_back(QStringLiteral("%1 (%2x%3) is cut by %4, which is %5x%6").arg(describe(*field)).arg(field->width()).arg(field->height()).arg(describe(*part)).arg(part->width()).arg(part->height()));
			}
		}
		for (std::size_t first = 0U; first < buttons.size(); ++first) {
			for (std::size_t second = first + 1U; second < buttons.size(); ++second) {
				const auto* const one = buttons[first];
				const auto* const two = buttons[second];
				if (one->isAncestorOf(two) || two->isAncestorOf(one)) {
					continue;
				}
				// Only what is drawn of each: one scrolled under a pinned bar
				// is clipped there, not over it.
				const auto shown = [&aSurface](const QAbstractButton& aButton) {
					return face_in(aButton, aSurface).intersected(aButton.visibleRegion().boundingRect().translated(aButton.mapTo(&aSurface, QPoint{ 0, 0 })));
				};
				if (shown(*one).intersects(shown(*two))) {
					const auto box = [](const QRect& aRect) { return QStringLiteral("(%1,%2 %3x%4)").arg(aRect.left()).arg(aRect.top()).arg(aRect.width()).arg(aRect.height()); };
					found.push_back(QStringLiteral("%1 %2 lies over %3 %4").arg(describe(*one), box(shown(*one)), describe(*two), box(shown(*two))));
				}
			}
		}
		return found;
	}

	/// \brief Where \p aPart is drawn in \p aSurface: its rect, less what the
	/// parts that hold it clip.
	[[nodiscard]] auto drawn_in(const QWidget& aPart, const QWidget& aSurface) -> QRect
	{
		auto drawn = QRect{ aPart.mapTo(&aSurface, QPoint{ 0, 0 }), aPart.size() };
		for (const auto* parent = aPart.parentWidget(); parent != nullptr && parent != &aSurface; parent = parent->parentWidget()) {
			drawn &= QRect{ parent->mapTo(&aSurface, QPoint{ 0, 0 }), parent->size() };
		}
		return drawn & aSurface.rect();
	}

	/// \brief Every way what \p aSurface scrolls is covered from above, or
	/// reads as covered: a label or button that is not a scroll area's own
	/// drawn inside its viewport; a chat's transcript with a turn cut at its
	/// top and no edge drawn on its first row, or with none cut and one
	/// drawn; and anything standing between the Agent tab's header row and
	/// its transcript.
	/// \p aEdges, when given, counts the transcripts found off their start
	/// with their edge drawn.
	[[nodiscard]] auto covered_from_above(const QWidget& aSurface, std::size_t* const aEdges = nullptr) -> QStringList
	{
		auto found = QStringList{ };
		for (auto* const area : aSurface.findChildren<QScrollArea*>()) {
			if (!area->isVisibleTo(&aSurface) || shows_code(*area)) {
				continue;
			}
			const auto view = drawn_in(*area->viewport(), aSurface);
			if (view.isEmpty()) {
				continue;
			}
			for (const auto* const child : aSurface.findChildren<QWidget*>()) {
				const auto* const label = qobject_cast<const QLabel*>(child);
				const auto        words = label != nullptr && (!label->text().isEmpty() || !label->pixmap().isNull());
				// A tooltip a part raised is a window of its own, placed on the
				// screen and not in the drawer.
				if ((qobject_cast<const QAbstractButton*>(child) == nullptr && !words) || child->window() != aSurface.window() || !child->isVisibleTo(&aSurface) || area->isAncestorOf(child)) {
					continue;
				}
				if (const auto over = drawn_in(*child, aSurface) & view; !over.isEmpty()) {
					found.push_back(QStringLiteral("%1 lies over %2x%3 of what %4 scrolls").arg(describe(*child)).arg(over.width()).arg(over.height()).arg(describe(*area)));
				}
			}
			const auto* const edge = qt::transcript_edge::of(*area);
			if (area->widget() == nullptr) {
				continue;
			}
			if (edge == nullptr) {
				// A transcript keeps itself at its end, so it is the scroll
				// area whose first turn is cut at the top as a matter of course.
				if (qt::stick_to_bottom::of(*area) != nullptr) {
					found.push_back(QStringLiteral("%1 keeps itself at its end and has no edge to draw over a turn cut at its top").arg(describe(*area)));
				}
				continue;
			}
			// Whether anything the transcript holds is cut at the viewport's
			// top or gone above it. The blank margin over its first turn is
			// not: a transcript a pixel taller than its viewport cuts nothing.
			const auto* const bar   = area->verticalScrollBar();
			const auto        under = bar->value() - bar->minimum();
			const auto        row   = QRect{ area->viewport()->geometry().topLeft(), QSize{ area->viewport()->width(), 1 } };
			const auto        above = std::ranges::any_of(area->widget()->children(), [area](const QObject* const aChild) {
				const auto* const part = qobject_cast<const QWidget*>(aChild);
				return part != nullptr && !part->isHidden() && part->height() > 0 && part->mapTo(area->viewport(), QPoint{ 0, 0 }).y() < 0;
			});
			if (!above) {
				if (edge->isVisible()) {
					found.push_back(QStringLiteral("%1 cuts nothing at its top (%2 px off its start) and draws an edge over its first turn").arg(describe(*area)).arg(under));
				}
				continue;
			}
			if (!edge->isVisible() || edge->geometry() != row) {
				found.push_back(QStringLiteral("%1 is %2 px off its start with no edge on its viewport's first row: the turn cut there reads as covered by what is above it").arg(describe(*area)).arg(under));
				continue;
			}
			// Drawn, not only placed: the row is the edge's colour.
			const auto image  = area->grab(row).toImage().convertToFormat(QImage::Format_ARGB32);
			const auto colour = qt::transcript_edge::colour(edge->palette()).rgb();
			auto       same   = 0;
			for (int x = 0; x < image.width(); ++x) {
				same += image.pixel(x, 0) == colour ? 1 : 0;
			}
			if (same * 10 < image.width() * 9) {
				found.push_back(QStringLiteral("%1's edge is drawn on %2 of its first row's %3 pixels").arg(describe(*area)).arg(same).arg(image.width()));
			} else if (aEdges != nullptr) {
				++*aEdges;
			}
		}
		// The Agent tab's header is its one row; its transcript starts under it.
		const auto* const row    = aSurface.findChild<QWidget*>(QStringLiteral("agentContextRow"));
		const auto* const thread = aSurface.findChild<QScrollArea*>(QStringLiteral("agentConversationScroll"));
		if (row != nullptr && thread != nullptr && row->isVisibleTo(&aSurface) && thread->isVisibleTo(&aSurface)) {
			if (const auto between = thread->mapTo(&aSurface, QPoint{ 0, 0 }).y() - row->mapTo(&aSurface, QPoint{ 0, row->height() }).y(); between != 0) {
				found.push_back(QStringLiteral("%1 px stand between the Agent tab's header row and its transcript").arg(between));
			}
		}
		return found;
	}

	/// \brief Everything \p aSurface shows, or one of its menus offers, that
	/// says words RFC-BPR-0130 replaced (AC03: "In no state does a chat show
	/// "Native continuation", "Transcript replay" or "Native:""), in its text
	/// or its tooltip.
	[[nodiscard]] auto internal_words(const QWidget& aSurface) -> QStringList
	{
		auto       found = QStringList{ };
		const auto said  = [&found](const QString& aWho, const QString& aText) {
			for (const auto* const old : { "Native continuation", "Transcript replay", "Native:", "Private history and runs" }) {
				if (aText.contains(QString::fromLatin1(old))) {
					found.push_back(QStringLiteral("%1 says \"%2\"").arg(aWho, QString::fromLatin1(old)));
				}
			}
		};
		for (const auto* const child : aSurface.findChildren<QWidget*>()) {
			if (!child->isVisibleTo(&aSurface)) {
				continue;
			}
			if (const auto* const label = qobject_cast<const QLabel*>(child); label != nullptr) {
				said(describe(*label), label->text() + QLatin1Char{ '\n' } + label->toolTip());
			} else if (const auto* const button = qobject_cast<const QAbstractButton*>(child); button != nullptr) {
				said(describe(*button), button->text() + QLatin1Char{ '\n' } + button->toolTip());
			}
		}
		// A menu is read whether or not it is open.
		for (const auto* const menu : aSurface.findChildren<QMenu*>()) {
			for (const auto* const action : menu->actions()) {
				said(QStringLiteral("the item \"%1\" of %2").arg(action->text().left(40), describe(*menu)), action->text() + QLatin1Char{ '\n' } + action->toolTip());
			}
		}
		return found;
	}

	/// \brief Every way a chat \p aSurface shows breaks RFC-BPR-0130's one
	/// header (AC01, AC04): a chat whose header row is not the shared one, a
	/// control the header replaced still shown (the revision chip, the cost
	/// line under a composer, the agent's glyph before a side chat's subject,
	/// the New session button), a title on more than one line or cut without
	/// its ellipsis and its whole self in its tooltip, a part of the row
	/// outside it, and a row that holds a New session button.
	[[nodiscard]] auto header_faults(const QWidget& aSurface) -> QStringList
	{
		auto found = QStringList{ };
		for (const auto* const name : { "agentContextRow", "tourSideChatHeader", "itemSideChatHeader" }) {
			for (const auto* const row : aSurface.findChildren<QWidget*>(QString::fromLatin1(name))) {
				if (row->isVisibleTo(&aSurface) && dynamic_cast<const qt::chat_header_view*>(row) == nullptr) {
					found.push_back(QStringLiteral("%1 is a header row of its own, not the one every chat wears").arg(describe(*row)));
				}
			}
		}
		for (const auto* const name : { "agentHeadChip", "agentSessionCost", "tourSideChatSessionCost", "itemSideChatGlyph", "tourSideChatGlyph", "agentClearSession" }) {
			for (const auto* const gone : aSurface.findChildren<QWidget*>(QString::fromLatin1(name))) {
				if (gone->isVisibleTo(&aSurface)) {
					found.push_back(QStringLiteral("%1 is shown, which the one header replaced").arg(describe(*gone)));
				}
			}
		}
		for (const auto* const child : aSurface.findChildren<QWidget*>()) {
			const auto* const row = dynamic_cast<const qt::chat_header_view*>(child);
			if (row == nullptr || !row->isVisibleTo(&aSurface)) {
				continue;
			}
			const auto        title   = QString::fromStdString(row->header().Title);
			const auto* const subject = row->subject();
			if (subject->height() >= 2 * subject->fontMetrics().lineSpacing()) {
				found.push_back(QStringLiteral("%1's title takes %2 px, more than one line").arg(describe(*row)).arg(subject->height()));
			}
			if (row->title_cut() && (!row->shown_title().endsWith(QChar{ 0x2026 }) || !subject->toolTip().contains(title))) {
				found.push_back(QStringLiteral("%1's title is cut to \"%2\" without its ellipsis or its whole self in its tooltip").arg(describe(*row), row->shown_title()));
			} else if (!row->title_cut() && row->shown_title() != title) {
				found.push_back(QStringLiteral("%1 says \"%2\" for its title \"%3\"").arg(describe(*row), row->shown_title(), title));
			}
			for (const auto* const part : row->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
				if (part->isVisibleTo(row) && !row->rect().contains(part->geometry())) {
					found.push_back(QStringLiteral("%1 lies outside its header row %2").arg(describe(*part), describe(*row)));
				}
			}
			for (const auto* const button : row->findChildren<QAbstractButton*>()) {
				if (button->isVisibleTo(row) && (button->text().contains(QStringLiteral("New session")) || button->accessibleName().contains(QStringLiteral("New session")) || button->toolTip().startsWith(QStringLiteral("New session")))) {
					found.push_back(QStringLiteral("%1 holds a New session button, %2: New session is History's first item").arg(describe(*row), describe(*button)));
				}
			}
		}
		return found;
	}

	/// \brief `header_faults` fails on what it claims to catch.
	void check_the_header()
	{
		QWidget surface;
		surface.resize(300, 200);
		auto* const column = new QVBoxLayout{ &surface };
		auto* const row    = new qt::chat_header_view{ { .Row     = QStringLiteral("tourSideChatHeader"),
														 .Subject = QStringLiteral("tourSideChatSubject"),
														 .Place   = QStringLiteral("tourSideChatQuote"),
														 .Show    = QStringLiteral("tourSideChatShow"),
														 .History = QStringLiteral("tourChatHistory"),
														 .Copy    = QStringLiteral("tourSideChatCopy"),
														 .Close   = QStringLiteral("tourSideChatClose") },
													   &surface };
		column->addWidget(row);
		column->addStretch(1);
		const auto title = std::string{ "Stop 2, The claim is stored before the row is removed from the queue and its pending list" };
		row->present(core::plan_chat_header({ .Kind = core::chat_kind::tour_part, .Subject = title, .Place = "src/application/src/agent_queue_host.cpp, lines 212 to 218", .CanShow = true }));
		surface.setAttribute(Qt::WA_DontShowOnScreen);
		surface.show();
		settle();
		const auto said = [&surface] { return header_faults(surface).join(QStringLiteral("; ")); };
		expect(row->title_cut() && said().isEmpty(), "a part's header with its title cut short, its ellipsis and its tooltip, is no fault: " + said().toStdString());
		auto* const fresh = new QToolButton{ row };
		fresh->setText(QStringLiteral("New session"));
		row->row()->addWidget(fresh);
		settle();
		expect(said().contains(QStringLiteral("holds a New session button")), "negative control: a New session button in a header row is caught: " + said().toStdString());
		delete fresh;
		auto* const cost = new QLabel{ QStringLiteral("$0.14 this session"), &surface };
		cost->setObjectName(QStringLiteral("tourSideChatSessionCost"));
		column->addWidget(cost);
		settle();
		expect(said().contains(QStringLiteral("which the one header replaced")), "negative control: a cost line under the composer is caught: " + said().toStdString());
		delete cost;
		auto* const own = new QWidget{ &surface };
		own->setObjectName(QStringLiteral("itemSideChatHeader"));
		column->addWidget(own);
		settle();
		expect(said().contains(QStringLiteral("is a header row of its own")), "negative control: a chat with a header row of its own is caught: " + said().toStdString());
		delete own;
		settle();
		expect(said().isEmpty(), "and without them nothing is: " + said().toStdString());
	}

	/// \brief `covered_from_above` fails on what it claims to catch.
	void check_what_covers()
	{
		QWidget surface;
		surface.resize(300, 300);
		auto* const header = new QWidget{ &surface };
		header->setObjectName(QStringLiteral("agentContextRow"));
		header->setGeometry(0, 0, 300, 40);
		auto* const title = new QLabel{ QStringLiteral("The session's title"), header };
		title->setGeometry(10, 8, 280, 20);
		auto* const scroll = new QScrollArea{ &surface };
		scroll->setObjectName(QStringLiteral("agentConversationScroll"));
		scroll->setGeometry(0, 40, 300, 200);
		scroll->setWidgetResizable(true);
		scroll->setFrameShape(QFrame::NoFrame);
		scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		auto* const content = new QWidget{ };
		content->setMinimumHeight(260);
		scroll->setWidget(content);
		auto* const turn = new QLabel{ QStringLiteral("What changed in this push?"), content };
		turn->setGeometry(12, 8, 200, 20);
		surface.setAttribute(Qt::WA_DontShowOnScreen);
		surface.show();
		settle();
		const auto said = [&surface](std::size_t* const aEdges = nullptr) { return covered_from_above(surface, aEdges).join(QStringLiteral("; ")); };
		expect(said().isEmpty(), "a scroll area under its header, at its start, is covered by nothing: " + said().toStdString());
		// A transcript at its end with nothing drawn at its top: what the
		// owner saw as the question hidden under the line above it.
		qt::stick_to_bottom::attach(*scroll).pin();
		settle();
		expect(scroll->verticalScrollBar()->value() == 60 && said().contains(QStringLiteral("has no edge to draw")), "negative control: a transcript that keeps its end and has no edge is caught: " + said().toStdString());
		auto& edge  = qt::transcript_edge::attach(*scroll);
		auto  edges = std::size_t{ 0U };
		settle();
		expect(said(&edges).isEmpty() && edges == 1U, "and with its edge drawn it is not: " + said().toStdString());
		edge.hide();
		expect(said().contains(QStringLiteral("60 px off its start with no edge")), "negative control: a transcript off its start whose edge is not shown is caught: " + said().toStdString());
		edge.show();
		edge.setGeometry(0, 0, 150, 1);
		expect(said().contains(QStringLiteral("with no edge on its viewport's first row")), "negative control: an edge that does not span the first row is caught");
		scroll->verticalScrollBar()->setValue(0);
		settle();
		expect(said().isEmpty(), "at its start the transcript draws no edge, and nothing is found: " + said().toStdString());
		edge.show();
		expect(said().contains(QStringLiteral("cuts nothing at its top (0 px off its start) and draws an edge")), "negative control: an edge over the first turn of a transcript at its start is caught");
		// Off its start by less than the room over its first turn: nothing is
		// cut, so an edge there would be a line over a whole first turn.
		scroll->verticalScrollBar()->setValue(8);
		settle();
		edge.show();
		expect(said().contains(QStringLiteral("cuts nothing at its top (8 px off its start)")), "negative control: an edge with only blank room scrolled under it is caught");
		scroll->verticalScrollBar()->setValue(9);
		settle();
		edge.hide();
		expect(said().contains(QStringLiteral("9 px off its start with no edge")), "negative control: one pixel of the first turn cut with no edge is caught");
		scroll->verticalScrollBar()->setValue(0);
		settle();
		edge.hide();
		// Words laid where the transcript scrolls.
		const auto words = [&surface] { return internal_words(surface).join(QStringLiteral("; ")); };
		expect(words().isEmpty(), "a title and a question are no internal words: " + words().toStdString());
		auto* const mode = new QLabel{ QStringLiteral("Native continuation"), &surface };
		mode->setGeometry(0, 30, 300, 20);
		mode->show();
		settle();
		expect(said().contains(QStringLiteral("lies over 300x10 of what")), "negative control: a label drawn over a scroll area's viewport is caught: " + said().toStdString());
		expect(words().contains(QStringLiteral("says \"Native continuation\"")), "negative control: a line that says Native continuation is caught: " + words().toStdString());
		// The line the owner saw: under the header's row, over the transcript.
		scroll->setGeometry(0, 60, 300, 180);
		mode->setGeometry(0, 40, 300, 20);
		settle();
		expect(said() == QStringLiteral("20 px stand between the Agent tab's header row and its transcript"), "negative control: a line between the header's row and the transcript is caught: " + said().toStdString());
		mode->setText(QStringLiteral("Carried over from a saved transcript."));
		mode->setToolTip(QStringLiteral("Transcript replay keeps 48 KiB."));
		expect(words().contains(QStringLiteral("says \"Transcript replay\"")), "negative control: a tooltip that says Transcript replay is caught");
		mode->setToolTip({ });
		auto* const menu = new QMenu{ &surface };
		menu->addAction(QStringLiteral("Private history and runs"));
		expect(words().contains(QStringLiteral("says \"Private history and runs\"")), "negative control: a menu item that says Private history and runs is caught, though the menu is closed");
		menu->clear();
		// The notice on the question field, under the transcript.
		scroll->setGeometry(0, 40, 300, 180);
		mode->setGeometry(10, 224, 280, 20);
		settle();
		expect(said().isEmpty() && words().isEmpty(), "and a notice in the accepted words under the transcript is neither: " + said().toStdString() + words().toStdString());
	}

	/// \brief The checks themselves fail on what they claim to catch.
	void check_the_checks()
	{
		QWidget surface;
		surface.resize(300, 200);
		auto* const scroll = new QScrollArea{ &surface };
		scroll->setGeometry(0, 0, 300, 100);
		scroll->setWidgetResizable(true);
		scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		auto* const content = new QWidget{ };
		content->setMinimumWidth(420);
		scroll->setWidget(content);
		auto* const past = new QPushButton{ QStringLiteral("Continue against the old revision"), &surface };
		past->setGeometry(220, 120, 200, 30);
		surface.setAttribute(Qt::WA_DontShowOnScreen);
		surface.show();
		settle();
		expect(!pans_sideways(surface).isEmpty(), "negative control: content wider than its viewport pans though the bar is off");
		expect(!cut_off(surface).isEmpty(), "negative control: a button past the drawer's edge is caught");
		scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
		settle();
		expect(pans_sideways(surface).size() >= 2, "negative control: a horizontal scroll bar is caught");
		content->setMinimumWidth(0);
		past->setGeometry(10, 120, 20, 30);
		settle();
		expect(pans_sideways(surface).isEmpty(), "content that fits does not pan");
		expect(!cut_off(surface).isEmpty(), "negative control: a button narrower than its words is caught");
		past->setGeometry(10, 120, 280, 30);
		auto* const over = new QPushButton{ QStringLiteral("Start a new session"), &surface };
		over->setGeometry(100, 120, 180, 30);
		over->show();
		settle();
		expect(!cut_off(surface).isEmpty(), "negative control: a button lying over another is caught");
		over->setGeometry(10, 160, 280, 30);
		settle();
		expect(cut_off(surface).isEmpty(), "and the same parts with room fit: " + cut_off(surface).join(QStringLiteral("; ")).toStdString());
		auto* const plain = new QToolButton{ &surface };
		plain->setText(QStringLiteral("Worked for 4 s"));
		plain->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
		plain->setArrowType(Qt::RightArrow);
		plain->setGeometry(10, 60, 200, 30);
		plain->show();
		settle();
		expect(!cut_off(surface).isEmpty(), "negative control: a plain tool button with an arrow, which the platform style draws, is caught");
		plain->hide();
		settle();
		expect(cut_off(surface).isEmpty(), "and without it nothing is: " + cut_off(surface).join(QStringLiteral("; ")).toStdString());
		auto* const row = new QWidget{ &surface };
		row->setGeometry(10, 60, 280, 20);
		auto* const chip = new qt::quiet_push_button{ QStringLiteral("Keep"), row };
		chip->setGeometry(0, 0, 60, 30);
		row->show();
		settle();
		expect(cut_off(surface).join(QStringLiteral("; ")).contains(QStringLiteral("is cut by")), "negative control: a chip taller than the row that holds it is caught");
		chip->setGeometry(0, 0, 60, 20);
		settle();
		expect(cut_off(surface).isEmpty(), "and a chip its row holds whole is not: " + cut_off(surface).join(QStringLiteral("; ")).toStdString());
		auto* const frame = new QWidget{ &surface };
		frame->setGeometry(10, 90, 280, 40);
		auto* const field = new QPlainTextEdit{ frame };
		field->setGeometry(0, 0, 280, 70);
		frame->show();
		settle();
		expect(cut_off(surface).join(QStringLiteral("; ")).contains(QStringLiteral("QPlainTextEdit")), "negative control: a text field taller than the frame that holds it is caught");
		check_what_covers();
		check_the_header();
	}

	/// RFC-BPR-0130 stage 2: \p aSend is a Send of the one composer
	/// (`chat_composer`) that queues or steers, with its Stop, named
	/// \p aStop, standing beside it in the same row.
	[[nodiscard]] auto composes_the_one_way(const QPushButton& aSend, const QString& aStop) -> bool
	{
		const auto* const composer = dynamic_cast<const qt::chat_composer*>(aSend.parentWidget());
		const auto*       stop     = composer != nullptr ? composer->findChild<QPushButton*>(aStop) : nullptr;
		return composer != nullptr && composer->send_button() == &aSend && stop == composer->stop_button() && (aSend.text() == QStringLiteral("Queue") || aSend.text() == QStringLiteral("Steer"))
			&& stop->isVisibleTo(composer) && stop->geometry().right() < aSend.geometry().left();
	}

	/// RFC-BPR-0130 stage 2: \p aSend says Stop, and no Stop stands beside it.
	[[nodiscard]] auto stops_in_place(const QPushButton& aSend, const QString& aStop) -> bool
	{
		const auto* const composer = dynamic_cast<const qt::chat_composer*>(aSend.parentWidget());
		const auto*       stop     = composer != nullptr ? composer->findChild<QPushButton*>(aStop) : nullptr;
		return composer != nullptr && aSend.text() == QStringLiteral("Stop") && stop != nullptr && !stop->isVisibleTo(composer);
	}

	/// \brief The words inside \p aSurface's reading surfaces still drawn
	/// near the interface's size while the text is zoomed to \p aPercent.
	/// \details A part that sets its own size in points, rather than from the
	/// font it is given, keeps it through a zoom; it reads as a line left
	/// behind. Anything under seven tenths of the zoomed interface size is.
	[[nodiscard]] auto unzoomed_parts(const QWidget& aSurface, const std::uint32_t aPercent) -> QStringList
	{
		auto found = QStringList{ };
		if (aPercent <= 100U) {
			return found;
		}
		const auto least = QApplication::font().pointSizeF() * aPercent / 100.0 * 0.7;
		for (const auto* const part : aSurface.findChildren<QWidget*>()) {
			const auto* const label  = qobject_cast<const QLabel*>(part);
			const auto* const button = qobject_cast<const QAbstractButton*>(part);
			const auto        words  = (label != nullptr && !label->text().isEmpty()) || (button != nullptr && !button->text().isEmpty()) || qobject_cast<const QTextEdit*>(part) != nullptr
				|| qobject_cast<const QPlainTextEdit*>(part) != nullptr;
			if (!words || !part->isVisibleTo(&aSurface) || qt::text_zoom_root_of(*part) == nullptr || part->font().pointSizeF() <= 0.0) {
				continue;
			}
			if (part->font().pointSizeF() < least && found.size() < 6) {
				found.push_back(QStringLiteral("%1 at %2 pt").arg(describe(*part)).arg(part->font().pointSizeF()));
			}
		}
		return found;
	}

	/// The course: one window of the composed application and what it found.
	struct course
	{
		app::github_application* Owner  = nullptr;
		qt::workbench_window*    Window = nullptr;
		QString                  RenderFolder;
		QString                  RenderPrefix;
		std::vector<std::string> Faults;
		std::vector<std::string> States;
		/// How often a chat's transcript was judged off its start with its
		/// edge drawn.
		std::size_t EdgesDrawn = 0U;
		/// The part of the drawer the state being judged is about, if it
		/// could be scrolled out of view.
		QPointer<QWidget> Shown;
		/// While this file stands beside the course's own copy of the fixture
		/// agent, the agent's turns wait.
		QString HoldFile;

		/// Holds the fixture agent's next turn open until `release_turns`: a
		/// state that only shows while a turn runs is judged at every width
		/// however long that takes.
		void hold_turns() const
		{
			auto file = QFile{ HoldFile };
			expect(file.open(QIODevice::WriteOnly), "the course holds the fixture agent's turn");
		}
		void release_turns() const { expect(!QFile::exists(HoldFile) || QFile::remove(HoldFile), "the course lets the fixture agent's turn go on"); }

		[[nodiscard]] auto drawer() const -> QWidget* { return Window->conversations_drawer(); }
		[[nodiscard]] auto chat() const -> qt::tour_side_chat* { return Window->tour_editor()->side_chat(); }

		/// Drags the drawer's handle so the drawer is \p aWidth wide, or as
		/// near as its bounds allow; answers the width it has.
		auto drag_drawer(const int aWidth) const -> int
		{
			auto* const splitter = Window->central_splitter();
			const auto  index    = splitter->indexOf(drawer());
			expect(index > 0, "the right drawer is in the window's splitter");
			for (auto round = 0; round < 3 && drawer()->width() != aWidth; ++round) {
				splitter->move_handle(index, splitter->handle(index)->x() + drawer()->width() - aWidth);
				settle();
			}
			return drawer()->width();
		}

		void render(QWidget& aWidget, const QString& aName) const
		{
			if (!RenderFolder.isEmpty()) {
				expect(aWidget.grab().save(RenderFolder + QLatin1Char{ '/' } + RenderPrefix + aName + QStringLiteral(".png"), "PNG"), "the render is saved: " + aName.toStdString());
			}
		}

		void judge(const std::string& aState, const int aWidth, const bool aWindowToo) { judge_surface(*drawer(), aState, aWidth, aWindowToo); }

		/// Judges \p aSurface, the drawer or a column beside the code, as the
		/// state shows it at \p aWidth.
		void judge_surface(QWidget& aSurface, const std::string& aState, const int aWidth, const bool aWindowToo)
		{
			// The window a person looks at is the active one: a default
			// button wears its accent and a selection its strong colour. The
			// platform never makes a window active that is kept off screen,
			// so Qt is told it is.
			if (!Window->isActiveWindow()) {
				QT_WARNING_PUSH
				QT_WARNING_DISABLE_DEPRECATED
				QApplication::setActiveWindow(Window);
				QT_WARNING_POP
			}
			static_cast<void>(settle_until_still(aSurface));
			// What the state is about, scrolled to as it is read.
			if (Shown != nullptr) {
				for (auto* parent = Shown->parentWidget(); parent != nullptr; parent = parent->parentWidget()) {
					if (auto* const area = qobject_cast<QScrollArea*>(parent); area != nullptr) {
						area->ensureWidgetVisible(Shown, 0, 12);
						break;
					}
				}
				static_cast<void>(settle_until_still(aSurface));
			}
			const auto name = QString::fromStdString(aState) + QLatin1Char{ '-' } + QString::number(aWidth);
			render(aSurface, name);
			if (aWindowToo) {
				render(*Window, name + QStringLiteral("-window"));
			}
			const auto where = aState + " at " + std::to_string(aWidth) + " (" + (&aSurface == drawer() ? "drawer " : "column ") + std::to_string(aSurface.width()) + ")";
			if (const auto panning = pans_sideways(aSurface); !panning.isEmpty()) {
				Faults.push_back(where + ": pans sideways: " + panning.join(QStringLiteral("; ")).toStdString());
			}
			if (const auto cut = cut_off(aSurface); !cut.isEmpty()) {
				Faults.push_back(where + ": cut off: " + cut.join(QStringLiteral("; ")).toStdString());
				// [[BPR-2528]]. Whether the cut is a layout still on its way
				// (it clears once the window runs longer) or where the
				// layout rests. The fault stands either way.
				settle_for(2000);
				std::cout << "composed-drawer-fit:recheck " << where << ": still cut after a further 2 s: " << !cut_off(aSurface).isEmpty() << '\n';
			}
			if (const auto covered = covered_from_above(aSurface, &EdgesDrawn); !covered.isEmpty()) {
				Faults.push_back(where + ": covered from above: " + covered.join(QStringLiteral("; ")).toStdString());
			}
			if (const auto old = internal_words(aSurface); !old.isEmpty()) {
				Faults.push_back(where + ": internal words: " + old.join(QStringLiteral("; ")).toStdString());
			}
			if (const auto header = header_faults(aSurface); !header.isEmpty()) {
				Faults.push_back(where + ": header: " + header.join(QStringLiteral("; ")).toStdString());
			}
			if (const auto left = unzoomed_parts(aSurface, qt::text_zoom_percent(*Window)); !left.isEmpty()) {
				Faults.push_back(where + ": left at the interface's size in a zoomed conversation: " + left.join(QStringLiteral("; ")).toStdString());
			}
		}

		/// Judges a page in front, a report's: it must not pan sideways, cut a
		/// control off or leave a part unzoomed. Its menu button floats over
		/// the page in a margin the column keeps for it, so the drawer's rule
		/// against a control over what scrolls does not apply.
		void judge_page(QWidget& aPage, const std::string& aState)
		{
			States.push_back(aState);
			settle();
			const auto name = QString::fromStdString(aState) + QLatin1Char{ '-' } + QString::number(aPage.width());
			render(aPage, name);
			render(*Window, name + QStringLiteral("-window"));
			const auto where = aState + " (page " + std::to_string(aPage.width()) + ")";
			if (const auto panning = pans_sideways(aPage); !panning.isEmpty()) {
				Faults.push_back(where + ": pans sideways: " + panning.join(QStringLiteral("; ")).toStdString());
			}
			if (const auto cut = cut_off(aPage); !cut.isEmpty()) {
				Faults.push_back(where + ": cut off: " + cut.join(QStringLiteral("; ")).toStdString());
			}
			if (const auto left = unzoomed_parts(aPage, qt::text_zoom_percent(*Window)); !left.isEmpty()) {
				Faults.push_back(where + ": left at the interface's size in a zoomed report: " + left.join(QStringLiteral("; ")).toStdString());
			}
		}

		/// Steps the text zoom to \p aPercent with View's own commands, as
		/// ⌘= and ⌘- do: the keyboard in \p aKeyboard (none: the page in
		/// front decides). The comparison's code keeps its size throughout.
		void zoom_text(QWidget* const aKeyboard, const std::uint32_t aPercent)
		{
			if (!Window->isActiveWindow()) {
				QT_WARNING_PUSH
				QT_WARNING_DISABLE_DEPRECATED
				QApplication::setActiveWindow(Window);
				QT_WARNING_POP
			}
			if (aKeyboard != nullptr) {
				aKeyboard->setFocus(Qt::ShortcutFocusReason);
			}
			settle();
			expect(Window->zoom_target() == core::zoom_target::text, "the zoom commands scale the text there");
			const auto code = Window->comparison_surface()->font();
			while (qt::text_zoom_percent(*Window) != aPercent) {
				const auto before = qt::text_zoom_percent(*Window);
				auto*      action = aPercent == core::actual_text_zoom_percent ? Window->actual_size_action() : aPercent > before ? Window->zoom_in_action()
																																  : Window->zoom_out_action();
				expect(action->isEnabled(), "the zoom command is enabled at " + std::to_string(before) + "%: " + action->statusTip().toStdString());
				action->trigger();
				wait([&] { return qt::text_zoom_percent(*Window) != before; }, "the text zoom steps from " + std::to_string(before) + "%");
			}
			settle();
			expect(Window->comparison_surface()->font() == code, "the text zoom leaves the comparison's code at its size");
		}

		/// The window made as narrow as it goes, which squeezes the drawer if
		/// anything does, judged, and made its own size again.
		void judge_in_the_narrowest_window(const std::string& aState)
		{
			const auto size = Window->size();
			Window->resize(std::max(Window->minimumWidth(), Window->minimumSizeHint().width()), size.height());
			settle();
			judge(aState + "-narrowest-window", drawer()->width(), true);
			Window->resize(size);
			settle();
		}

		/// A state of a drawer tab: the drawer dragged to each width.
		void sweep_drawer(const std::string& aState)
		{
			States.push_back(aState);
			auto first = true;
			for (const auto width : { 280, 300, 340, 420 }) {
				const auto got = drag_drawer(width);
				expect(got == width, aState + ": the drawer is dragged to " + std::to_string(width) + " (" + std::to_string(got) + ")");
				judge(aState, width, first);
				first = false;
			}
			drag_drawer(280);
			judge_in_the_narrowest_window(aState);
		}

		/// A state of the side chat about one review item, the column beside
		/// the code: the column given each width it can have, its narrowest
		/// first, then the window as narrow as it goes.
		void sweep_item_chat(const std::string& aState)
		{
			States.push_back(aState);
			auto* const chat = Window->item_side_chat();
			expect(chat != nullptr && chat->isVisible(), aState + ": the item's chat is open beside the code");
			auto judged = std::vector<int>{ };
			for (const auto width : { qt::item_side_chat::minimum_column_width, 280, 300, 340, 420 }) {
				chat->resize_to(width);
				settle();
				const auto got = chat->width();
				if (std::ranges::find(judged, got) != judged.end()) {
					continue;
				}
				judged.push_back(got);
				judge_surface(*chat, aState, got, judged.size() == 1U);
			}
			chat->reset_width();
			settle();
			const auto size = Window->size();
			Window->resize(std::max(Window->minimumWidth(), Window->minimumSizeHint().width()), size.height());
			settle();
			judge_surface(*chat, aState + "-narrowest-window", chat->width(), true);
			Window->resize(size);
			settle();
		}

		/// RFC-BPR-0133. A state of the tour's tab: its document as the window
		/// shows it, between both drawers.
		void judge_tab(const std::string& aState)
		{
			expect(Window->tour_tab_shown() && Window->tour_document()->isVisible() && Window->files_drawer()->isVisible() && drawer()->isVisible(), aState + ": the tour's tab is in front with both drawers beside it");
			judge_page(*Window->tour_document(), aState);
		}

		/// A chat expanded over the code and restored again, in the
		/// narrowest window and a wide one. Expanded, the code is covered,
		/// \p aCovering (the drawer, or the item's column) starts where the
		/// drawers on the left end and they keep their widths, and the chat
		/// is judged as every state is; Restore puts the window's splitter
		/// back as it was, and the chat is judged again.
		void sweep_expanded(const std::string& aState, qt::chat_header_view& aHeader, QWidget& aSurface, QWidget& aCovering)
		{
			States.push_back(aState);
			auto* const splitter = Window->central_splitter();
			auto* const files    = Window->files_drawer();
			const auto  size     = Window->size();
			const auto  edge     = [this](const QWidget& aWidget) { return aWidget.mapTo(Window, QPoint{ 0, 0 }).x(); };
			for (const auto wide : { false, true }) {
				Window->resize(wide ? 1680 : std::max(Window->minimumWidth(), Window->minimumSizeHint().width()), size.height());
				settle();
				const auto label  = aState + (wide ? "-wide" : "-narrow");
				const auto before = splitter->sizes();
				judge_surface(aSurface, label + "-restored", aSurface.width(), true);
				expect(aHeader.expand_tool()->isVisible() && aHeader.header().Expansion == core::chat_expansion_offer::expand, label + ": the chat's header offers Expand");
				aHeader.expand_tool()->click();
				settle();
				expect(Window->chat_expansion().Expanded.has_value() && aHeader.header().Expansion == core::chat_expansion_offer::restore, label + ": Expand expands the chat");
				expect(!splitter->widget(2)->isVisible() || !Window->document_column()->isVisible(), label + ": the expanded chat covers the code");
				expect(splitter->sizes().at(0) == before.at(0) && splitter->sizes().at(1) == before.at(1), label + ": the drawers on the left keep their widths");
				const auto gap = edge(aCovering) - (edge(*files) + files->width());
				if (gap < 0 || gap > splitter->handleWidth()) {
					Faults.push_back(label + ": the expanded chat starts " + std::to_string(gap) + " px from where the drawers on the left end");
				}
				judge_surface(aSurface, label + "-expanded", aSurface.width(), true);
				aHeader.expand_tool()->click();
				settle();
				expect(!Window->chat_expansion().Expanded.has_value() && splitter->sizes() == before && splitter->widget(2)->isVisible() && Window->document_column()->isVisible(), label + ": Restore puts the window back as it was");
			}
			Window->resize(size);
			settle();
		}

		/// RFC-BPR-0133. A state of a tour part's chat: a page of the drawer's
		/// Tour tab, at each of the drawer's widths. The drawer is never
		/// wider for it.
		void sweep_chat(const std::string& aState)
		{
			expect(chat()->isVisibleTo(drawer()) && chat()->in_drawer() && Window->tour_chats()->page() == core::report_chats_page::chat, aState + ": the chat is the drawer's Tour tab's page");
			sweep_drawer(aState);
		}
	};

	void press_return(QPlainTextEdit& aComposer, const QString& aText)
	{
		aComposer.setPlainText(aText);
		QApplication::processEvents();
		QKeyEvent press{ QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier };
		QApplication::sendEvent(&aComposer, &press);
		QApplication::processEvents();
	}

	void open_review(qt::workbench_window& aWindow)
	{
		if (!aWindow.github_open_action()->isEnabled()) {
			aWindow.github_connect_action()->trigger();
		}
		wait([&] { return aWindow.github_open_action()->isEnabled(); }, "connected");
		aWindow.home_open_bar()->setText(QStringLiteral("bpr-fixtures/nested-folders#21"));
		aWindow.home_open_action()->trigger();
		wait([&] { return aWindow.review_ask_button()->isVisible() && aWindow.github_open_action()->isEnabled(); }, "the window shows the pull request");
	}

	void agent_ready(qt::workbench_window& aWindow)
	{
		// [[BPR-2660]]. The session checks by itself; a failed check is
		// printed and pressed again (`e2e::finish_agent_setup`, [[BPR-2532]]).
		if (const auto failure = e2e::finish_agent_setup(aWindow, e2e::agent_setup_first_check::session, "fixture agent")) {
			throw std::runtime_error{ *failure };
		}
		auto* const selector = aWindow.agent_panel()->profile_selector();
		if (const auto index = selector->findText(QStringLiteral("Fixture agent"), Qt::MatchStartsWith); index >= 0) {
			selector->setCurrentIndex(index);
		}
	}

	[[nodiscard]] auto tour_running(const qt::tour_agent_panel& aPanel) -> bool
	{
		return std::ranges::any_of(aPanel.session().Runs, [](const core::tour_agent_run& aRun) { return aRun.State == core::tour_agent_run_state::running; });
	}

	/// The button named \p aName that \p aRoot shows now: a part laid out
	/// again leaves its old buttons hidden until they are deleted.
	[[nodiscard]] auto shown_button(const QWidget& aRoot, const QString& aName) -> QAbstractButton*
	{
		for (auto* const button : aRoot.findChildren<QAbstractButton*>(aName)) {
			if (button->isVisibleTo(&aRoot)) {
				return button;
			}
		}
		return nullptr;
	}

	/// Whether \p aRoot shows the field a proposed text's source is written in.
	[[nodiscard]] auto shows_proposal_source(const QWidget& aRoot) -> bool
	{
		return std::ranges::any_of(aRoot.findChildren<QPlainTextEdit*>(QStringLiteral("tourProposalText")), [&aRoot](const QPlainTextEdit* aText) { return aText->isVisibleTo(&aRoot); });
	}

	/// Takes the keyboard off whatever the course's own gestures left it on.
	///
	/// \details The course presses buttons and fills fields by program. That
	/// leaves the keyboard where no pointer would: in the Agent tab's composer
	/// as the Tour tab opens, or on a tool the next state disables. Qt then
	/// hands it to the next button as if Tab had been pressed, and that button
	/// wears a keyboard focus ring no person driving with the pointer sees.
	/// Where the window itself gives the keyboard to a control (a question's
	/// safe answer, a field opened to write in) it is left there.
	/// [[BPR-2458]]. The right drawer's tabs that show, by their place in
	/// the tray's row: Comments (Chats beside a report), Tour, Agent.
	[[nodiscard]] auto shown_tray_tabs(const qt::workbench_window& aWindow) -> std::vector<int>
	{
		auto        shown = std::vector<int>{ };
		const auto* tabs  = aWindow.tray_tabs();
		for (auto index = 0; index < tabs->count(); ++index) {
			if (tabs->isTabVisible(index)) {
				shown.push_back(index);
			}
		}
		return shown;
	}

	void leave_no_keyboard_behind()
	{
		if (auto* const held = QApplication::focusWidget(); held != nullptr) {
			held->clearFocus();
		}
	}

	/// RFC-BPR-0133. Drafts the tour on the fixture agent and adds its two
	/// stops, judging the tour's tab in each state a person passes on the
	/// way: the author's invitation in the drawer, the empty tab with no chat
	/// beside it, the draft running, its proposal waiting, a proposed text
	/// being edited, Reset tour asked and done, and one stop added while the
	/// other waits.
	void draft_tour(course& aRun)
	{
		auto& window = *aRun.Window;
		leave_no_keyboard_behind();
		auto* const editor = window.tour_editor();
		auto* const tour   = editor->tour_agent();
		auto* const page   = window.tour_document();
		auto* const drawer = aRun.drawer();
		const auto  shows  = [page](const QWidget* const aPart) { return aPart != nullptr && aPart->isVisibleTo(page); };
		wait([&] { return editor->shown().Draft && !editor->shown().Loading; }, "the tour is loaded");
		// The author with no tour: the drawer's Tour tab is one sentence and
		// Prepare review tour, with none of the writer's controls.
		expect(window.tour_writing_offered() && window.prepare_tour_action()->isVisible() && window.add_tour_stop_action()->isVisible(), "the pull request's author is offered Prepare review tour and Add tour stop: writing " + std::to_string(window.tour_writing_offered()) + ", prepare " + std::to_string(window.prepare_tour_action()->isVisible()) + ", add " + std::to_string(window.add_tour_stop_action()->isVisible()));
		window.tray_tabs()->setCurrentIndex(1);
		wait([&] { return window.tour_drawer_content() == core::tour_drawer_content::invitation && window.tour_invitation()->isVisibleTo(drawer); }, "the author with no tour is invited to prepare one");
		expect(!tour->isVisibleTo(drawer) && !editor->isVisibleTo(drawer), "the drawer holds none of the writer's controls");
		leave_no_keyboard_behind();
		aRun.sweep_drawer("tour-invitation");
		// Prepare review tour: the tour's tab in front, in Author, both
		// drawers kept; the drawer's Tour tab says how to start a chat.
		const auto wide = drawer->width();
		window.tour_invitation()->findChild<QPushButton*>(QStringLiteral("workbenchTourInvitationPrepare"))->click();
		wait([&] { return window.tour_tab_shown() && window.current_modality() == qt::review_modality::author && shows(tour->draft_button()) && tour->draft_button()->isEnabled(); }, "Prepare review tour opens the tour's tab in Author");
		expect(editor->mode() == qt::tour_editor_mode::document && editor->document_title()->text() == QStringLiteral("Tour of #21") && shows(editor->document_title()), "the tab's document is titled Tour of #21: " + editor->document_title()->text().toStdString());
		expect(window.findChild<QWidget*>(QStringLiteral("workbenchTourPage")) == nullptr && window.findChild<QWidget*>(QStringLiteral("workbenchTourPageBack")) == nullptr && window.findChild<QSplitter*>(QStringLiteral("workbenchTourChatSplit")) == nullptr
				   && window.findChild<QWidget*>(QStringLiteral("workbenchExpandTourTool")) == nullptr,
			   "no tour page, Back to the code, Expand or chat column remains");
		leave_no_keyboard_behind();
		aRun.judge_tab("tour-tab-empty");
		// [[BPR-2458]]. The owner: "there should be only tour when the tour
		// document is active." No tab is chosen for it: Tour is the one tab.
		wait([&] { return window.tour_drawer_content() == core::tour_drawer_content::chats && window.tour_chats()->isVisibleTo(drawer) && window.tour_chats()->page() == core::report_chats_page::empty; }, "beside the tour's tab the drawer's Tour tab says how to start a chat");
		expect(window.drawer_tabs().Context == core::drawer_context::tour && shown_tray_tabs(window) == std::vector{ 1 } && window.tray_tabs()->currentIndex() == 1 && window.tray_tabs()->tabText(1) == QStringLiteral("Tour")
				   && window.tray_tabs()->isVisibleTo(drawer) && !window.author_tabs()->isVisibleTo(drawer),
			   "beside the tour's tab the drawer has one tab, Tour: Author's Workflow and Agent are not beside it");
		expect(drawer->width() == wide, "the tour's one tab leaves the drawer its width: " + std::to_string(drawer->width()) + " of " + std::to_string(wide));
		expect(window.tour_chats()->heading()->text() == QStringLiteral("Chats about this tour"), "in the tour's words: " + window.tour_chats()->heading()->text().toStdString());
		aRun.sweep_drawer("tour-chats-empty");
		aRun.drag_drawer(wide);
		// The draft, held open while its state is judged.
		aRun.hold_turns();
		tour->draft_button()->click();
		wait([&] { return tour_running(*tour) && tour->draft_button()->text() == QStringLiteral("Stop drafting"); }, "the draft runs");
		aRun.judge_tab("tour-tab-drafting");
		expect(tour_running(*tour) && tour->draft_button()->text() == QStringLiteral("Stop drafting"), "the draft still ran while it was judged");
		aRun.release_turns();
		wait([&] {
			const auto& runs = tour->session().Runs;
			return !runs.empty() && runs.back().Request == core::tour_agent_request::draft_tour && runs.back().State != core::tour_agent_run_state::running;
		},
			 "the draft ends");
		expect(tour->session().Runs.back().State == core::tour_agent_run_state::answered, "the fixture agent drafts the tour: " + tour->transcript_text().toStdString());
		// The proposal, before any of it is applied: two proposed stops wait
		// in the tour, each with its own choices, under Apply all.
		const auto proposed = [&] {
			return shows(tour->accept_all_button()) && shows(tour->accept_button(0U)) && shows(tour->accept_button(1U)) && shows(tour->edit_button(0U)) && shown_button(*page, QStringLiteral("tourProposalDiscard")) != nullptr;
		};
		wait(proposed, "the draft's two stops are proposed, each with its choices, under Apply all");
		aRun.judge_tab("tour-tab-proposal");
		// [[BPR-2459]]. The tab in front with the keyboard nowhere: ⌘= scales
		// the tab's document, its proposed parts included. Judged at twice
		// the size, then back.
		leave_no_keyboard_behind();
		const auto title = editor->document_title()->font().pointSizeF();
		aRun.zoom_text(nullptr, 200U);
		expect(std::abs(editor->document_title()->font().pointSizeF() - title * 2.0) < 0.05, "the tab's title is at twice its size: " + std::to_string(editor->document_title()->font().pointSizeF()) + " of " + std::to_string(title));
		aRun.judge_tab("tour-tab-proposal-text-200");
		aRun.zoom_text(nullptr, core::actual_text_zoom_percent);
		// Its text edited: the proposed explanation's Markdown in a field.
		tour->edit_button(0U)->click();
		wait([&] { return shows(tour->proposal_editor(0U)); }, "a proposed stop's text opens as its Markdown source");
		aRun.judge_tab("tour-tab-proposal-editing");
		tour->edit_button(0U)->click();
		wait([&] { return !shows(tour->proposal_editor(0U)); }, "and shows as it will read again");
		// Reset tour asks first, and then offers its undo.
		expect(tour->reset_button()->isEnabled(), "Reset tour is offered over a waiting proposal: " + tour->reset_button()->toolTip().toStdString());
		tour->reset_button()->click();
		wait([&] { return shows(tour->reset_confirm()) && shows(tour->reset_confirm_button()); }, "Reset tour asks first");
		aRun.judge_tab("tour-tab-reset-asked");
		tour->reset_confirm_button()->click();
		wait([&] { return shows(tour->reset_done()) && shows(tour->undo_reset_button()) && tour->accept_button(0U) == nullptr; }, "the tour is reset and Undo reset is offered");
		aRun.judge_tab("tour-tab-reset-done");
		tour->undo_reset_button()->click();
		wait(proposed, "Undo reset brings the proposal back");
		// One proposed stop added: it is the tour's, and asks for its Accept,
		// while the other still waits. Apply all is for two or more.
		tour->accept_button(0U)->click();
		wait([&] { return editor->shown().Draft && editor->shown().Draft->Stops.size() == 1U && !editor->shown().Saving && tour->accept_button(0U) == nullptr && shows(tour->accept_button(1U)); },
			 "the first proposed stop is the tour's and the second still waits");
		aRun.judge_tab("tour-tab-proposal-one-added");
		tour->accept_button(1U)->click();
		wait([&] { return editor->shown().Draft && editor->shown().Draft->Stops.size() >= 2U && !editor->shown().Saving; }, "the draft's two stops are the tour's");
		expect(drawer->width() == wide, "nothing of the drafting changed the drawer's width: " + std::to_string(drawer->width()) + " of " + std::to_string(wide));
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	qputenv("QT_QPA_PLATFORM", qEnvironmentVariableIsSet("QT_QPA_PLATFORM") ? qgetenv("QT_QPA_PLATFORM") : QByteArray{ "offscreen" });
	// A slow turn of the fixture agent ("Take your time") runs about twenty
	// seconds: long enough to drag the drawer through its widths while it
	// runs. The application hands an agent only the environment names its
	// profile allows, so the agent's own pace cannot be set from here; a turn
	// that must outlast a look is held open instead (`course::hold_turns`).
	QApplication qtApplication{ argc, argv };
	if (argc < 2) {
		std::cerr << "usage: composed_drawer_fit_public_path FIXTURE_AGENT\n";
		return EXIT_FAILURE;
	}
	const auto    agent = std::filesystem::path{ argv[1] };
	QTemporaryDir data;
	auto          dataRoot = e2e::private_data_root(data);
	if (!dataRoot) {
		std::cerr << "private data root refused\n";
		return EXIT_FAILURE;
	}
	auto search = e2e::stub_claude_search(std::filesystem::path{ data.path().toStdString() } / "fixture-agent-search", agent);
	if (!search) {
		std::cerr << "fixture agent search refused\n";
		return EXIT_FAILURE;
	}
	const auto                            report = qEnvironmentVariableIsSet("BPR_COMPOSED_DRAWER_REPORT");
	auto                                  run    = course{ };
	std::unique_ptr<app::profile_desktop> desktop;
	try {
		check_the_checks();
		// Beside the course's own copy of the agent, in the course's own root.
		run.HoldFile = data.path() + QStringLiteral("/fixture-agent-search/hold-turns");
		if (const auto root = qEnvironmentVariable("BPR_COMPOSED_DRAWER_RENDER_ROOT"); !root.isEmpty()) {
			run.RenderFolder = QStringLiteral("%1/%2-%3").arg(root, QGuiApplication::platformName(), QApplication::style()->name().toLower());
			expect(QDir{ }.mkpath(run.RenderFolder), "the render folder exists");
			const auto scheme = QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark ? QStringLiteral("dark") : QStringLiteral("light");
			run.RenderPrefix  = QStringLiteral("%1-%2-%3-").arg(qEnvironmentVariable("BPR_COMPOSED_DRAWER_RENDER_TAG", QStringLiteral("drawer")), scheme).arg(qRound(qApp->devicePixelRatio() * 100.0));
		}
		auto options = app::detail::github_public_path_fixture_options{ .ApplicationDataRoot = dataRoot };
		// The course's own copy, which it alone can hold: a file beside the
		// built agent would hold every course that runs it.
		options.ClaudeAgentExecutable = std::filesystem::path{ data.path().toStdString() } / "fixture-agent-search" / ("claude" + agent.extension().string());
		options.ClaudeSearch          = search;
		// As an owner's look runs: the Fixture agent is a saved agent entry.
		options.FixtureAgentSession = true;
		// RFC-BPR-0133. The fixture's account opened the pull request: tour
		// writing, the tour's tab and its chats are the author's alone.
		// (`ViewerAuthors` names another fixture's viewer; this one's is jiayin.)
		options.PullRequestAuthor = application::github_actor_record{ .Actor = application::github_actor_id{ "U_fixture_jiayin" }, .Login = "jiayin" };
		// Nothing of this desktop reaches the screen when the course draws
		// natively: no menu bar item, and a notification is counted, not shown.
		// The fixture's first head, with its next push known to the server:
		// the course moves the pull request's head to it later.
		options.EpochPhase                       = app::detail::github_epoch_fixture_phase::seed;
		options.HiddenAttendedWindow             = true;
		options.CaptureSystemNotificationDisplay = true;
		auto terminal                            = false;
		desktop                                  = access::start_desktop(app::detail::github_public_path_fixture::returning_review_v1, std::move(options), [&](app::profile_desktop_startup_result aResult) {
			terminal = true;
			if (aResult) {
				run.Owner = *aResult;
			}
		});
		wait([&] { return terminal; }, "the profile owner starts");
		expect(run.Owner != nullptr, "the profile owner is admitted");
		run.Owner->show();
		wait([&] { return run.Owner->windows().size() == 1U; }, "the window is admitted");
		auto* const window = run.Owner->window(run.Owner->windows().front());
		run.Window         = window;
		window->resize(1440, 960);
		open_review(*window);
		// As an owner's look opens: Review, on the renderer, with the
		// comparison and both drawers.
		auto step  = app::detail::course_modality_step{ };
		step.Needs = app::detail::course_surfaces{ .Comparison = true, .FilesDrawer = true, .ConversationsDrawer = true };
		wait([&] { return access::enter_course_modality(*run.Owner, step) != app::detail::course_modality_result::pending; }, "the course enters Review");
		expect(step.Result == app::detail::course_modality_result::entered, "Review shows the comparison and both drawers");
		const auto path = QStringLiteral("src/engine/renderer.cpp");
		wait([&] { return window->go_to_file_line(path, 12U, false) && window->active_document_path() == path; }, "the renderer opens at a line");
		agent_ready(*window);
		auto* const tab    = window->agent_tab();
		auto* const editor = window->tour_editor();
		auto* const chat   = editor->side_chat();
		auto* const panel  = editor->tour_agent();
		const auto  quiet  = [&] { return access::agent_invocation_evidence(*run.Owner).Quiescent && tab->state() != qt::agent_tab_state::working; };
		const auto  ask    = [&](const QString& aQuestion) {
			const auto turns = tab->turn_count();
			// A send before the window has lent the session the review's
			// authority is refused and said; it is sent again. A refusal
			// puts the keyboard in the field, which is the course's own
			// leftover: a person's question is sent once.
			const auto held   = QPointer<QWidget>{ QApplication::focusWidget() };
			auto       asking = QElapsedTimer{ };
			asking.start();
			while (tab->turn_count() == turns && tab->state() != qt::agent_tab_state::working && asking.elapsed() < 30000) {
				window->agent_tab()->question_editor()->setPlainText(aQuestion);
				QApplication::processEvents();
				window->agent_tab()->ask_button()->click();
				static_cast<void>(e2e::wait_until_plain([&] { return tab->turn_count() > turns || tab->state() == qt::agent_tab_state::working; }, std::chrono::milliseconds{ 1500 }));
			}
			expect(tab->turn_count() > turns || tab->state() == qt::agent_tab_state::working, "the question is sent: " + aQuestion.toStdString());
			if (QApplication::focusWidget() != held) {
				if (held != nullptr) {
					held->setFocus(Qt::OtherFocusReason);
				} else {
					leave_no_keyboard_behind();
				}
			}
		};

		// ---- Comments ------------------------------------------------------
		window->tray_tabs()->setCurrentIndex(0);
		settle();
		run.sweep_drawer("comments");

		// ---- The Agent tab -------------------------------------------------
		window->open_agent_question();
		settle();
		run.sweep_drawer("agent-ready");
		ask(QStringLiteral("What does this change do?"));
		wait([&] { return quiet() && tab->turn_count() >= 1U; }, "the first question is answered");
		run.sweep_drawer("agent-answered");
		// Expand: the Agent tab over the code, up to the Files drawer.
		run.sweep_expanded("agent-answered-expanded", *tab->header(), *run.drawer(), *run.drawer());
		// The text zoom from the Agent tab's question field: the answer, its
		// card and the field at one and a half and at twice the size, then
		// Comments at twice; Actual Size from the field again.
		{
			run.zoom_text(tab->question_editor(), 150U);
			leave_no_keyboard_behind();
			run.sweep_drawer("agent-answered-text-150");
			run.zoom_text(tab->question_editor(), 200U);
			leave_no_keyboard_behind();
			run.sweep_drawer("agent-answered-text-200");
			window->tray_tabs()->setCurrentIndex(0);
			settle();
			run.sweep_drawer("comments-text-200");
			window->open_agent_question();
			run.zoom_text(tab->question_editor(), core::actual_text_zoom_percent);
			leave_no_keyboard_behind();
			expect(window->zoom_target() == core::zoom_target::code, "with the keyboard nowhere and the code in front, the commands zoom the code again");
		}
		// The keyboard on the answer's link. Tab from the answer's words
		// reaches the place the answer names, which wears the window's focus
		// ring; none of its words are selected.
		{
			auto* const answer = tab->turn_answer_view(0U);
			expect(answer != nullptr && answer->rendered_view()->isVisibleTo(run.drawer()), "the first answer reads in the Agent tab");
			auto* const reader = answer->rendered_view();
			reader->setFocus(Qt::TabFocusReason);
			tests::window_system_key(*reader, Qt::Key_Tab);
			settle();
			const auto on = [answer] { return answer->keyboard_link().toStdString(); };
			expect(reader->hasFocus() && on() == "src/engine/renderer.cpp:12", "Tab reaches the place the answer names: the keyboard is on \"" + on() + "\"");
			expect(!reader->textCursor().hasSelection(), "and selects none of its words: \"" + reader->textCursor().selectedText().toStdString() + "\" is selected");
			run.Shown = answer;
			run.sweep_drawer("agent-answer-link-keyboard");
			run.Shown = nullptr;
			expect(reader->hasFocus() && on() == "src/engine/renderer.cpp:12" && !reader->textCursor().hasSelection(), "the keyboard stays on the link while the drawer is dragged; it is on \"" + on() + "\"");
			leave_no_keyboard_behind();
		}
		// The offered review carries the Findings report contract. Typing
		// its label into the question field requests an ordinary answer.
		tab->send_prompt(QStringLiteral("agent-tab.review-pull-request"));
		wait([&] { return quiet() && tab->turn_count() >= 2U; }, "the review is answered");
		run.sweep_drawer("agent-report");
		// The report in front, and Comments beside it. The owner: "Scrolling
		// comments drawer for another file while on the review tab feels
		// broken [...] we need to not draw comments drawer for another file
		// when on the review tab." Then, 2026-11-30: "Actually I'm thinking
		// now that when a report is open maybe the drawer should just contain
		// the side chat sessions." The drawer holds none of the file behind
		// the report: it says how to start a chat; Ask follow-up on a finding
		// opens its chat there, with the tray on the Agent tab before, and
		// the report keeps its width; closed, the chat is a row of the
		// report's chats, which opens it again. With the file in front the
		// file's comments are back.
		{
			auto* const card = tab->turn_report_card(tab->turn_count() - 1U);
			expect(card != nullptr && card->findChild<QPushButton*>(QStringLiteral("agentTurnReportOpen")) != nullptr, "the review is a report card with its Open report row");
			card->findChild<QPushButton*>(QStringLiteral("agentTurnReportOpen"))->click();
			const auto besideCode = run.drawer()->width();
			wait([&] { return window->report_shown(); }, "the report opens in front");
			settle();
			// [[BPR-2458]]. The owner, of this drawer: "I think the drawer's
			// tabs need to get swapped out depending on which document tab is
			// active." Opened from the Agent tab, the report has its chats
			// beside it and nothing else: no tab is chosen for them, and the
			// Agent tab it was opened from is the code's.
			expect(window->drawer_tabs().Context == core::drawer_context::report && shown_tray_tabs(*window) == std::vector{ 0 } && window->tray_tabs()->currentIndex() == 0 && window->tray_tabs()->tabText(0) == QStringLiteral("Chats")
					   && !tab->isVisibleTo(run.drawer()),
				   "beside the report the drawer has one tab, Chats, and no Agent tab: \"" + window->tray_tabs()->tabText(0).toStdString() + "\"");
			expect(run.drawer()->width() == besideCode, "the swap leaves the drawer its width: " + std::to_string(run.drawer()->width()) + " of " + std::to_string(besideCode));
			auto* const conversations = window->conversation_panel();
			auto* const chats         = window->report_chats();
			expect(conversations->beside_report() && chats->isVisible() && chats->page() == core::report_chats_page::empty && chats->empty_label()->isVisible() && !conversations->cards()->isVisible(),
				   "beside the report the Comments drawer holds no file's comments; it says how to start a chat");
			run.sweep_drawer("report-chats-empty");
			// The report in front is text: with the keyboard nowhere, ⌘=
			// scales it. Judged at twice the size, then back.
			leave_no_keyboard_behind();
			run.judge_page(*window->report_view(), "report");
			run.zoom_text(nullptr, 200U);
			run.judge_page(*window->report_view(), "report-text-200");
			run.sweep_drawer("report-chats-empty-text-200");
			run.zoom_text(nullptr, core::actual_text_zoom_percent);

			auto* const reportView = window->report_view();
			const auto  wide       = reportView->width();
			const auto  asked      = std::ranges::find_if(reportView->findings(), [&reportView](const core::report_finding& aFinding) { return reportView->finding_request(aFinding.Outline).has_value() && !aFinding.Path.empty(); });
			expect(asked != reportView->findings().end(), "the report has a finding to ask about");
			const auto outline = asked->Outline;
			// The drawer is closed first: Ask follow-up opens it. A tab of
			// the code's turned to beside the report does not show there.
			window->tray_tabs()->setCurrentIndex(2);
			settle();
			expect(window->tray_tabs()->currentIndex() == 0 && shown_tray_tabs(*window) == std::vector{ 0 } && window->report_shown() && !tab->isVisibleTo(run.drawer()), "the Agent tab turned to beside the report stays out of its drawer");
			window->conversations_drawer_toggle_action()->trigger();
			wait([&] { return !chats->isVisibleTo(window); }, "the drawer closes beside the report");
			expect(reportView->press(outline, qt::report_link::ask), "Ask follow-up is pressed on the report's finding");
			auto* const item = window->item_side_chat();
			wait([&] { return item->isVisible() && item->in_drawer() && chats->page() == core::report_chats_page::chat && !item->history_button()->property("loading").toBool(); },
				 "the finding's chat opens in the drawer beside the report and reads its sessions");
			expect(window->tray_tabs()->currentIndex() == 0 && shown_tray_tabs(*window) == std::vector{ 0 } && item->isVisibleTo(run.drawer()) && !item->resize_handle()->isVisible(),
				   "Ask follow-up opens the drawer on the report's chats; the chat is the drawer's, with no seam of its own");
			expect(window->report_shown() && reportView->width() == wide, "the report keeps its width: " + std::to_string(reportView->width()) + " of " + std::to_string(wide));
			const auto before = item->answers().size();
			item->composer()->setPlainText(QStringLiteral("Is this worth blocking the pull request for?"));
			item->send_button()->click();
			wait([&] { return item->answers().size() > before && !item->running(); }, "the finding's chat is answered in the drawer");
			leave_no_keyboard_behind();
			run.sweep_drawer("report-chat-answered");
			// Expand: the report's chat in the drawer widens the drawer over
			// the report, up to the Files drawer, as the Agent tab does.
			run.sweep_expanded("report-chat-answered-expanded", *item->header(), *run.drawer(), *run.drawer());
			expect(reportView->width() == wide, "restored, the report has its width again: " + std::to_string(reportView->width()) + " of " + std::to_string(wide));

			// [[BPR-2465]]. Asked to move the finding, the chat shows the
			// proposed change with its choices, Apply and Discard: a state a
			// person stops at, judged before either is pressed.
			item->composer()->setPlainText(QStringLiteral("move it to line 13"));
			item->send_button()->click();
			wait([&] { return item->answers().size() > before + 1U && !item->running() && item->edit_card() != nullptr && item->edit_target_text() != QStringLiteral("Checking the file's lines\u2026"); },
				 "the finding's chat proposes the move and its place is judged: " + item->edit_target_text().toStdString() + " | " + item->status_text().toStdString());
			// A card made in a shown chat is shown by a queued event, which
			// Windows can deliver after the turn that made it.
			const auto choices = [&] {
				return item->edit_card() != nullptr && item->edit_apply_button()->isVisibleTo(run.drawer()) && item->edit_discard_button()->isVisibleTo(run.drawer())
					&& item->edit_finding_choice()->isVisibleTo(run.drawer()) && item->edit_comment_choice()->isVisibleTo(run.drawer());
			};
			wait(choices, "the proposed change's card is shown");
			expect(choices(), "the proposed change shows its choices, Apply and Discard in the drawer");
			leave_no_keyboard_behind();
			run.sweep_drawer("report-chat-proposed-change");
			item->edit_discard_button()->click();
			wait([&] { return item->edit_card() == nullptr; }, "Discard drops the proposed change");

			item->close_button()->click();
			wait([&] { return !item->isVisible() && chats->page() == core::report_chats_page::list && chats->rows().size() == 1U; }, "closed, the chat is the one row of the report's chats");
			expect(chats->rows().front().Activity == core::item_chat_activity::read && chats->rows().front().Rounds == 2U && !chats->rows().front().Excerpt.empty(),
				   "its row says its two questions and what was answered, and nothing unread: it was read in the drawer");
			leave_no_keyboard_behind();
			run.Shown = chats->row_button(0U);
			run.sweep_drawer("report-chats-list");
			run.Shown = nullptr;
			chats->row_button(0U)->click();
			wait([&] { return item->isVisible() && chats->page() == core::report_chats_page::chat && item->answers().size() == before + 2U; }, "its row opens the chat again, with its rounds");
			item->close_button()->click();
			wait([&] { return !item->isVisible() && chats->page() == core::report_chats_page::list; }, "and it closes back to the list");
			leave_no_keyboard_behind();

			wait([&] { return window->go_to_file_line(path, 12U, false) && window->active_document_path() == path && !window->report_shown(); }, "the renderer is in front again");
			settle();
			// The file's own tabs are back, on the Agent tab the report was
			// opened from; and Comments holds the file's comments again.
			expect(window->drawer_tabs().Context == core::drawer_context::code && shown_tray_tabs(*window) == (std::vector{ 0, 1, 2 }) && window->tray_tabs()->currentIndex() == 2 && tab->isVisibleTo(run.drawer()),
				   "with the file in front the drawer has Comments, Tour and Agent again, on the Agent tab it was left on: tab " + std::to_string(window->tray_tabs()->currentIndex()));
			window->tray_tabs()->setCurrentIndex(0);
			settle();
			expect(!conversations->beside_report() && conversations->cards()->isVisible() && window->tray_tabs()->accessibleTabName(0).startsWith(QStringLiteral("Comments")), "with the file in front the Comments drawer holds its comments again");
			window->open_agent_question();
			settle();
		}
		// Finding cards no report holds. An answer that is not a review
		// brings its findings as cards under it in the Agent tab itself, each
		// with Draft, Dismiss and Ask follow-up in a row. Three buttons side
		// by side were wider than a 280 pixel drawer leaves a card, and no
		// state of this course showed one: a review's findings are its
		// report's. Open, then one dismissed and saying so beside its Undo.
		{
			const auto turn = tab->turn_count();
			ask(QStringLiteral("Any findings worth a comment? Return a bpr-findings block."));
			wait([&] { return quiet() && tab->turn_count() > turn && tab->turn_cards(turn).size() == 3U; }, "an answer with findings brings three finding cards under it");
			const auto shown = [&run](const QWidget* const aCard) { return aCard != nullptr && aCard->isVisibleTo(run.drawer()); };
			for (const auto* const card : tab->turn_cards(turn)) {
				expect(shown(card) && shown(card->findChild<QPushButton*>(QStringLiteral("agentFindingDraftComment"))) && shown(card->findChild<QPushButton*>(QStringLiteral("agentFindingDismiss")))
						   && shown(card->findChild<QPushButton*>(QStringLiteral("agentFindingFollowUp"))),
					   "each finding is an open card in the Agent tab, with Draft, Dismiss and Ask follow-up");
			}
			run.Shown = tab->turn_cards(turn).front();
			run.sweep_drawer("agent-finding-cards-open");
			auto* const second = tab->turn_cards(turn).at(1U);
			second->findChild<QPushButton*>(QStringLiteral("agentFindingDismiss"))->click();
			settle();
			expect(shown(second->findChild<QPushButton*>(QStringLiteral("agentFindingUndo"))) && shown(second->findChild<QLabel*>(QStringLiteral("agentFindingState"))), "a dismissed card says so beside its Undo");
			run.Shown = second;
			run.sweep_drawer("agent-finding-card-dismissed");
			run.Shown = nullptr;
			leave_no_keyboard_behind();
			// RFC-BPR-0130. The side chat about one item, beside the code: a
			// finding's Ask follow-up opens it. It wears the one header (the
			// kind of item and its place, Show, History, close).
			auto* const follow = tab->turn_cards(turn).front()->findChild<QPushButton*>(QStringLiteral("agentFindingFollowUp"));
			expect(follow != nullptr && follow->isEnabled(), "the first finding offers Ask follow-up");
			follow->click();
			auto* const item = window->item_side_chat();
			wait([&] { return item != nullptr && item->isVisible() && !item->history_button()->property("loading").toBool(); }, "the finding's side chat opens beside the code and reads its sessions");
			const auto answers = item->answers().size();
			item->composer()->setPlainText(QStringLiteral("Is this worth a comment on the pull request?"));
			item->send_button()->click();
			wait([&] { return item->answers().size() > answers && !item->running(); }, "the finding's side chat is answered");
			// RFC-BPR-0130 stage 7: it keeps sessions, so its header has
			// History (Copy conversation is History's), and the round it was
			// asked is its session's first turn there.
			expect(item->history_button()->isVisibleTo(item) && !item->copy_chat_button()->isVisibleTo(item) && item->close_button()->isVisibleTo(item),
				   "the item's chat has History and close in its header, and no Copy of its own");
			wait([&] { return item->history_menu()->rows()->ids().size() == 1U && item->history_menu()->rows()->turns(item->history_menu()->rows()->selected()) == 1U; },
				 "the item's chat keeps its round as its session's turn, in History");
			leave_no_keyboard_behind();
			run.sweep_item_chat("item-chat-answered");
			// Expand: the item's chat over the report, up to the Files drawer.
			run.sweep_expanded("item-chat-answered-expanded", *item->header(), *item, *item);
			run.zoom_text(item->composer(), 200U);
			leave_no_keyboard_behind();
			run.sweep_item_chat("item-chat-answered-text-200");
			run.zoom_text(item->composer(), core::actual_text_zoom_percent);
			leave_no_keyboard_behind();
			item->close_button()->click();
			wait([&] { return !item->isVisible(); }, "the item's chat closes from its header");
			leave_no_keyboard_behind();
		}
		// [[BPR-2528]]. The slow turn is held while its states are judged:
		// its twenty seconds are shorter than a Windows Debug drag through
		// the drawer's widths.
		run.hold_turns();
		ask(QStringLiteral("Take your time and read the renderer."));
		wait([&] { return tab->state() == qt::agent_tab_state::working; }, "the slow turn runs");
		const auto longWords = QStringLiteral("Explain why the renderer clamps the resize before the next frame and whether the shaders under src/engine/shaders/post still compile");
		press_return(*window->agent_tab()->question_editor(), longWords);
		press_return(*window->agent_tab()->question_editor(), QStringLiteral("And is src/engine/shaders/post/a-rather-long-directory-name/bloom.frag still read?"));
		wait([&] { return tab->queue_list()->isVisible(); }, "two follow-ups wait in the Agent tab's pending list");
		window->agent_tab()->question_editor()->setPlainText(QStringLiteral("One more, typed while it runs"));
		settle();
		// RFC-BPR-0130 stage 2 (AC05): the one rule. Words typed while the
		// turn runs would follow it, so Send queues or steers and Stop stands
		// beside it; with the field empty, Send is Stop.
		expect(composes_the_one_way(*tab->ask_button(), QStringLiteral("agentStop")), "the Agent tab's Send queues or steers words typed while its turn runs, with Stop beside it");
		run.sweep_drawer("agent-queue");
		expect(tab->state() == qt::agent_tab_state::working, "the slow turn still ran while the drawer was dragged");
		window->agent_tab()->question_editor()->clear();
		settle();
		expect(!tab->queue_list()->isVisible() || tab->state() != qt::agent_tab_state::working || stops_in_place(*tab->ask_button(), QStringLiteral("agentStop")),
			   "with nothing typed while the turn runs, the Agent tab's Send is Stop");
		run.release_turns();
		wait([&] { return quiet() && !tab->queue_list()->isVisible(); }, "the queued follow-ups go and are answered");
		// A run that stops for a reason of its own: the agent's process ends
		// before it answers. Its report stands on the question field, under
		// the stopped turn, with Resend and Show the log; then the log shown.
		{
			const auto answered = tab->turn_count();
			ask(QStringLiteral("FIXTURE_CRASH What happens when the agent stops early?"));
			wait([&] { return quiet() && tab->state() == qt::agent_tab_state::stopped && tab->banner()->isVisibleTo(run.drawer()) && tab->banner_first_button()->isVisibleTo(run.drawer()); }, "the agent stops before answering and the tab says so");
			auto* const log = tab->findChild<QWidget*>(QStringLiteral("agentStateLog"));
			expect(tab->banner_first_button()->text() == QStringLiteral("Resend") && tab->banner_second_button()->text() == QStringLiteral("Show the log") && log != nullptr && !log->isVisibleTo(run.drawer()),
				   "the stopped card offers Resend and Show the log: " + tab->banner_text().toStdString());
			expect(tab->banner_docked(), "the stopped card stands on the question field, in view wherever the thread is scrolled");
			expect(std::ranges::all_of(tab->suggestion_buttons(), [](const QPushButton* aPrompt) { return aPrompt->isEnabled(); }), "a run that stopped for a reason of its own leaves the suggested prompts to press");
			run.Shown = tab->banner();
			run.sweep_drawer("agent-stopped");
			tab->banner_second_button()->click();
			wait([&] { return log->isVisibleTo(run.drawer()) && tab->banner_second_button()->text() == QStringLiteral("Hide the log"); }, "Show the log shows what the agent wrote");
			run.Shown = tab->banner();
			run.sweep_drawer("agent-stopped-log");
			run.Shown = nullptr;
			expect(tab->banner_first_button()->isVisibleTo(run.drawer()) && tab->banner_first_button()->isEnabled(), "Resend stays to press beside the log");
			tab->banner_second_button()->click();
			wait([&] { return !log->isVisibleTo(run.drawer()); }, "Hide the log folds it again");
			// The stopped turn deleted: its report goes with it.
			auto* const remove = tab->turn_delete_button(tab->turn_count() - 1U);
			expect(remove != nullptr && remove->isVisibleTo(run.drawer()), "the stopped turn offers Delete");
			remove->click();
			wait([&] { return tab->turn_count() == answered && !tab->banner()->isVisibleTo(run.drawer()); }, "the stopped turn is deleted and its report goes");
			leave_no_keyboard_behind();
		}

		// ---- The tour's tab, its chats in the drawer, and the follower ------
		draft_tour(run);
		auto* const page  = window->tour_document();
		auto* const chats = window->tour_chats();
		const auto  stop  = core::tour_thread{ .Kind = core::tour_thread_kind::stop, .Stop = editor->shown().Draft->Stops.front().Id };
		const auto  whole = core::tour_thread{ };
		const auto  shows = [page](const QWidget* const aPart) { return aPart != nullptr && aPart->isVisibleTo(page); };
		editor->go_to_stop(stop.Stop);
		// The document: every stop a card with its title, its place, its
		// explanation and its own lines.
		wait([&] {
			for (auto row = 0; row < editor->outline()->count(); ++row) {
				const auto* const reader = editor->stop_card_reader(row);
				const auto* const lines  = editor->stop_card_lines(row);
				if (editor->stop_card_at(row) == nullptr || reader == nullptr || !reader->isVisibleTo(page) || lines == nullptr || !lines->isVisibleTo(page) || lines->permalink_snippets_shown() != 1U) {
					return false;
				}
			}
			return editor->outline()->count() == 2;
		},
			 "every stop of the tour's tab shows its explanation and its own lines");
		expect(window->tour_tab_shown() && window->files_drawer()->isVisible() && run.drawer()->isVisible(), "both drawers stay beside the tour's tab");
		leave_no_keyboard_behind();
		run.judge_tab("tour-tab");
		// [[BPR-2459]], owner on the look of 2026-12-01: "No author tour
		// document isn't affected". With the keyboard in the tab, ⌘= scales
		// its document: titles, explanations and their code, the stop's
		// fields. Judged at twice the size, then back; the follower in the
		// drawer is the drawer's and keeps the interface's size.
		run.zoom_text(editor->outline(), 200U);
		expect(qt::text_zoom_root_of(*editor->stop_card_reader(0)) == editor, "the tour's tab is a reading surface");
		// The stop's number grows with the text, and its ring with it.
		if (const auto* const ring = shown_button(*page, QStringLiteral("tourStopCollapse")); ring != nullptr) {
			expect(ring->width() == 2 * 22 + 4, "the open stop's ring is twice its size at twice the text: " + std::to_string(ring->width()));
		}
		leave_no_keyboard_behind();
		run.judge_tab("tour-tab-text-200");
		editor->begin_stop_edit();
		wait([&] { return editor->stop_view().Mode == core::tour_stop_view_mode::edit && shows(editor->stop_body()); }, "the pencil opens the stop's fields at twice the size");
		run.Shown = editor->stop_body();
		run.judge_tab("tour-tab-stop-editing-text-200");
		for (const auto* const name : { "tourStopCancel", "tourStopSave" }) {
			const auto* const button = shown_button(*page, QString::fromLatin1(name));
			expect(button != nullptr && button->width() >= button->sizeHint().width() && button->width() > button->fontMetrics().horizontalAdvance(button->text()),
				   std::string{ name } + " holds its words at twice the size: " + (button != nullptr ? std::to_string(button->width()) + " for " + std::to_string(button->sizeHint().width()) : std::string{ "not shown" }));
		}
		run.Shown = nullptr;
		editor->cancel_stop_edit();
		wait([&] { return editor->stop_view().Mode != core::tour_stop_view_mode::edit; }, "the stop is read again");
		leave_no_keyboard_behind();
		run.zoom_text(nullptr, core::actual_text_zoom_percent);
		// The stop written: its title and explanation in fields, with the
		// card's tools; then Remove stop, which Undo takes back.
		editor->begin_stop_edit();
		wait([&] { return editor->stop_view().Mode == core::tour_stop_view_mode::edit && shows(editor->stop_body()) && shows(editor->stop_remove_button()); }, "the pencil opens the stop's fields");
		run.Shown = editor->stop_body();
		run.judge_tab("tour-tab-stop-editing");
		// [[BPR-2679]]. Remove stop asks at the trash, and removes when the
		// author says so; Undo brings the stop back.
		editor->stop_remove_button()->click();
		wait([&] { return editor->remove_question() != nullptr && editor->remove_question()->isVisible(); }, "Remove stop asks first");
		expect(editor->shown().Draft->Stops.size() == 2U, "nothing is removed while it asks");
		{
			auto* const question = editor->remove_question();
			auto* const yes      = question->findChild<QAction*>(QStringLiteral("tourStopRemoveYes"));
			expect(yes != nullptr && yes->isEnabled(), "the question offers Remove stop");
			if (yes != nullptr) {
				yes->trigger();
			}
			question->close();
		}
		wait([&] { return editor->shown().Draft->Stops.size() == 1U; }, "Remove stop removes once the author says so");
		// A platform gives the keyboard back to the window when a menu
		// closes. The offscreen one made the menu the active window and
		// names no other after it (the Cocoa row needs none of this), so
		// the course does what the platform would.
		window->activateWindow();
		wait([&] { return QApplication::activeWindow() == window; }, "the window has the keyboard again after the question");
		run.Shown = nullptr;
		run.judge_tab("tour-tab-stop-removed");
		editor->findChild<QAction*>(QStringLiteral("tourUndo"))->trigger();
		wait([&] { return editor->shown().Draft->Stops.size() == 2U; }, "Undo brings the stop back");
		editor->cancel_stop_edit();
		wait([&] { return editor->stop_view().Mode != core::tour_stop_view_mode::edit && editor->shown().Draft->Stops.size() == 2U; }, "the stop is as it was");
		// The stop's chat toggle: its chat is the drawer's Tour tab's page,
		// with the keyboard in its composer, and the drawer keeps its width.
		// The drawer is closed first: the toggle opens it.
		const auto drawerWidth = run.drawer()->width();
		window->conversations_drawer_toggle_action()->trigger();
		wait([&] { return !chats->isVisibleTo(window); }, "the drawer closes");
		editor->toggle_side_chat(stop);
		wait([&] { return chat->isVisibleTo(run.drawer()) && chat->column_open() && chats->page() == core::report_chats_page::chat && chat->composer()->hasFocus(); }, "the stop's chat opens in the drawer's Tour tab, with the keyboard in its composer");
		expect(window->tour_tab_shown() && run.drawer()->width() == drawerWidth, "the chat leaves the tour's tab in front and the drawer its width: " + std::to_string(run.drawer()->width()) + " of " + std::to_string(drawerWidth));
		leave_no_keyboard_behind();
		run.sweep_chat("tour-stop-chat-new");
		const auto sends = [&](const QString& aText) {
			chat->composer()->setPlainText(aText);
			wait([&] { return chat->send_button()->accessibleName() == QStringLiteral("Send") && chat->send_button()->isEnabled(); }, "the tour agent is free: Send sends");
			press_return(*chat->composer(), aText);
		};
		const auto asked = [&](const core::tour_thread& aThread) {
			return std::ranges::count_if(panel->session().Runs, [&](const core::tour_agent_run& aRun) { return aRun.Request == core::tour_agent_request::ask && aRun.Thread == aThread; });
		};
		sends(QStringLiteral("Why does the renderer clear before it presents?"));
		wait([&] { return asked(stop) == 1 && !tour_running(*panel); }, "the stop's question is answered");
		run.sweep_chat("tour-stop-chat-answered");
		// Expand: the drawer, whose page the chat is, over the tour's tab.
		run.sweep_expanded("tour-stop-chat-answered-expanded", *chat->header(), *run.drawer(), *run.drawer());
		run.zoom_text(chat->composer(), 200U);
		leave_no_keyboard_behind();
		run.sweep_chat("tour-stop-chat-answered-text-200");
		run.zoom_text(chat->composer(), core::actual_text_zoom_percent);
		leave_no_keyboard_behind();
		// [[BPR-2528]]. Held while the column is dragged, as the Agent tab's.
		run.hold_turns();
		sends(QStringLiteral("Take your time: what does this stop show?"));
		wait([&] { return tour_running(*panel) && asked(stop) == 2; }, "the stop's slow question runs");
		press_return(*chat->composer(), longWords);
		press_return(*chat->composer(), QStringLiteral("Third: anything else?"));
		wait([&] { return chat->pending_list()->isVisible(); }, "two follow-ups wait in the stop's pending list");
		chat->composer()->setPlainText(QStringLiteral("Fourth, typed while it runs"));
		settle();
		expect(composes_the_one_way(*chat->send_button(), QStringLiteral("tourSideChatStop")), "the tour chat's Send queues or steers words typed while its turn runs, with Stop beside it");
		run.sweep_chat("tour-stop-chat-queue");
		expect(tour_running(*panel), "the stop's slow turn still ran while the column was dragged");
		run.release_turns();
		chat->composer()->clear();
		wait([&] { return asked(stop) == 4 && !tour_running(*panel); }, "the stop's queued follow-ups go and are answered");
		// Update this stop from this chat: the stop's explanation rewritten,
		// offered as a suggestion with its choices.
		const auto agentIsFree = [&] {
			chat->composer()->setPlainText(QStringLiteral("x"));
			wait([&] { return chat->send_button()->accessibleName() == QStringLiteral("Send") && chat->send_button()->isEnabled(); }, "the tour agent is free");
			chat->composer()->clear();
		};
		agentIsFree();
		expect(chat->can_update() && chat->request_update(), "Update this stop from this chat is asked");
		wait([&] { return asked(stop) == 5 && !tour_running(*panel) && chat->findChild<QPushButton*>(QStringLiteral("tourSideChatAccept")) != nullptr; }, "the update proposes the stop's new explanation");
		// The suggestion's choices as a proposed part's are in the tour: a
		// pencil and a trash, named in their tooltips, and Accept in words at
		// the row's right end. No Ask more: it opened the chat the card is in.
		{
			const auto* const accept = shown_button(*chat, QStringLiteral("tourSideChatAccept"));
			const auto* const pencil = dynamic_cast<const qt::quiet_tool_button*>(shown_button(*chat, QStringLiteral("tourSideChatEdit")));
			const auto* const trash  = dynamic_cast<const qt::quiet_tool_button*>(shown_button(*chat, QStringLiteral("tourSideChatDiscard")));
			expect(accept != nullptr && accept->text() == QStringLiteral("Accept"), "the suggestion's Accept is in words");
			expect(pencil != nullptr && pencil->text().isEmpty() && !pencil->icon().isNull() && pencil->accessibleName() == QStringLiteral("Edit text") && pencil->toolTip().startsWith(QStringLiteral("Edit text\n")), "Edit text is the pencil, named in its tooltip");
			expect(trash != nullptr && trash->text().isEmpty() && !trash->icon().isNull() && trash->accessibleName() == QStringLiteral("Discard") && trash->toolTip().startsWith(QStringLiteral("Discard\n")), "Discard is the trash, named in its tooltip");
			expect(shown_button(*chat, QStringLiteral("tourSideChatAskMore")) == nullptr, "the suggestion has no Ask more");
			const auto at = [&](const QAbstractButton* const aButton) { return QRect{ aButton->mapTo(chat, QPoint{ 0, 0 }), aButton->size() }; };
			expect(at(pencil).right() < at(trash).left() && at(trash).right() < at(accept).left() && at(pencil).center().y() > at(accept).top() && at(pencil).center().y() < at(accept).bottom(), "the pencil, the trash and Accept stand on one row, Accept at its right");
		}
		run.sweep_chat("tour-stop-chat-suggestion");
		// Edit text on the suggestion: its source in a field on the card.
		expect(shown_button(*chat, QStringLiteral("tourSideChatEdit")) != nullptr, "the suggestion offers Edit text");
		shown_button(*chat, QStringLiteral("tourSideChatEdit"))->click();
		wait([&] {
			const auto* const edit  = shown_button(*chat, QStringLiteral("tourSideChatEdit"));
			const auto        texts = chat->findChildren<QPlainTextEdit*>(QStringLiteral("tourSideChatProposalText"));
			return edit != nullptr && std::ranges::any_of(texts, [&](const QPlainTextEdit* aText) { return aText->isVisibleTo(chat); });
		},
			 "Edit text shows the suggestion's source");
		run.sweep_chat("tour-stop-chat-suggestion-editing");
		shown_button(*chat, QStringLiteral("tourSideChatEdit"))->click();
		wait([&] {
			const auto texts = chat->findChildren<QPlainTextEdit*>(QStringLiteral("tourSideChatProposalText"));
			return shown_button(*chat, QStringLiteral("tourSideChatEdit")) != nullptr && std::ranges::none_of(texts, [&](const QPlainTextEdit* aText) { return aText->isVisibleTo(chat); });
		},
			 "and shows as it will read again");
		const auto replied = [&](const core::tour_thread& aThread) {
			const auto& runs  = panel->session().Runs;
			const auto  found = std::ranges::find_if(runs.rbegin(), runs.rend(), [&](const core::tour_agent_run& aRun) { return aRun.Request == core::tour_agent_request::ask && aRun.Thread == aThread; });
			return found != runs.rend() ? found->Reply : std::string{ };
		};
		const auto carried = [&] {
			const auto* const line = chat->findChild<QLabel*>(QStringLiteral("tourCarriedAnswer"));
			return line != nullptr && line->isVisibleTo(chat) ? line->text() : QString{ };
		};
		// Enhance on the stop: a fresh run, outside the chat's conversation.
		// Its suggestion waits on the stop, and the chat's next question
		// starts from it without a button to ask for that.
		agentIsFree();
		expect(shown_button(*page, QStringLiteral("tourProposalAccept")) == nullptr, "nothing waits on the stop's card before its Enhance");
		expect(chat->enhance(stop, std::nullopt), "Enhance is asked of the stop");
		wait([&] { return shown_button(*page, QStringLiteral("tourProposalAccept")) != nullptr; }, "the Enhance's suggestion waits on the stop's card, in the tour's tab");
		agentIsFree();
		expect(carried() == QStringLiteral("Your next question starts from the Enhance suggestion."), "the chat says its next question starts from the Enhance's suggestion: " + carried().toStdString());
		run.sweep_chat("tour-stop-chat-enhanced");
		sends(QStringLiteral("Why is that wording better?"));
		wait([&] { return asked(stop) == 6 && !tour_running(*panel); }, "the question after the Enhance is answered");
		expect(replied(stop).find("I started from the earlier answer") != std::string::npos, "the question after the Enhance carried the Enhance's answer: " + replied(stop));
		expect(carried().isEmpty(), "and once it is carried the chat says no more of it: " + carried().toStdString());
		// Closed, the stop's chat is a row of the tour's chats, which opens it
		// again with its turns.
		chat->close_button()->click();
		wait([&] { return !chat->isVisibleTo(run.drawer()) && chats->page() == core::report_chats_page::list && chats->rows().size() == 1U; }, "closed, the stop's chat is the one row of the tour's chats");
		expect(chats->rows().front().Title == "Stop 1: " + editor->shown().Draft->Stops.front().Title && chats->rows().front().Rounds >= 6U && chats->rows().front().Activity != core::item_chat_activity::unread,
			   "its row names the stop and its questions, with nothing unread: it was read in the drawer (" + chats->rows().front().Title + ", " + std::to_string(chats->rows().front().Rounds) + ")");
		leave_no_keyboard_behind();
		run.Shown = chats->row_button(0U);
		run.sweep_drawer("tour-chats-list");
		run.Shown = nullptr;
		chats->row_button(0U)->click();
		wait([&] { return chat->isVisibleTo(run.drawer()) && chats->page() == core::report_chats_page::chat && chat->current() == std::optional{ stop } && chat->turn_count() >= 6U; }, "its row opens the chat again, with its turns");
		// The whole tour's chat, opened by the tour's own chat toggle: nothing
		// asked yet, and its first question starts from Draft Tour's answer.
		expect(panel->chat_button() != nullptr && panel->chat_button()->isVisibleTo(page), "the tour's head card shows the whole tour's chat toggle");
		panel->chat_button()->click();
		wait([&] { return chat->isVisibleTo(run.drawer()) && chat->current() == std::optional{ whole }; }, "the tour's chat toggle opens the whole tour's chat");
		expect(carried() == QStringLiteral("Your next question starts from the draft's answer."), "the whole tour's chat says its next question starts from the draft's answer: " + carried().toStdString());
		run.sweep_chat("tour-whole-chat-new");
		sends(QStringLiteral("Is the tour in a good order?"));
		wait([&] { return asked(whole) == 1 && !tour_running(*panel); }, "the whole tour's question is answered");
		expect(replied(whole).find("I started from the earlier answer") != std::string::npos, "the whole tour's first question carried Draft Tour's answer: " + replied(whole));
		expect(carried().isEmpty(), "and once it is carried the chat says no more of it: " + carried().toStdString());
		run.sweep_chat("tour-whole-chat-answered");
		sends(QStringLiteral("Rewrite stop 1 and Drop stop 2"));
		wait([&] { return asked(whole) == 2 && !tour_running(*panel); }, "the whole tour's revision is proposed");
		settle();
		run.sweep_chat("tour-whole-chat-revision");
		// Review each: every part of the revision waits on the card of the
		// stop it changes, in the tour's tab, with its own choices.
		expect(chat->revision_review() != nullptr && chat->revision_review()->isVisibleTo(chat), "the revision offers Review each");
		chat->revision_review()->click();
		const auto second  = editor->shown().Draft->Stops.back().Id;
		const auto primary = [&](const QString& aWords) {
			auto* const button = shown_button(*page, QStringLiteral("tourProposalAccept"));
			return button != nullptr && button->text() == aWords && shown_button(*page, QStringLiteral("tourProposalDiscard")) != nullptr ? button : nullptr;
		};
		chat->close_button()->click();
		wait([&] { return !chat->isVisibleTo(run.drawer()) && chats->page() == core::report_chats_page::list && chats->rows().size() == 2U; }, "the chat closes to the list: the whole tour, then the stop");
		expect(chats->rows().front().Title == "The whole tour" && chats->rows().front().Activity == core::item_chat_activity::proposal_waiting, "the whole tour's row is first and says its proposal waits: " + chats->rows().front().Title);
		// The first stop's new explanation, where the stop's own Accept was.
		editor->go_to_stop(stop.Stop);
		wait([&] { return primary(QStringLiteral("Accept")) != nullptr && shown_button(*page, QStringLiteral("tourProposalEdit")) != nullptr; }, "the proposed explanation waits on its stop's card");
		run.Shown = primary(QStringLiteral("Accept"));
		run.judge_tab("tour-tab-revision-text-on-stop");
		shown_button(*page, QStringLiteral("tourProposalEdit"))->click();
		wait([&] { return shows_proposal_source(*page); }, "the proposed explanation opens as its Markdown source on the card");
		run.Shown = primary(QStringLiteral("Accept"));
		run.judge_tab("tour-tab-revision-text-editing-on-stop");
		shown_button(*page, QStringLiteral("tourProposalEdit"))->click();
		wait([&] { return !shows_proposal_source(*page); }, "and shows as it will read again");
		// The second stop's removal.
		editor->go_to_stop(second);
		wait([&] { return primary(QStringLiteral("Remove")) != nullptr; }, "the proposed removal waits on its stop's card with Remove and Discard");
		run.Shown = primary(QStringLiteral("Remove"));
		run.judge_tab("tour-tab-revision-removal-on-stop");
		run.Shown = nullptr;
		// The tab at the window's narrowest: its centre between both drawers.
		{
			const auto size = window->size();
			window->resize(std::max(window->minimumWidth(), window->minimumSizeHint().width()), size.height());
			settle();
			run.judge_tab("tour-tab-narrowest-window");
			window->resize(size);
			settle();
		}
		// The first stop's place opens its file's tab at its lines, in
		// Author: the tour's tab stays in the strip. [[BPR-2653]] (the owner,
		// 2026-12-16: "I'm not sure that the tour drawer tab or feedback
		// drawer tab justify their existence anymore"; "in author that is, in
		// review tour tab is still fine"): Author's drawer beside that code
		// is Workflow and Agent, with no Tour tab and no follower.
		editor->go_to_stop(stop.Stop);
		{
			auto* const place = editor->findChild<QLabel*>(QStringLiteral("tourStopSource"));
			expect(place != nullptr && place->isVisibleTo(page), "the open stop shows its place");
			place->linkActivated(QStringLiteral("stop"));
			wait([&] { return !window->tour_tab_shown() && window->active_document_path() == path; }, "the stop's place opens its file's tab");
			settle();
			expect(window->current_modality() == qt::review_modality::author && window->drawer_tabs().Context == core::drawer_context::code && !window->drawer_tabs().holds(core::drawer_tab::tour)
					   && window->author_tabs()->isVisibleTo(run.drawer()) && window->author_tabs()->count() == 2 && window->author_tabs()->currentIndex() == 0 && !editor->isVisibleTo(run.drawer())
					   && std::ranges::any_of(window->document_tabs()->tabs(), [](const qt::document_tab_presentation& aTab) { return aTab.Tour; }),
				   "the place keeps Author: Workflow and Agent beside the code, no Tour tab, and the tour's tab one press back in the strip");
			// The follower is Review's: its Tour tab follows the tour beside
			// the code, with none of the writer's controls. Accept and Edit
			// tour are the author's.
			window->follow_tour();
			wait([&] { return window->current_modality() == qt::review_modality::review && editor->mode() == qt::tour_editor_mode::route && editor->isVisibleTo(run.drawer()); }, "and Review's Tour tab follows the tour beside it");
			expect(window->tour_drawer_content() == core::tour_drawer_content::follower, "beside a file's tab the drawer holds the follower");
			const auto hidden = [&](const QString& aName) {
				const auto parts = run.drawer()->findChildren<QWidget*>(aName);
				return std::ranges::none_of(parts, [&](const QWidget* aPart) { return aPart->isVisibleTo(run.drawer()); });
			};
			expect(!panel->isVisibleTo(run.drawer()) && hidden(QStringLiteral("tourAddStop")) && hidden(QStringLiteral("tourStopEdit")) && hidden(QStringLiteral("tourStopRemove")) && hidden(QStringLiteral("tourStopChat"))
					   && hidden(QStringLiteral("tourProposalAccept")) && hidden(QStringLiteral("tourHeadPublish")) && hidden(QStringLiteral("tourHeadUpdate")) && !chat->isVisibleTo(run.drawer()),
				   "the follower has no Draft Tour, Add stop, pencil, trash, proposal, chat or Publish");
			expect(editor->edit_tour_button()->isVisibleTo(run.drawer()) && editor->next_button()->isVisibleTo(run.drawer()) && editor->previous_button()->isVisibleTo(run.drawer()) && editor->accept_button()->isVisibleTo(run.drawer()),
				   "it has Previous and the next stop, and, for the author, Accept and Edit tour");
			leave_no_keyboard_behind();
			run.sweep_drawer("tour-follower");
			// The next stop: arriving shows its code.
			editor->next_button()->click();
			wait([&] { return editor->selected_stop() != nullptr && editor->selected_stop()->Id == second && window->active_document_path() == path; }, "the next stop is arrived at, beside its code");
			leave_no_keyboard_behind();
			run.sweep_drawer("tour-follower-next-stop");
			// Edit tour: the tour's tab at that stop.
			editor->edit_tour_button()->click();
			wait([&] { return window->tour_tab_shown() && editor->mode() == qt::tour_editor_mode::document && editor->selected_stop() != nullptr && editor->selected_stop()->Id == second && window->current_modality() == qt::review_modality::author; },
				 "Edit tour opens the tour's tab, in Author, at the stop the follower was at");
		}
		// The whole tour's chat again, as a person leaves it for the Agent tab.
		editor->toggle_side_chat(whole);
		wait([&] { return chat->isVisibleTo(run.drawer()) && chat->current() == std::optional{ whole }; }, "the whole tour's chat opens again");
		// The rest of the course is the reviewer's side of the window.
		window->choose_modality(qt::review_modality::review);
		settle();

		// ---- The drawer's tabs follow the document tab in front -------------
		// [[BPR-2458]]. The owner, 2026-12-01: "I think the drawer's tabs
		// need to get swapped out depending on which document tab is
		// active."; "there should be only tour when the tour document is
		// active." The strip holds the renderer's tab, the review's report
		// and the tour's tab. Each in front in turn: the file's has Review's
		// own tabs, the report's its chats alone, the tour's Tour alone; and
		// each comes back as it was left, with the chat that was open, the
		// words half typed and the drawer's width.
		{
			auto* const strip      = window->document_tabs();
			auto* const tray       = window->tray_tabs();
			auto* const item       = window->item_side_chat();
			auto* const reportList = window->report_chats();
			const auto  front      = [&](const char* const aWhat, const auto& aIs) {
				const auto& shown = strip->tabs();
				const auto  found = std::ranges::find_if(shown, aIs);
				expect(found != shown.end(), std::string{ "the strip holds " } + aWhat);
				const auto index = strip->index_of(found->Id);
				expect(index.has_value(), std::string{ aWhat } + " has its place in the strip");
				strip->tab_bar()->setCurrentIndex(*index);
			};
			const auto isReport = [](const qt::document_tab_presentation& aTab) { return aTab.Report; };
			const auto isTour   = [](const qt::document_tab_presentation& aTab) { return aTab.Tour; };
			const auto isFile   = [](const qt::document_tab_presentation& aTab) { return !aTab.Report && !aTab.Tour; };
			const auto context  = [&] { return window->drawer_tabs().Context; };
			// [[BPR-2644]]. The owner, 2026-12-16: "The tour tab closes but
			// tour tab stays open in review and discuss when it should be
			// author only." Review has no tour's tab; Author brings it back
			// in front, with the whole tour's chat open: Tour alone.
			expect(!window->tour_tab_shown() && std::ranges::none_of(strip->tabs(), isTour) && !chat->isVisibleTo(run.drawer()), "Review takes the tour's tab out of the strip, and its chat with it");
			window->choose_modality(qt::review_modality::author);
			wait([&] { return window->tour_tab_shown(); }, "Author brings the tour's tab back in front");
			settle();
			expect(window->tour_tab_shown() && context() == core::drawer_context::tour && shown_tray_tabs(*window) == std::vector{ 1 } && chat->isVisibleTo(run.drawer()) && chat->current() == std::optional{ whole },
				   "back in Author the tour's tab has Tour alone beside it, with the whole tour's chat");
			chat->composer()->setPlainText(QStringLiteral("A tour question half typed"));
			auto width = run.drawer()->width();

			// The file's tab, in Review: Review's tabs. The tour was last
			// followed beside the code, so Tour is in front there; then the
			// Agent tab, its thread read from its start and a question half
			// typed.
			window->choose_modality(qt::review_modality::review);
			settle();
			front("a file's tab", isFile);
			wait([&] { return !window->tour_tab_shown() && !window->report_shown() && window->active_document_path() == path; }, "the renderer's tab comes in front");
			settle();
			expect(context() == core::drawer_context::code && shown_tray_tabs(*window) == (std::vector{ 0, 1, 2 }) && tray->currentIndex() == 1 && editor->isVisibleTo(run.drawer()) && editor->mode() == qt::tour_editor_mode::route,
				   "beside the file the drawer has Comments, Tour and Agent, on the tour last followed there: tab " + std::to_string(tray->currentIndex()));
			expect(!chat->isVisibleTo(run.drawer()) && run.drawer()->width() == width, "no chat of the tour's is beside the code, and the drawer keeps its width: " + std::to_string(run.drawer()->width()) + " of " + std::to_string(width));
			tray->setCurrentIndex(2);
			settle();
			const auto  areas  = tab->findChildren<QScrollArea*>();
			const auto  found  = std::ranges::find_if(areas, [](const QScrollArea* const aArea) { return dynamic_cast<const qt::chat_transcript_view*>(aArea) != nullptr; });
			auto* const thread = found != areas.end() ? *found : nullptr;
			expect(tab->isVisibleTo(run.drawer()) && thread != nullptr && thread->verticalScrollBar()->maximum() > 0, "the Agent tab is in front with a thread longer than the drawer");
			thread->verticalScrollBar()->setValue(0);
			tab->question_editor()->setPlainText(QStringLiteral("A question half typed"));
			settle();
			const auto read = thread->verticalScrollBar()->value();
			leave_no_keyboard_behind();
			run.sweep_drawer("context-file-agent");
			width = run.drawer()->width();

			// The report's tab: its chats alone, the list it was left on.
			front("the report's tab", isReport);
			wait([&] { return window->report_shown() && !window->tour_tab_shown(); }, "the report comes in front");
			settle();
			expect(context() == core::drawer_context::report && shown_tray_tabs(*window) == std::vector{ 0 } && tray->currentIndex() == 0 && tray->tabText(0) == QStringLiteral("Chats"), "beside the report the drawer has Chats alone");
			expect(reportList->isVisibleTo(run.drawer()) && reportList->page() == core::report_chats_page::list && reportList->rows().size() == 1U && !tab->isVisibleTo(run.drawer()) && !editor->isVisibleTo(run.drawer()),
				   "holding the list of the report's chats as it was left, and neither the Agent nor the tour");
			expect(run.drawer()->width() == width, "the swap to the report leaves the drawer its width: " + std::to_string(run.drawer()->width()) + " of " + std::to_string(width));
			leave_no_keyboard_behind();
			run.Shown = reportList->row_button(0U);
			run.sweep_drawer("context-report-chats");
			run.Shown = nullptr;
			width     = run.drawer()->width();
			reportList->row_button(0U)->click();
			wait([&] { return item->isVisibleTo(run.drawer()) && reportList->page() == core::report_chats_page::chat; }, "the report's chat opens from its row");
			item->composer()->setPlainText(QStringLiteral("A follow-up half typed"));

			// The tour's tab, in Author: Tour alone, with the whole tour's
			// chat open as it was left and its words half typed.
			window->choose_modality(qt::review_modality::author);
			settle();
			front("the tour's tab", isTour);
			wait([&] { return window->tour_tab_shown() && !window->report_shown(); }, "the tour's tab comes in front");
			settle();
			expect(context() == core::drawer_context::tour && shown_tray_tabs(*window) == std::vector{ 1 } && tray->currentIndex() == 1 && tray->tabText(1) == QStringLiteral("Tour"), "beside the tour's tab the drawer has Tour alone");
			expect(chat->isVisibleTo(run.drawer()) && chat->current() == std::optional{ whole } && chats->page() == core::report_chats_page::chat && chat->composer()->toPlainText() == QStringLiteral("A tour question half typed"),
				   "with the whole tour's chat open as it was left and the words half typed in it: \"" + chat->composer()->toPlainText().toStdString() + "\"");
			expect(!item->isVisibleTo(run.drawer()) && !tab->isVisibleTo(run.drawer()) && run.drawer()->width() == width, "nothing of the report's or the Agent's is beside it, and the drawer keeps its width: " + std::to_string(run.drawer()->width()) + " of " + std::to_string(width));
			leave_no_keyboard_behind();
			run.sweep_chat("context-tour-chat");
			width = run.drawer()->width();

			// The report again: its chat open, with its words.
			front("the report's tab", isReport);
			wait([&] { return window->report_shown() && !window->tour_tab_shown(); }, "the report comes in front again");
			settle();
			expect(shown_tray_tabs(*window) == std::vector{ 0 } && item->isVisibleTo(run.drawer()) && reportList->page() == core::report_chats_page::chat && item->composer()->toPlainText() == QStringLiteral("A follow-up half typed")
					   && run.drawer()->width() == width,
				   "the report's chat is open as it was left, with the words half typed in it");
			item->composer()->clear();
			item->close_button()->click();
			wait([&] { return !item->isVisibleTo(run.drawer()) && reportList->page() == core::report_chats_page::list; }, "the report's chat closes to its list");

			// The file again, in Review: on the Agent tab, its thread where it
			// was read and the question half typed.
			window->choose_modality(qt::review_modality::review);
			settle();
			expect(std::ranges::none_of(strip->tabs(), isTour), "Review takes the tour's tab out of the strip again");
			front("a file's tab", isFile);
			wait([&] { return !window->tour_tab_shown() && !window->report_shown() && window->active_document_path() == path; }, "the renderer's tab comes in front again");
			settle();
			expect(context() == core::drawer_context::code && shown_tray_tabs(*window) == (std::vector{ 0, 1, 2 }) && tray->currentIndex() == 2 && tab->isVisibleTo(run.drawer()), "beside the file the drawer is on the Agent tab it was left on: tab " + std::to_string(tray->currentIndex()));
			expect(tab->question_editor()->toPlainText() == QStringLiteral("A question half typed") && thread->verticalScrollBar()->value() == read && run.drawer()->width() == width,
				   "with the question half typed, the thread where it was read (" + std::to_string(thread->verticalScrollBar()->value()) + " of " + std::to_string(read) + ") and the drawer's width");
			tab->question_editor()->clear();

			// A person's gesture for a tab the document's drawer does not
			// hold: Open Agent beside the tour's tab brings the file's tab in
			// front, with the Agent beside it. Nothing else leaves a document.
			window->choose_modality(qt::review_modality::author);
			settle();
			front("the tour's tab", isTour);
			wait([&] { return window->tour_tab_shown(); }, "the tour's tab comes in front once more");
			settle();
			chat->composer()->clear();
			tray->setCurrentIndex(2);
			settle();
			expect(window->tour_tab_shown() && tray->currentIndex() == 1 && shown_tray_tabs(*window) == std::vector{ 1 }, "the Agent tab turned to by its place stays out of the tour's drawer, and the tour stays in front");
			leave_no_keyboard_behind();
		}

		// ---- After the pull request's head moves ----------------------------
		window->open_agent_question();
		wait([&] { return !window->tour_tab_shown() && window->active_document_path() == path && window->drawer_tabs().Context == core::drawer_context::code && tab->isVisibleTo(run.drawer()); },
			 "Open Agent beside the tour's tab brings the file's tab in front with the Agent beside it");
		// The rest of the course is the reviewer's side of the window again.
		window->choose_modality(qt::review_modality::review);
		settle();
		const auto mode      = [&] { return tab->session_notice(); };
		const auto historyIn = [&] { return mode() != nullptr && !tab->ask_button()->property("conversationLoading").toBool(); };
		const auto selected  = [&] {
			auto id = std::string{ };
			QMetaObject::invokeMethod(tab->history_button()->menu(), "aboutToShow");
			static_cast<void>(e2e::wait_until_plain([&] { id = tab->session_menu()->selected(); return !id.empty() && historyIn(); }, e2e::default_agent_budget));
			return id;
		};
		const auto open = [&](const std::string& aId) {
			QMetaObject::invokeMethod(tab->history_button()->menu(), "aboutToShow");
			wait([&] { const auto ids = tab->session_menu()->ids(); return historyIn() && std::ranges::find(ids, aId) != ids.end(); }, "History lists the session");
			tab->session_menu()->open(aId);
			wait([&] { return historyIn() && tab->session_menu()->selected() == aId && tab->state() != qt::agent_tab_state::working; }, "the session opens");
		};
		const auto seeded = selected();
		expect(!seeded.empty(), "the Agent tab's session is in History");
		// A transcript replay of it: a conversation with no checkout of its
		// own, which stays at the head it read.
		auto* const replay = tab->findChild<QAction*>(QStringLiteral("agentCarryOver"));
		expect(replay != nullptr && replay->text() == QStringLiteral("Carry this conversation over to Fixture agent"), "History offers to carry the conversation over to the agent the tab asks");
		replay->trigger();
		auto replayed = std::string{ };
		wait([&] { replayed = selected(); return replayed != seeded && mode()->text().startsWith(QStringLiteral("Carried over from a saved transcript.")) && tab->ask_button()->isEnabled(); }, "the carried-over session opens");
		const auto earlierHead = window->side_chat()->head_oid_text().left(7);
		// The author pushes; Refresh reads the pull request at its new head.
		const auto pinned = access::agent_chat_evidence(*run.Owner).Observed;
		expect(pinned.has_value(), "the chat knows the head it reads");
		window->github_refresh_action()->trigger();
		wait([&] {
			const auto current = access::agent_chat_evidence(*run.Owner).Observed;
			return current && current->HeadOid != pinned->HeadOid;
		},
			 "the pull request's head moves");
		wait([&] { return quiet() && access::review_ledger_settled(*run.Owner) && access::review_ledger_available(*run.Owner) == std::optional{ true }; }, "the moved head's review settles");
		{
			auto last   = std::optional<core::comparison_pair>{ };
			auto stable = QElapsedTimer{ };
			wait([&] {
				const auto pairs = access::tab_comparison_evidence(*run.Owner);
				if (!pairs.Accepted || pairs.Accepted != pairs.Window || pairs.Accepted != last) {
					last = pairs.Accepted;
					stable.start();
					return false;
				}
				return stable.elapsed() >= 1000;
			},
				 "the moved head's comparison settles");
		}
		open(seeded);
		open(replayed);
		wait([&] { return tab->state() == qt::agent_tab_state::head_moved && tab->banner()->isVisible() && tab->banner_first_button()->isVisible() && tab->banner_second_button()->isVisible(); },
			 "the replay that read the earlier head offers its card");
		expect(tab->banner_first_button()->text() == QStringLiteral("Continue at ") + earlierHead, "the card offers to continue at the head it read: " + tab->banner_first_button()->text().toStdString());
		expect(mode()->isVisibleTo(tab) && mode()->text() == QStringLiteral("Carried over from a saved transcript. Fixture agent has the questions and answers, not what the earlier agent read."),
			   "the carried-over session says so on the question field, naming the agent: " + mode()->text().toStdString());
		// While the card asks which revision to go on with, no suggested
		// prompt can be pressed, and each says what to choose first.
		const auto promptsWait = [&](const QString& aWhy) {
			const auto prompts = tab->suggestion_buttons();
			return !prompts.empty() && std::ranges::all_of(prompts, [&](const QPushButton* aPrompt) { return aPrompt->isVisibleTo(run.drawer()) && !aPrompt->isEnabled() && aPrompt->toolTip() == aWhy; });
		};
		expect(promptsWait(QStringLiteral("Choose Continue at %1 or New session first.").arg(earlierHead)),
			   "the suggested prompts wait on the card's choice and say so: " + (tab->suggestion_buttons().empty() ? std::string{ "none shown" } : tab->suggestion_buttons().front()->toolTip().toStdString()));
		run.Shown = tab->banner();
		run.sweep_drawer("agent-pinned-offered");
		// The saved session can require a choice as soon as it opens. If it
		// can attempt to follow the head, the tour's checkout blocks the
		// move and the stopped card offers the same choices.
		open(seeded);
		const auto question        = QStringLiteral("What changed in this push?");
		const auto turnsBeforeMove = tab->turn_count();
		auto       sendAttempt     = QElapsedTimer{ };
		const auto choiceShown     = [&] {
			return tab->banner()->isVisible() && tab->banner_first_button()->isVisible() && tab->banner_second_button()->isVisible()
				&& tab->banner_second_button()->text() == QStringLiteral("New session");
		};
		// Reopening History finishes before the revision projection necessarily
		// settles. During that interval a click can leave the question in the
		// field and the card can appear on the next projection.
		wait([&] {
			if (tab->state() == qt::agent_tab_state::head_moved) {
				return choiceShown();
			}
			if (tab->turn_count() > turnsBeforeMove) {
				return quiet() && tab->state() == qt::agent_tab_state::stopped && choiceShown();
			}
			if (tab->state() != qt::agent_tab_state::working && tab->ask_button()->isEnabled() && (!sendAttempt.isValid() || sendAttempt.elapsed() >= 500)) {
				sendAttempt.start();
				if (tab->question_editor()->toPlainText() != question) {
					tab->question_editor()->setPlainText(question);
				}
				tab->ask_button()->click();
			}
			return false;
		},
			 "the saved session offers a revision choice before sending or after the workspace move is refused");
		const auto waitingState = tab->state();
		const auto canTryMove   = waitingState == qt::agent_tab_state::stopped;
		auto       continueHead = earlierHead;
		if (!canTryMove) {
			const auto projection = access::agent_chat_evidence(*run.Owner).Projection;
			expect(projection && projection->Continuations.Required, "the selected chat requires a revision choice");
			// Reopening the native session can keep the new head but still
			// require a choice because the comparison epochs changed.
			const auto head = core::canonical_hex(projection->Session.Binding.HeadOid);
			continueHead    = QString::fromLatin1(QByteArrayView(head.view().substr(0, 7)));
		}
		expect(tab->banner_first_button()->text() == QStringLiteral("Continue at ") + continueHead && tab->banner_second_button()->isEnabled(),
			   "the saved session can continue at the head it read or open a new session: " + tab->banner_first_button()->text().toStdString());
		// The refused turn names those two by the words on the card's chips.
		if (canTryMove) {
			const auto said = tab->turn_answer(tab->turn_count() - 1U);
			expect(said.contains(QStringLiteral(" Choose Continue at %1 or New session. No question was sent.").arg(earlierHead)) && !said.contains(QStringLiteral("tart a new session")),
				   "the refused turn names the card's two choices as the card does: " + said.toStdString());
		}
		// A session that goes on in the ordinary way says nothing of it; the
		// one before it said that it was carried over.
		expect(mode()->isHidden() && mode()->text().isEmpty(), "the refused session, which was not carried over, has no notice: " + mode()->text().toStdString());
		// The card waits here too, so the prompts do.
		expect(promptsWait(QStringLiteral("Choose Continue at %1 or New session first.").arg(continueHead)),
			   "after a refused question the suggested prompts wait on the card's choice too: " + (tab->suggestion_buttons().empty() ? std::string{ "none shown" } : tab->suggestion_buttons().front()->toolTip().toStdString()));
		run.sweep_drawer("agent-pinned-refused");
		// And a question typed meanwhile is not sent: it stays in the field,
		// which says why.
		{
			const auto turns = tab->turn_count();
			window->agent_tab()->question_editor()->setPlainText(QStringLiteral("And is the shader still read?"));
			QKeyEvent press{ QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier };
			QApplication::sendEvent(tab->question_editor(), &press);
			settle_for(400);
			expect(tab->turn_count() == turns && tab->state() == waitingState && tab->send_refusal_text() == QStringLiteral("Not sent. The pull request has moved on. Choose Continue or New session, then send.")
					   && window->agent_tab()->question_editor()->toPlainText() == QStringLiteral("And is the shader still read?"),
				   "a question typed while the card waits is not sent and stays in the field: " + tab->send_refusal_text().toStdString());
			run.sweep_drawer("agent-pinned-refused-typed");
			window->agent_tab()->question_editor()->clear();
		}
		// New session on the card: an empty session at the head under review,
		// shown at once, and the kept message sent there. Not the old
		// transcript with one more turn under it.
		{
			const auto refusedTurns = tab->turn_count();
			expect(refusedTurns > 1U, "the refused session has a transcript to leave behind");
			run.hold_turns();
			tab->banner_second_button()->click();
			if (!canTryMove) {
				// The last run's status can still be stopped after History
				// switches. Verify what the reviewer can see and do in the
				// fresh session before sending its first question.
				wait([&] {
					const auto id = tab->session_menu()->selected();
					return historyIn() && !id.empty() && id != seeded && tab->turn_count() == 0U && tab->ask_button()->isEnabled();
				},
					 "the revision choice opens an empty session that can send");
				expect(!tab->banner()->isVisibleTo(run.drawer()), "the revision card goes away before the first question: " + tab->banner_text().toStdString());
				ask(question);
			}
			wait([&] { return tab->state() == qt::agent_tab_state::working && tab->turn_count() == 1U; }, "New session sends the kept message");
			expect(tab->turn_question(0U) == question, "the new session's first turn is the question: " + tab->turn_question(0U).toStdString());
			expect(tab->session_menu()->selected() != seeded && !tab->session_menu()->selected().empty(), "History's tick is on the new session");
			expect(!window->side_chat()->head_oid_text().contains(earlierHead), "the new session reads the head under review: " + window->side_chat()->head_oid_text().toStdString());
			expect(!tab->banner()->isVisibleTo(run.drawer()), "and the card that asked is gone");
			run.Shown = nullptr;
			run.sweep_drawer("agent-new-session-kept-sent");
			expect(tab->state() == qt::agent_tab_state::working, "the kept message's turn still ran while the drawer was dragged");
			run.release_turns();
			wait([&] { return quiet(); }, "the kept message's turn ends");
			expect(tab->state() == qt::agent_tab_state::idle && tab->turn_count() == 1U && tab->turn_answer(0U).contains(QStringLiteral("Fixture answer")), "the kept message is answered in the new session: " + tab->turn_answer(0U).toStdString());
			run.sweep_drawer("agent-new-session-answered");
			// The session left behind is in History with its turns.
			open(seeded);
			expect(tab->turn_count() >= 2U, "the session left behind keeps its transcript in History");
		}
		// The stop's chat, whose session read the earlier head: in the drawer,
		// beside the tour's tab.
		window->open_tour_tab(core::tour_entry_point::prepare);
		wait([&] { return window->tour_tab_shown(); }, "the tour's tab is in front again");
		editor->go_to_stop(stop.Stop);
		if (chat->discussed() != std::optional{ stop }) {
			editor->toggle_side_chat(stop);
		}
		wait([&] { return chat->isVisibleTo(run.drawer()) && chat->current() == std::optional{ stop }; }, "the stop's chat opens after the head moved");
		QMetaObject::invokeMethod(chat->history_button()->menu(), "aboutToShow");
		wait([&] {
			const auto* const old = chat->head_moved_card()->button_for(core::chat_notice_action::continue_at);
			return old != nullptr && old->isVisibleTo(chat) && !chat->history_button()->property("loading").toBool();
		},
			 "the stop's chat says its session read the earlier head");
		// RFC-BPR-0130 stage 6 (AC08): the Agent tab's pinned-revision card,
		// in its words, where the tour chat said "Head changed. …".
		expect(chat->head_moved_card()->title_label()->text() == QStringLiteral("This session read %1").arg(earlierHead) && chat->head_moved_card()->choice_button(0U)->text() == QStringLiteral("Continue at %1").arg(earlierHead)
				   && chat->head_moved_card()->choice_button(1U)->text() == QStringLiteral("New session") && chat->head_moved_card()->choice_button(1U)->isEnabled(),
			   "the stop's chat shows the pinned-revision card: " + chat->head_moved_card()->title_label()->text().toStdString());
		expect(chat->new_session_action()->isEnabled(), "History offers New session in a chat that read the earlier head");
		run.sweep_chat("tour-stop-chat-head-moved");

		const auto reached = std::vector<std::string>{ "comments",
													   "agent-ready",
													   "agent-answered",
													   "agent-answered-expanded",
													   "agent-answered-text-150",
													   "agent-answered-text-200",
													   "comments-text-200",
													   "agent-answer-link-keyboard",
													   "agent-report",
													   "report-chats-empty",
													   "report",
													   "report-text-200",
													   "report-chats-empty-text-200",
													   "report-chat-answered",
													   "report-chat-answered-expanded",
													   "report-chat-proposed-change",
													   "report-chats-list",
													   "agent-finding-cards-open",
													   "agent-finding-card-dismissed",
													   "item-chat-answered",
													   "item-chat-answered-expanded",
													   "item-chat-answered-text-200",
													   "agent-queue",
													   "agent-stopped",
													   "agent-stopped-log",
													   "tour-invitation",
													   "tour-tab-empty",
													   "tour-chats-empty",
													   "tour-tab-drafting",
													   "tour-tab-proposal",
													   "tour-tab-proposal-text-200",
													   "tour-tab-proposal-editing",
													   "tour-tab-reset-asked",
													   "tour-tab-reset-done",
													   "tour-tab-proposal-one-added",
													   "tour-tab",
													   "tour-tab-text-200",
													   "tour-tab-stop-editing-text-200",
													   "tour-tab-stop-editing",
													   "tour-tab-stop-removed",
													   "tour-stop-chat-new",
													   "tour-stop-chat-answered",
													   "tour-stop-chat-answered-expanded",
													   "tour-stop-chat-answered-text-200",
													   "tour-stop-chat-queue",
													   "tour-stop-chat-suggestion",
													   "tour-stop-chat-suggestion-editing",
													   "tour-stop-chat-enhanced",
													   "tour-chats-list",
													   "tour-whole-chat-new",
													   "tour-whole-chat-answered",
													   "tour-whole-chat-revision",
													   "tour-tab-revision-text-on-stop",
													   "tour-tab-revision-text-editing-on-stop",
													   "tour-tab-revision-removal-on-stop",
													   "tour-tab-narrowest-window",
													   "tour-follower",
													   "tour-follower-next-stop",
													   "context-file-agent",
													   "context-report-chats",
													   "context-tour-chat",
													   "agent-pinned-offered",
													   "agent-pinned-refused",
													   "agent-pinned-refused-typed",
													   "agent-new-session-kept-sent",
													   "agent-new-session-answered",
													   "tour-stop-chat-head-moved" };
		expect(run.States == reached, "every state of the course is reached, in order (" + std::to_string(run.States.size()) + " of " + std::to_string(reached.size()) + ")");
		expect(run.EdgesDrawn > 0U, "the course judged a chat's transcript off its start, with its edge drawn");
		for (const auto& fault : run.Faults) {
			std::cerr << "FAULT: " << fault << '\n';
		}
		std::cout << "composed-drawer-fit: " << run.States.size() << " states, " << run.Faults.size() << " faults, " << run.EdgesDrawn << " transcript edges drawn, dpr " << qApp->devicePixelRatio() << ", " << QGuiApplication::platformName().toStdString() << "/"
				  << QApplication::style()->name().toStdString() << '\n';
		window->findChild<QAction*>(QStringLiteral("quitProfilesAction"))->trigger();
		wait([&] { return desktop->is_quiescent(); }, "Quit drains every session");
		if (!run.Faults.empty() && !report) {
			std::cerr << run.Faults.size() << " states of the right drawer pan sideways, cut a control off, cover what they scroll or say internal words\n";
			return EXIT_FAILURE;
		}
		std::cout << (run.Faults.empty() ? "composed-drawer-fit:pass\n" : "composed-drawer-fit:reported\n");
		return EXIT_SUCCESS;
	} catch (const std::exception& aError) {
		std::cerr << "composed-drawer-fit: " << aError.what() << '\n';
		for (const auto& fault : run.Faults) {
			std::cerr << "FAULT: " << fault << '\n';
		}
		if (run.Window != nullptr) {
			const auto* const tab = run.Window->agent_tab();
			std::cerr << "status: " << run.Window->status_text().toStdString() << "\nagent tab: state " << static_cast<int>(tab->state()) << ", " << tab->turn_count() << " turns, card: " << tab->banner_text().toStdString()
					  << "\ntour chat: " << run.Window->tour_editor()->side_chat()->chat_text().toStdString() << '\n';
			for (const auto& made : run.Window->tour_editor()->tour_agent()->session().Runs) {
				std::cerr << "tour run request=" << static_cast<int>(made.Request) << " thread=" << static_cast<int>(made.Thread.Kind) << ":" << made.Thread.Stop.value() << " state=" << static_cast<int>(made.State)
						  << " question=" << made.Question << " reply=" << made.Reply << '\n';
			}
		}
		return EXIT_FAILURE;
	}
}
