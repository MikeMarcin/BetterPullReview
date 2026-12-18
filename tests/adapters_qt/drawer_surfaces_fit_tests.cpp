/// \file
/// \brief [[BPR-1595]]. RFC-BPR-0085 AC08: every rebuilt surface renders
/// without clipping in the four themes, at its narrowest and widest width.
///
/// \details The milestone courses each proved their own surface's behaviour,
/// mostly in Light and Dark at one size. This course is the closeout's sweep:
/// the Overview's Status drawer at 260 and 560 pixels; the Comments drawer
/// with the pull request's comments open from their edge chip, its Local comment chips,
/// what it says beside a report in front, the
/// Tour route and the Agent tab at 280 and 760 pixels; and the Compose review
/// sheet, its expanded page and the tour page in the narrowest window the
/// workbench allows and a wide one. Each runs in Light, Dark and both
/// high-contrast themes, and CTest runs the binary at 100, 125 and 200
/// percent.
///
/// "Without clipping" is checked three ways, each with a negative control:
/// every visible control lies inside its surface (or inside scrolled content
/// whose whole width the scroll bar reaches); no visible button or unwrapped
/// label is narrower than its own minimum size hint, which is where Qt cuts
/// words off; and every tab of a visible tab bar fits the bar. The surfaces
/// that keep RFC-BPR-0085's principles are audited for them as well.
///
/// No drawer ever pans sideways (owner, look workflow-v002: "It's panning
/// horizontally again. I don't like my drawers doing that. This should be a
/// rule by now."). Every drawer tab of every surface is held to it at the
/// drawer's narrowest width and a wide one: no scroll area in the drawer
/// shows a horizontal scroll bar, has sideways range (a trackpad pans a
/// scroll area whose bar is turned off), or holds content wider than its
/// viewport. The surfaces: Overview's Status, Commits, Comments, Tour and
/// Agent; Review's Comments, Tour and Agent; Author's Workflow, Tour and
/// Agent on the owner's pull request and on a local draft; and the local
/// draft's Review and Overview tabs.
///
/// The Agent tab's card for a session that read an earlier head (owner,
/// attended review 2026-11-24, of "Continue against the old revision" cut off
/// in a 300 px drawer) is held to the same at 280, 300, 340 and 760 pixels in
/// its three states: offered before a question, a refused question, and work
/// in the way of the move. Its buttons wrap; none is narrower than its words,
/// none lies over another and none leaves the card.
///
/// `BPR_DRAWER_FIT_RENDER_ROOT`, when set, receives a render of each state.
/// `BPR_PINNED_CARD_RENDER_ROOT`, when set, makes the run a look of that card
/// alone: Light and Dark at 280, 300 and 340 pixels, saved under a folder
/// named for the platform and style that drew them as
/// `<tag>-<theme>-<scale>-<state>-<width>.png` (`BPR_PINNED_CARD_RENDER_TAG`,
/// else "card"), then checked.

#include "../support/document_tab_stand_in.hpp"
#include "../support/review_tour_fixture.hpp"

#include "bpr/application/document_tabs_projection.hpp"
#include "bpr/application/local_changes_host.hpp"
#include "bpr/application/local_draft_change_host.hpp"
#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/application/review_tour_projection.hpp"
#include "bpr/application/workbench_runtime_ports.hpp"
#include "bpr/core/agent_entry.hpp"
#include "bpr/core/agent_session.hpp"
#include "bpr/core/appearance_model.hpp"
#include "bpr/core/author_mode.hpp"
#include "bpr/core/change_session_chat.hpp"
#include "bpr/core/epoch_model.hpp"
#include "bpr/core/feedback_report.hpp"
#include "bpr/core/local_changes.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/local_draft_tour.hpp"
#include "bpr/core/review_preflight.hpp"
#include "bpr/core/review_submission.hpp"
#include "bpr/core/tour_authoring.hpp"
#include "bpr/core/workflow_action.hpp"
#include "bpr/core/workflow_configuration.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/change_session_chat.hpp"
#include "bpr/qt/compose_review_sheet.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/document_tab_strip.hpp"
#include "bpr/qt/drawer_parts.hpp"
#include "bpr/qt/enhance_control.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/item_side_chat.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/local_draft_workflow_area.hpp"
#include "bpr/qt/overview_status_drawer.hpp"
#include "bpr/qt/overview_tour_summary.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/report_chats_drawer.hpp"
#include "bpr/qt/report_tally_view.hpp"
#include "bpr/qt/review_submission_editor.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/side_chat_panel.hpp"
#include "bpr/qt/source_find_bar.hpp"
#include "bpr/qt/text_zoom.hpp"
#include "bpr/qt/tour_agent_panel.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAbstractButton>
#include <QAbstractScrollArea>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFrame>
#include <QImage>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QStackedWidget>
#include <QStyle>
#include <QStyleHints>
#include <QStyleOptionButton>
#include <QTabBar>
#include <QToolButton>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;

	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	void settle()
	{
		for (int pass = 0; pass < 4; ++pass) {
			QApplication::processEvents();
		}
		// A combo box sized to its contents takes its full hint from a timer
		// about 20 ms after its items change, and queues the layout that puts
		// it back. Nothing paints in between, so nothing is measured there.
		QCoreApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
	}

	struct theme
	{
		core::appearance_mode Mode;
		const char*           Name;
	};

	constexpr theme themes[] = {
		{ core::appearance_mode::light, "light" },
		{ core::appearance_mode::dark, "dark" },
		{ core::appearance_mode::high_contrast_light, "high-contrast-light" },
		{ core::appearance_mode::high_contrast_dark, "high-contrast-dark" },
	};

	[[nodiscard]] auto profile_for(const core::appearance_mode aMode) -> qt::appearance_profile
	{
		auto settings = qt::default_appearance_settings();
		settings.Mode = aMode;
		return qt::appearance_profile{ settings };
	}

	[[nodiscard]] auto describe(const QWidget& aWidget) -> QString
	{
		auto words = QString::fromLatin1(aWidget.metaObject()->className());
		if (!aWidget.objectName().isEmpty()) {
			words += QStringLiteral(" '%1'").arg(aWidget.objectName());
		}
		if (const auto* const button = qobject_cast<const QAbstractButton*>(&aWidget); button != nullptr && !button->text().isEmpty()) {
			words += QStringLiteral(" \"%1\"").arg(button->text());
		}
		if (const auto* const label = qobject_cast<const QLabel*>(&aWidget); label != nullptr && !label->text().isEmpty()) {
			words += QStringLiteral(" \"%1\"").arg(label->text().left(40));
		}
		return words;
	}

	/// \brief The widget a child's horizontal extent is bounded by: the
	/// content of the nearest scroll area between it and the surface, or the
	/// surface itself.
	[[nodiscard]] auto bound_of(const QWidget& aChild, const QWidget& aSurface) -> const QWidget*
	{
		for (const auto* parent = aChild.parentWidget(); parent != nullptr && parent != &aSurface; parent = parent->parentWidget()) {
			const auto* const owner = parent->parentWidget();
			if (const auto* const scroll = qobject_cast<const QScrollArea*>(owner != nullptr ? owner->parentWidget() : nullptr);
				scroll != nullptr && scroll->widget() == parent) {
				return parent;
			}
			if (const auto* const area = qobject_cast<const QAbstractScrollArea*>(owner); area != nullptr && area->viewport() == parent) {
				return parent;
			}
		}
		return &aSurface;
	}

	/// \brief Every way a visible control on \p aSurface is clipped.
	[[nodiscard]] auto clipped(const QWidget& aSurface) -> QStringList
	{
		auto found = QStringList{ };
		// Scrolled content must be wholly reachable sideways.
		for (const auto* const scroll : aSurface.findChildren<QScrollArea*>()) {
			if (scroll->isVisible() && scroll->widget() != nullptr
				&& scroll->horizontalScrollBar()->maximum() + scroll->viewport()->width() < scroll->widget()->width()) {
				found.push_back(QStringLiteral("%1 scrolls short of its content").arg(describe(*scroll)));
			}
		}
		for (const auto* const child : aSurface.findChildren<QWidget*>()) {
			if (!child->isVisible() || child->width() <= 0 || child->isWindow()) {
				continue;
			}
			// Scrolled content is judged by its reach, above.
			if (const auto* const scroll = qobject_cast<const QScrollArea*>(child->parentWidget() != nullptr ? child->parentWidget()->parentWidget() : nullptr);
				scroll != nullptr && scroll->widget() == child) {
				continue;
			}
			const auto* const bound = bound_of(*child, aSurface);
			const auto        left  = child->mapTo(bound, QPoint{ 0, 0 }).x();
			const auto        right = left + child->width();
			// A scroll bar and a viewport are the scroll area's own parts.
			if (qobject_cast<const QScrollBar*>(child) == nullptr && (left < 0 || right > bound->width())) {
				found.push_back(QStringLiteral("%1 spans %2..%3 of %4's %5").arg(describe(*child)).arg(left).arg(right).arg(describe(*bound)).arg(bound->width()));
			}
			if (const auto* const button = qobject_cast<const QAbstractButton*>(child);
				button != nullptr && !button->text().isEmpty() && button->width() < button->minimumSizeHint().width()) {
				found.push_back(QStringLiteral("%1 is %2 wide, needs %3").arg(describe(*button)).arg(button->width()).arg(button->minimumSizeHint().width()));
			}
			if (const auto* const label = qobject_cast<const QLabel*>(child);
				label != nullptr && !label->wordWrap() && !label->text().isEmpty() && label->pixmap().isNull()
				&& label->width() < label->minimumSizeHint().width()) {
				found.push_back(QStringLiteral("%1 is %2 wide, needs %3").arg(describe(*label)).arg(label->width()).arg(label->minimumSizeHint().width()));
			}
			// [[BPR-2506]]. A wrapped label is as tall as its words at its
			// width: shorter, Qt centres them and cuts the first and last
			// lines. A label that bounds its own lines says so with a maximum.
			if (const auto* const label = qobject_cast<const QLabel*>(child);
				label != nullptr && label->wordWrap() && !label->text().isEmpty() && label->pixmap().isNull() && label->maximumHeight() == QWIDGETSIZE_MAX
				&& (label->height() < label->heightForWidth(label->width()) || !label->hasHeightForWidth())) {
				found.push_back(QStringLiteral("%1 is %2 tall at %3 wide, its words need %4%5")
									.arg(describe(*label))
									.arg(label->height())
									.arg(label->width())
									.arg(label->heightForWidth(label->width()))
									.arg(label->hasHeightForWidth() ? QString{ } : QStringLiteral(" (its height does not follow its width)")));
			}
			if (const auto* const bar = qobject_cast<const QTabBar*>(child); bar != nullptr) {
				for (int index = 0; index < bar->count(); ++index) {
					if (bar->isTabVisible(index) && bar->tabRect(index).right() >= bar->width()) {
						found.push_back(QStringLiteral("%1's tab %2 \"%3\" ends at %4 in a %5 px bar (hint %6, header %7)").arg(describe(*bar)).arg(index).arg(bar->tabText(index)).arg(bar->tabRect(index).right() + 1).arg(bar->width()).arg(bar->sizeHint().width()).arg(bar->parentWidget() != nullptr ? bar->parentWidget()->width() : -1));
					}
				}
			}
		}
		return found;
	}

	/// \brief Every way \p aSurface (a drawer, or a tab's page in one) pans
	/// sideways: a horizontal scroll bar shown, sideways range a trackpad can
	/// pan even with the bar turned off, or scrolled content wider than its
	/// viewport.
	[[nodiscard]] auto pans_sideways(const QWidget& aSurface) -> QStringList
	{
		auto found = QStringList{ };
		auto areas = aSurface.findChildren<QAbstractScrollArea*>();
		if (auto* const self = qobject_cast<QAbstractScrollArea*>(const_cast<QWidget*>(&aSurface)); self != nullptr) {
			areas.push_front(self);
		}
		for (const auto* const area : areas) {
			if (!area->isVisible() || area->viewport()->width() <= 0) {
				continue;
			}
			const auto* const bar = area->horizontalScrollBar();
			if (bar->isVisible()) {
				found.push_back(QStringLiteral("%1 shows a horizontal scroll bar").arg(describe(*area)));
			}
			if (bar->maximum() > bar->minimum()) {
				found.push_back(QStringLiteral("%1 pans %2 px sideways").arg(describe(*area)).arg(bar->maximum() - bar->minimum()));
			}
			if (const auto* const scroll = qobject_cast<const QScrollArea*>(area); scroll != nullptr && scroll->widget() != nullptr && scroll->widget()->isVisible()
				&& scroll->widget()->width() > scroll->viewport()->width()) {
				// Name what forces the width, innermost first, so the failure
				// says what to wrap or elide: a visible part whose own minimum,
				// where it stands, reaches past the viewport.
				const auto* const content = scroll->widget();
				// With the right margins of the layouts that hold it, which the
				// content's own minimum adds ([[BPR-2335]]: a part 1 px short
				// of the edge by itself still made the content 1 px too wide).
				const auto reach = [content](const QWidget& aPart) {
					auto margins = 0;
					for (const auto* holder = aPart.parentWidget(); holder != nullptr; holder = holder->parentWidget()) {
						margins += holder->layout() != nullptr ? holder->layout()->contentsMargins().right() : 0;
						if (holder == content) {
							break;
						}
					}
					return aPart.mapTo(content, QPoint{ 0, 0 }).x() + std::max(aPart.minimumWidth(), aPart.minimumSizeHint().width()) + margins;
				};
				const auto limit = scroll->viewport()->width();
				auto       past  = QStringList{ };
				for (const auto* const child : content->findChildren<QWidget*>()) {
					if (!child->isVisible() || reach(*child) <= limit || past.size() >= 6) {
						continue;
					}
					const auto inner = std::ranges::any_of(child->findChildren<QWidget*>(), [&](const QWidget* aInner) { return aInner->isVisible() && reach(*aInner) > limit; });
					if (!inner) {
						past.push_back(QStringLiteral("%1 reaches %2").arg(describe(*child)).arg(reach(*child)));
					}
				}
				found.push_back(QStringLiteral("%1's content is %2 wide in a %3 px viewport (%4)").arg(describe(*area)).arg(scroll->widget()->width()).arg(scroll->viewport()->width()).arg(past.join(QStringLiteral(", "))));
			}
		}
		return found;
	}

	/// Every surface state that failed, so one run names them all.
	std::vector<std::string> failures;

	void require_whole(const QWidget& aSurface, const std::string& aWhere, const qt::drawer_principles* aPrinciples = nullptr)
	{
		if (const auto problems = clipped(aSurface); !problems.isEmpty()) {
			failures.push_back(aWhere + ": clipped: " + problems.join(QStringLiteral("; ")).toStdString());
		}
		if (aPrinciples != nullptr) {
			if (const auto violations = qt::drawer_principle_violations(aSurface, *aPrinciples); !violations.isEmpty()) {
				failures.push_back(aWhere + ": RFC-BPR-0085's principles broken: " + violations.join(QStringLiteral("; ")).toStdString());
			}
		}
	}

	/// \brief A drawer never pans sideways.
	void require_still(const QWidget& aSurface, const std::string& aWhere)
	{
		if (const auto panning = pans_sideways(aSurface); !panning.isEmpty()) {
			failures.push_back(aWhere + ": pans sideways: " + panning.join(QStringLiteral("; ")).toStdString());
		}
	}

	/// \brief A drawer, or a tab's page in one: whole, and it never pans sideways.
	void require_drawer(const QWidget& aSurface, const std::string& aWhere, const qt::drawer_principles* aPrinciples = nullptr)
	{
		require_whole(aSurface, aWhere, aPrinciples);
		require_still(aSurface, aWhere);
	}

	void save(const QWidget& aWidget, const QString& aName)
	{
		const auto root = qEnvironmentVariable("BPR_DRAWER_FIT_RENDER_ROOT");
		if (!root.isEmpty()) {
			expect(const_cast<QWidget&>(aWidget).grab().save(QStringLiteral("%1/%2.png").arg(root, aName), "PNG"), "the render is saved: " + aName.toStdString());
		}
	}

	/// \brief The WCAG contrast of two opaque colours.
	[[nodiscard]] auto contrast(const QColor& aOne, const QColor& aOther) -> double
	{
		const auto luminance = [](const QColor& aColour) {
			const auto channel = [](const double aValue) { return aValue <= 0.04045 ? aValue / 12.92 : std::pow((aValue + 0.055) / 1.055, 2.4); };
			return 0.2126 * channel(aColour.redF()) + 0.7152 * channel(aColour.greenF()) + 0.0722 * channel(aColour.blueF());
		};
		const auto light = std::max(luminance(aOne), luminance(aOther));
		const auto dark  = std::min(luminance(aOne), luminance(aOther));
		return (light + 0.05) / (dark + 0.05);
	}

	/// \brief The checks themselves fail on what they claim to catch.
	void test_the_checks_catch_clipping()
	{
		QWidget surface;
		surface.resize(200, 120);
		auto* const past = new QPushButton{ QStringLiteral("Past the edge"), &surface };
		past->setGeometry(150, 10, 100, 30);
		surface.show();
		settle();
		expect(!clipped(surface).isEmpty(), "negative control: a control past the surface's edge is caught");
		past->setGeometry(10, 10, 20, 30);
		settle();
		expect(!clipped(surface).isEmpty(), "negative control: a button narrower than its words is caught");
		delete past;
		auto* const label = new QLabel{ QStringLiteral("A label much wider than the room it was given"), &surface };
		label->setGeometry(10, 10, 60, 20);
		label->show();
		settle();
		expect(!clipped(surface).isEmpty(), "negative control: an unwrapped label narrower than its words is caught");
		delete label;
		auto* const wrapped = new QLabel{ QStringLiteral("A wrapped label given two lines' height for words that need four lines at this width"), &surface };
		wrapped->setWordWrap(true);
		wrapped->setGeometry(10, 10, 90, 2 * wrapped->fontMetrics().lineSpacing());
		wrapped->show();
		settle();
		expect(!clipped(surface).isEmpty(), "negative control: a wrapped label shorter than its words is caught");
		wrapped->setGeometry(10, 10, 90, wrapped->heightForWidth(90));
		settle();
		expect(clipped(surface).isEmpty(), "and a wrapped label as tall as its words is whole");
		delete wrapped;
		auto* const bar = new QTabBar{ &surface };
		bar->setUsesScrollButtons(true);
		for (const auto* name : { "Comments", "Tour", "Agent", "Another tab" }) {
			bar->addTab(QString::fromLatin1(name));
		}
		bar->setGeometry(10, 10, 80, 30);
		bar->show();
		settle();
		expect(!clipped(surface).isEmpty(), "negative control: a tab bar too narrow for its tabs is caught");
		surface.resize(480, 120);
		bar->setGeometry(0, 0, 480, 30);
		settle();
		expect(clipped(surface).isEmpty(), "and the same parts with room are whole");

		// A drawer that pans: its bar turned off still pans by trackpad.
		QScrollArea scroll;
		scroll.resize(200, 120);
		scroll.setWidgetResizable(true);
		scroll.setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		auto* const content = new QWidget{ };
		content->setMinimumWidth(320);
		scroll.setWidget(content);
		scroll.show();
		settle();
		expect(!pans_sideways(scroll).isEmpty(), "negative control: content wider than the viewport pans though the bar is off");
		scroll.setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
		settle();
		expect(pans_sideways(scroll).size() >= 2, "negative control: a horizontal scroll bar is caught");
		content->setMinimumWidth(0);
		settle();
		expect(pans_sideways(scroll).isEmpty(), "and content that fits does not pan");
	}

	// ---- The Overview's Status drawer ---------------------------------------

	[[nodiscard]] auto status_projection() -> application::pull_request_overview_projection
	{
		auto projected                = application::pull_request_overview_projection{ };
		projected.Owner               = "EpicGames";
		projected.RepositoryName      = "UnrealEngine";
		projected.Number              = core::pull_request_number{ 14366U };
		projected.Title               = "Hair strand lighting fixes";
		projected.Body                = "Fixes three crashes.";
		projected.AuthorLogin         = "jiayin";
		projected.BaseRef             = "release";
		projected.HeadRef             = "hair-strand";
		projected.CommitCount         = 4U;
		projected.ReturnedCommitCount = 4U;
		projected.Participants        = {
			{ .Login = "jiayin", .Role = application::overview_participant_role::author, .Signoff = application::overview_signoff::uploaded },
			{ .Login = "mike", .Role = application::overview_participant_role::reviewer, .Signoff = application::overview_signoff::changes_requested, .Viewer = true },
			{ .Login = "rcaloca", .Role = application::overview_participant_role::reviewer, .Signoff = application::overview_signoff::approved },
		};
		projected.SinceLastReview = application::overview_since_last_review{
			.Known               = true,
			.ReviewedAt          = core::observed_utc_milliseconds{ 1'770'000'000'000 },
			.Uploads             = 2U,
			.FilesChanged        = 2U,
			.RepliesToMe         = 1U,
			.MyUnresolvedThreads = 2U,
		};
		projected.Progress        = { .FilesRead = 1U, .FilesTotal = 3U, .PrivateNotes = 1U, .DraftedComments = 1U };
		projected.MergeState      = "Conflicts";
		projected.MergeTone       = application::overview_merge_tone::blocked;
		projected.MergeConditions = { "Review required", "build-linux failed", "lint failed" };
		projected.ReviewRequests  = { { .Name = "EpicGames/render", .DisplayName = "Render", .Team = true, .CodeOwner = true }, { .Name = "tbutler" } };
		projected.Checks          = { .Passed = 33U, .Failed = 2U, .Skipped = 2U };
		for (const auto& [name, failed] : { std::pair{ "build-linux-with-a-long-matrix-name", true }, std::pair{ "lint", true }, std::pair{ "test-mac", false } }) {
			projected.CheckRows.push_back({ .Identity = std::string{ "check:" } + name, .Name = name, .Kind = "Check run", .Outcome = failed ? "Failed" : "Passed", .Failed = failed });
		}
		auto& status          = projected.Status;
		status.Viewer         = "mike";
		status.Roles          = { .ViewerKnown = true,
								  .Roles       = { { .Kind = core::review_role_kind::team_requested, .CodeOwner = true, .Teams = { "EpicGames/render" }, .Reason = core::team_membership_reason::needs_read_org },
												   { .Kind = core::review_role_kind::reviewed, .Review = core::my_review_state::changes_requested },
												   { .Kind = core::review_role_kind::mentioned, .Mention = core::mention_place::comment } } };
		status.Attention      = { { .Kind = core::status_attention_kind::conflicts, .Count = 1U },
								  { .Kind = core::status_attention_kind::failed_checks, .Count = 2U, .Names = { "build-linux-with-a-long-matrix-name", "lint" } },
								  { .Kind = core::status_attention_kind::waiting_on, .Count = 2U, .Names = { "EpicGames/render", "tbutler" } } };
		status.OpenConditions = { "Review required" };
		return projected;
	}

	void test_the_status_drawer_fits()
	{
		for (const auto& [mode, name] : themes) {
			auto profile = profile_for(mode);
			for (const auto width : { application::minimum_status_drawer_width, application::maximum_status_drawer_width }) {
				for (const auto open : { false, true }) {
					qt::pull_request_overview_page page;
					profile.apply_to(page);
					page.adopt_appearance(profile);
					page.resize(1'240, open ? 1'500 : 900);
					page.present(status_projection());
					page.set_new_threads(3U);
					page.set_new_conversation_comments(2U);
					// The replies that wait, a link row with its second line.
					page.set_replies_to_me({ .Replies = 12U, .Conversations = 5U, .From = { "reviewer-with-a-long-login", "observer-three", "jiayin" } });
					page.show();
					page.status_drawer()->adopt({ .Width = width, .State = core::workbench_drawer_state::expanded });
					for (std::size_t index = 0U; index < qt::overview_status_section_count; ++index) {
						page.status_section_header(static_cast<qt::overview_status_section>(index))->setChecked(open);
					}
					settle();
					auto* const drawer = page.status_drawer();
					const auto  where  = std::string{ "Status " } + name + " at " + std::to_string(width) + (open ? ", every section open" : ", sections closed");
					expect(drawer->isVisible() && drawer->width() >= static_cast<int>(width), where + ": the drawer is shown at its width (" + std::to_string(drawer->width()) + ")");
					const auto principles = qt::drawer_principles{ };
					require_drawer(*drawer, where, &principles);
					save(*drawer, QStringLiteral("status-%1-%2-%3").arg(QString::fromLatin1(name)).arg(width).arg(open ? QStringLiteral("open") : QStringLiteral("closed")));
				}
			}
		}
	}

	// ---- The workbench's drawer tabs, sheet and pages ------------------------

	[[nodiscard]] auto pull_request_comments() -> std::vector<application::github_conversation_projection>
	{
		auto summary        = application::github_conversation_projection{ };
		summary.Id          = "review:one";
		summary.Kind        = application::github_conversation_kind::review;
		summary.AuthorLogin = "reviewer-with-a-long-login";
		summary.Body        = "Please check both files. The retry budget on the second view needs fixing before this lands; everything else is small and can follow.";
		summary.ReviewState = application::github_review_state_projection::changes_requested;
		summary.CreatedAt   = "2026-10-18T01:00:00Z";
		auto old            = application::github_conversation_projection{ };
		old.Id              = "issue-comment:old";
		old.AuthorLogin     = "author";
		old.Body            = "First comment on the pull request, long enough to wrap in the narrowest drawer the reviewer can drag it to.";
		old.CreatedAt       = "2026-10-17T00:00:00Z";
		auto fresh          = old;
		fresh.Id            = "issue-comment:new";
		fresh.Body          = "New comment";
		fresh.CreatedAt     = "2026-10-18T02:00:00Z";
		return { summary, fresh, old };
	}

	[[nodiscard]] auto sheet_review() -> qt::review_submission_editor_projection
	{
		const auto head  = core::parse_git_commit_oid("abcdef0123456789abcdef0123456789abcdef01").value();
		auto       draft = core::review_submission_draft{
			.Id            = core::review_submission_draft_id{ 1U },
			.Target        = { .Host = core::git_host_id{ 1U }, .Repository = core::repository_id{ 2U }, .PullRequest = core::pull_request_id{ 3U }, .ExpectedHead = head },
			.ActingAccount = core::github_account_id{ 4U },
			.Body          = "Nice cleanup overall. The retry budget on the second view needs fixing before this lands; everything else is small and can follow.",
		};
		const auto comment = [](const std::uint64_t aId, const char* aPath, const std::uint32_t aLine, const char* aWords) {
			auto made          = core::review_submission_comment{ };
			made.Draft         = core::review_draft_id{ aId };
			made.DraftRevision = 1U;
			made.Path          = aPath;
			made.Line          = aLine;
			made.Body          = aWords;
			return made;
		};
		draft.Comments = {
			comment(7U, "src/engine/renderer.cpp", 439U, "issue (blocking): The retry budget resets every frame, so a view that keeps failing never stops retrying. Move the counter onto the view."),
			comment(8U, "src/engine/shaders/post/a-rather-long-directory-name/bloom.frag", 2U, "thought: The bloom threshold is hard-coded."),
			comment(9U, "README.md", 5U, "praise: Thanks for documenting the new folder layout."),
		};
		return { .Draft = draft, .Controls = core::controls(draft), .TargetDescription = QStringLiteral("github.example.test · synthetic-owner/synthetic-repository#17"), .Prepared = core::prepare_review_decision(draft, { }) };
	}

	/// \brief RFC-BPR-0127. My Local comments where Notes kept its notes:
	/// one on the pull request, one on the whole file shown and one on
	/// another file.
	[[nodiscard]] auto local_comments() -> std::vector<qt::local_comment_card>
	{
		return {
			{ .Id = 3, .Revision = 1, .Body = QStringLiteral("Before approving: run the soak test with the retry budget at 1."), .Place = qt::local_comment_place::pull_request },
			{ .Id = 4, .Revision = 1, .Body = QStringLiteral("The new clamp at 4.0 changes behaviour on 5K displays. Worth a test?"), .Place = qt::local_comment_place::whole_file },
			{ .Id = 5, .Revision = 1, .Body = QStringLiteral("Should Renderer be non-copyable now?"), .Place = qt::local_comment_place::other_file, .Path = QStringLiteral("src/engine/renderer.h"), .PathLine = 12U },
		};
	}

	/// \brief How the Comments drawer reaches its width: restored from the
	/// window's remembered layout, as at startup, or dragged by its seam.
	enum class reached : std::uint8_t { restored,
										dragged };

	/// \brief A window in Review with both drawers open, themed, its
	/// Comments drawer at \p aDrawerWidth.
	void open_review(qt::workbench_window& aWindow, qt::appearance_profile& aProfile, const int aWindowWidth, const std::uint32_t aDrawerWidth, const reached aHow = reached::restored)
	{
		aWindow.resize(aWindowWidth, 900);
		aProfile.apply_to(aWindow);
		aWindow.show();
		auto opened   = application::workbench_projection{ };
		auto commands = core::workbench_command_delta{ };
		for (std::size_t index = 0U; index < core::workbench_command_count; ++index) {
			commands.Commands[index] = { .Id = static_cast<core::workbench_command_id>(index), .Enabled = true, .DisabledReason = core::workbench_reason_code::none };
		}
		opened.Commands = commands;
		opened.Drawers  = core::workbench_drawer_delta{ .Files = core::workbench_drawer_state::expanded, .Conversations = core::workbench_drawer_state::expanded };
		opened.Layout   = application::workbench_layout_delta{ .FilesWidth = 260U, .ConversationsWidth = aHow == reached::restored ? aDrawerWidth : 400U };
		aWindow.publish(opened);
		settle();
		aWindow.choose_modality(qt::review_modality::review);
		settle();
		if (aHow == reached::dragged) {
			// The conversations drawer is the splitter's last widget.
			auto* const splitter = aWindow.central_splitter();
			splitter->move_handle(3, splitter->width() - static_cast<int>(aDrawerWidth) - splitter->handleWidth());
			settle();
		}
	}

	/// \brief Drags the conversations drawer, the splitter's last widget, to
	/// \p aWidth, as a person does.
	void drag_conversations_drawer(qt::workbench_window& aWindow, const std::uint32_t aWidth)
	{
		auto* const splitter = aWindow.central_splitter();
		splitter->move_handle(3, splitter->width() - static_cast<int>(aWidth) - splitter->handleWidth());
		settle();
	}

	void present_tour(qt::workbench_window& aWindow)
	{
		auto* const editor = aWindow.tour_editor();
		editor->set_dispatch([](core::tour_command) { }, [](qt::tour_editor_action) { });
		auto tour       = tests::review_tour_fixture();
		auto second     = tour.Stops.front();
		second.Id       = core::tour_stop_id{ 2 };
		second.Title    = "Zero width is a real state, and this stop's title is long enough to wrap";
		second.Body     = "During an interactive resize Qt reports a width of 0 for one frame.";
		tour.LastStopId = 2;
		tour.Stops.push_back(second);
		application::tour_presentation presentation;
		presentation.Draft    = std::make_shared<const core::review_tour>(tour);
		presentation.Selected = core::tour_stop_id{ 2 };
		editor->present(presentation);
	}

	/// \brief RFC-BPR-0133. Makes \p aWindow the pull request's author's and
	/// stands in for the tab host, so the tour's tab opens and closes.
	void author_with_tour_tab(qt::workbench_window& aWindow)
	{
		aWindow.set_pull_request_author_case(core::author_case::open_pull_request);
		aWindow.set_document_tab_dispatch([&aWindow](const core::document_tab_intent& aIntent) {
			auto tabs = application::document_tabs_projection{ };
			if (std::holds_alternative<core::open_tour_tab_intent>(aIntent)) {
				tabs.Tabs.push_back({ .Id = core::document_tab_id{ 1 }, .State = core::document_tab_view_state::ready, .Active = true, .Tour = true });
			}
			aWindow.publish(tabs);
		});
	}

	void test_the_drawer_tabs_fit()
	{
		for (const auto& [mode, name] : themes) {
			auto profile = profile_for(mode);
			for (const auto& [width, how] : { std::pair{ 280U, reached::restored }, std::pair{ 280U, reached::dragged }, std::pair{ 760U, reached::restored }, std::pair{ 760U, reached::dragged } }) {
				qt::workbench_window window;
				open_review(window, profile, width == 280U ? 1'280 : 1'920, width, how);
				auto* const drawer = window.conversations_drawer();
				const auto  at     = std::string{ " " } + name + " at " + std::to_string(width) + (how == reached::restored ? " (restored)" : " (dragged)");
				// [[BPR-2599]]. Or its floor, which grows with a wider font.
				const auto wide = std::max(static_cast<int>(width), drawer->minimumWidth());
				expect(drawer->isVisible() && drawer->width() == wide, "the Comments drawer is " + std::to_string(wide) + " pixels" + at + " (" + std::to_string(drawer->width()) + ")");

				// Comments, with the quiet link to the pull request's
				// conversation on Overview ([[BPR-1781]]).
				window.conversation_panel()->adopt(pull_request_comments(), QString{ });
				window.tray_tabs()->setCurrentIndex(0);
				settle();
				auto* const cards = window.conversation_panel()->cards();
				auto* const chip  = cards->pull_request_comments_chip();
				expect(chip != nullptr && chip->isVisible() && chip->text() == QStringLiteral("Pull request conversation"), "the link to the pull request's conversation waits at the edge" + at);
				expect(chip->geometry().right() < cards->viewport()->width(), "the link fits the drawer" + at);
				require_drawer(*drawer, "Comments with the edge link" + at);
				save(window, QStringLiteral("comments-chip-%1-%2").arg(QString::fromLatin1(name)).arg(width));
				expect(!cards->pull_request_comments_shown(), "Review's Comments has no pull request mode" + at);

				// RFC-BPR-0127. Local comments, where Notes was: the chips for
				// this whole file and other files beside the link.
				window.present_local_comments(local_comments());
				settle();
				expect(cards->local_file_chip()->isVisible() && cards->local_elsewhere_chip()->isVisible(), "the Local comment chips show" + at);
				require_drawer(*drawer, "Comments with the Local comment chips" + at);
				save(window, QStringLiteral("local-chips-%1-%2").arg(QString::fromLatin1(name)).arg(width));

				// Beside a report in front: no file's comments, but the report's
				// chats: how to start one, then a row each.
				window.conversation_panel()->set_beside_report(true);
				settle();
				auto* const chats = window.report_chats();
				expect(chats != nullptr && chats->isVisible() && chats->empty_label()->isVisible() && !cards->isVisible(), "beside a report Comments says how to start a chat" + at);
				require_drawer(*drawer, "Comments beside a report" + at);
				save(window, QStringLiteral("comments-beside-report-%1-%2").arg(QString::fromLatin1(name)).arg(width));
				{
					auto rows = std::vector<core::report_chat_row>{ };
					for (const auto activity : { core::item_chat_activity::unread, core::item_chat_activity::answering, core::item_chat_activity::proposal_waiting, core::item_chat_activity::read }) {
						auto& row    = rows.emplace_back();
						row.Key      = "report:1:" + std::to_string(rows.size());
						row.Title    = "A zero height still reaches the swap chain when src/engine/shaders/post/a-rather-long-directory-name/bloom.frag is read";
						row.Path     = "src/engine/shaders/post/a-rather-long-directory-name/bloom.frag";
						row.First    = 12U;
						row.Last     = 13U;
						row.Rounds   = 2U;
						row.Activity = activity;
						row.Excerpt  = "The width is clamped but the height reaches the swap chain as it arrives, and a minimised window reports zero.";
					}
					chats->present(rows);
					chats->show_page(core::report_chats_page::list);
					settle();
					expect(chats->row_button(3U) != nullptr && chats->row_button(3U)->isVisibleTo(drawer), "the report's chats are listed" + at);
					require_drawer(*drawer, "the report's chats" + at);
					save(window, QStringLiteral("report-chats-%1-%2").arg(QString::fromLatin1(name)).arg(width));
					chats->present({ });
					chats->show_page(core::report_chats_page::empty);
				}
				window.conversation_panel()->set_beside_report(false);
				settle();
				const auto principles = qt::drawer_principles{ };

				// RFC-BPR-0133. The Tour tab. For the author with no tour: the
				// invitation.
				author_with_tour_tab(window);
				window.tour_editor()->set_dispatch([](core::tour_command) { }, [](qt::tour_editor_action) { });
				{
					application::tour_presentation none;
					none.Draft = std::make_shared<const core::review_tour>(core::review_tour{ .Id = core::tour_draft_id{ 1 } });
					window.tour_editor()->present(none);
				}
				window.tray_tabs()->setCurrentIndex(1);
				settle();
				expect(window.tour_drawer_content() == core::tour_drawer_content::invitation && window.tour_invitation()->isVisibleTo(drawer), "the author with no tour is invited to prepare one" + at);
				require_drawer(*drawer, "the Tour tab's invitation" + at);
				save(window, QStringLiteral("tour-invitation-%1-%2").arg(QString::fromLatin1(name)).arg(width));
				// The follower: the route, with none of the writer's controls.
				present_tour(window);
				window.follow_tour();
				window.tour_editor()->show_stops();
				settle();
				expect(window.tray_tabs()->currentIndex() == 1 && window.tour_editor()->mode() == qt::tour_editor_mode::route && window.tour_drawer_content() == core::tour_drawer_content::follower,
					   "the Tour tab follows the tour" + at);
				expect(window.tour_editor()->edit_tour_button()->isVisibleTo(drawer) && window.tour_editor()->next_button()->isVisibleTo(drawer) && !window.tour_editor()->tour_agent()->isVisibleTo(drawer),
					   "the follower has Edit tour and its steps, and no drafting row" + at);
				require_drawer(*drawer, "the Tour follower" + at);
				require_whole(*window.tour_editor(), "the Tour follower's route" + at, &principles);
				save(window, QStringLiteral("tour-follower-%1-%2").arg(QString::fromLatin1(name)).arg(width));
				// Beside the tour's tab: the tour's chats, how to start one and
				// then a row each. The chat itself is the composed course's.
				// [[BPR-2653]]. The tour's tab has the drawer's one tab, Tour,
				// which holds its chats; Author's own row has no Tour tab.
				window.open_tour_tab();
				settle();
				{
					auto* const tourChats = window.tour_chats();
					expect(window.tour_tab_shown() && window.tour_drawer_content() == core::tour_drawer_content::chats && tourChats->isVisibleTo(drawer) && tourChats->empty_label()->isVisibleTo(drawer),
						   "beside the tour's tab the Tour tab says how to start a chat" + at);
					require_drawer(*drawer, "the tour's chats, none yet" + at);
					save(window, QStringLiteral("tour-chats-empty-%1-%2").arg(QString::fromLatin1(name)).arg(width));
					auto rows = std::vector<core::report_chat_row>{ };
					for (const auto activity : { core::item_chat_activity::unread, core::item_chat_activity::answering, core::item_chat_activity::proposal_waiting, core::item_chat_activity::read }) {
						auto& row    = rows.emplace_back();
						row.Key      = rows.size() == 1U ? std::string{ "tour" } : "stop:" + std::to_string(rows.size());
						row.Title    = rows.size() == 1U ? std::string{ "The whole tour" } : "Stop " + std::to_string(rows.size() - 1U) + ": Zero width is a real state, and this stop's title is long enough to wrap in a narrow drawer";
						row.Path     = rows.size() == 1U ? std::string{ } : std::string{ "src/engine/shaders/post/a-rather-long-directory-name/bloom.frag" };
						row.First    = rows.size() == 1U ? 0U : 12U;
						row.Last     = rows.size() == 1U ? 0U : 13U;
						row.Rounds   = 2U;
						row.Activity = activity;
						row.Excerpt  = "The width is clamped but the height reaches the swap chain as it arrives, and a minimised window reports zero.";
					}
					tourChats->present(rows);
					tourChats->show_page(core::report_chats_page::list);
					settle();
					expect(tourChats->row_button(3U) != nullptr && tourChats->row_button(3U)->isVisibleTo(drawer), "the tour's chats are listed" + at);
					require_drawer(*drawer, "the tour's chats" + at);
					save(window, QStringLiteral("tour-chats-%1-%2").arg(QString::fromLatin1(name)).arg(width));
				}
				window.publish(application::document_tabs_projection{ });
				window.choose_modality(qt::review_modality::review);
				settle();

				// The Agent tab.
				window.tray_tabs()->setCurrentIndex(2);
				settle();
				expect(window.agent_tab() != nullptr && window.agent_tab()->isVisible(), "the Agent tab shows" + at);
				require_drawer(*drawer, "the Agent tab" + at);
				save(window, QStringLiteral("agent-%1-%2").arg(QString::fromLatin1(name)).arg(width));
				// Look prompts-v002 (owner: "the drawer is back to having a
				// horizontal panning/scrolling"): the pending list, with long
				// messages, an edit in place and a long state, never makes the
				// drawer wider than it is.
				{
					const auto words = QStringLiteral("Explain why the renderer clamps the resize before the next frame and whether the shaders under src/engine/shaders/post still compile");
					auto       rows  = std::vector<qt::agent_tab_view::queue_row>{
						{ .Id = 1U, .Label = words, .Sending = true },
						{ .Id = 2U, .Label = words, .Text = words },
						{ .Id = 3U, .Label = QStringLiteral("Explain this file") },
						// RFC-BPR-0126 AC04: sent before a crash, not known to
						// have arrived; it offers Discard.
						{ .Id = 4U, .Label = words, .Sending = true, .Uncertain = true },
					};
					auto discarded = std::optional<std::uint64_t>{ };
					window.agent_tab()->set_queue_dispatch(qt::agent_tab_view::queue_dispatch{ .Discard = [&discarded](const std::uint64_t aId) { discarded = aId; } });
					window.agent_tab()->present_queue_rows(rows, QStringLiteral("Paused: the queue waits for the agent's current answer and for you to resume it"), true);
					settle();
					// The window has no agent set up here, so the tab shows its
					// setup; the conversation page, where the list lives, is put
					// in front as a set-up agent's would be.
					QStackedWidget* pages      = nullptr;
					QWidget*        conversing = nullptr;
					for (QWidget* w = window.agent_tab()->queue_list(); w != nullptr && w != window.agent_tab(); w = w->parentWidget()) {
						if (auto* const stack = qobject_cast<QStackedWidget*>(w->parentWidget()); stack != nullptr) {
							pages      = stack;
							conversing = w;
							break;
						}
					}
					auto* const shown = pages != nullptr ? pages->currentWidget() : nullptr;
					if (pages != nullptr) {
						pages->setCurrentWidget(conversing);
					}
					settle();
					expect(window.agent_tab()->queue_list()->isVisible(), "the pending list shows" + at);
					require_drawer(*drawer, "the Agent tab with its pending list" + at);
					// Look prompts-v004: the card's controls are icons alone,
					// each with a tooltip, so the message keeps the width.
					for (const auto* const controlName : { "agentQueueEdit", "agentQueueSteer", "agentQueueRemove" }) {
						auto* const control = window.agent_tab()->queue_list()->findChild<QAbstractButton*>(QString::fromLatin1(controlName));
						expect(control != nullptr && control->text().isEmpty() && !control->toolTip().isEmpty() && control->width() <= 24, std::string{ controlName } + " is an icon with a tooltip" + at);
					}
					for (auto* const scroll : window.agent_tab()->findChildren<QScrollArea*>()) {
						if (scroll->isVisible() && scroll->widget() != nullptr) {
							expect(scroll->widget()->width() <= scroll->viewport()->width(), "the Agent tab never pans sideways" + at);
						}
					}
					save(window, QStringLiteral("agent-queue-%1-%2").arg(QString::fromLatin1(name)).arg(width));
					// Only the uncertain message offers Discard, and the press
					// only asks the host (the tab decides nothing).
					const auto discards = window.agent_tab()->queue_list()->findChildren<QAbstractButton*>(QStringLiteral("agentQueueDiscard"));
					expect(discards.size() == 1 && discards.front()->isVisibleTo(window.agent_tab()->queue_list()), "the uncertain message alone offers Discard" + at);
					discards.front()->click();
					expect(discarded == std::optional<std::uint64_t>{ 4U }, "Discard asks to discard that message" + at);
					window.agent_tab()->set_queue_dispatch({ });
					window.agent_tab()->present_queue_rows({ }, { }, false);
					if (pages != nullptr && shown != nullptr) {
						pages->setCurrentWidget(shown);
					}
					settle();
				}
				window.hide();
			}
		}
	}

	/// \brief [[BPR-1781]]. Overview's drawer with each tab: Status,
	/// Commits, the pull request's conversation in Comments, the tour as an
	/// author with a draft, as an author with none and as a reader of a
	/// published tour, and the Agent tab; whole and still in every theme at
	/// the narrowest, default and widest widths.
	void test_the_overview_conversation_tabs_fit()
	{
		for (const auto& [mode, name] : themes) {
			auto profile = profile_for(mode);
			for (const auto width : { application::minimum_status_drawer_width, application::default_status_drawer_width, application::maximum_status_drawer_width }) {
				for (const auto* const tour : { "draft", "none", "reader" }) {
					qt::workbench_window window;
					open_review(window, profile, 1'480, 400U);
					window.conversation_panel()->adopt(pull_request_comments(), QString{ });
					window.present_local_comments(local_comments());
					auto       projected = status_projection();
					const auto author    = std::string_view{ tour } != "reader";
					if (author) {
						projected.Status.Roles.Roles.insert(projected.Status.Roles.Roles.begin(), core::review_role{ .Kind = core::review_role_kind::author });
					}
					window.choose_modality(qt::review_modality::overview);
					// The core collapses every drawer as Overview is chosen
					// ([[BPR-0674]]); this window has no core, so it is told.
					auto collapsed    = application::workbench_projection{ };
					collapsed.Drawers = core::workbench_drawer_delta{ .Files = core::workbench_drawer_state::collapsed, .Conversations = core::workbench_drawer_state::collapsed, .Repositories = core::workbench_drawer_state::collapsed };
					window.publish(collapsed);
					window.publish(projected);
					auto* const editor = window.tour_editor();
					editor->set_dispatch([](core::tour_command) { }, [](qt::tour_editor_action) { });
					auto fixture       = tests::review_tour_fixture();
					auto second        = fixture.Stops.front();
					second.Id          = core::tour_stop_id{ 2 };
					second.Title       = "Zero width is a real state, and this stop's title is long enough to wrap";
					second.Preparation = core::tour_preparation::needs_attention;
					fixture.LastStopId = 2;
					fixture.Stops.push_back(second);
					application::tour_presentation presentation;
					// RFC-BPR-0133. The author's window: a private draft and
					// Prepare review tour are the author's alone.
					window.set_pull_request_author_case(core::author_case::open_pull_request);
					if (std::string_view{ tour } == "draft") {
						presentation.Draft = std::make_shared<const core::review_tour>(fixture);
					} else if (std::string_view{ tour } == "reader") {
						auto published       = fixture;
						published.Remote     = core::tour_remote_binding{ .Entity = "IC_root", .Actor = "jiayin", .Own = false };
						presentation.Draft   = std::make_shared<const core::review_tour>(core::review_tour{ });
						presentation.Offered = std::make_shared<const core::review_tour>(published);
					} else {
						presentation.Draft = std::make_shared<const core::review_tour>(core::review_tour{ });
					}
					editor->present(presentation);
					settle();
					auto* const drawer = window.overview_page()->status_drawer();
					drawer->adopt({ .Width = width, .State = core::workbench_drawer_state::expanded });
					settle();
					const auto at = std::string{ " " } + name + " at " + std::to_string(width) + " (tour: " + tour + ")";
					expect(window.showing_overview() && drawer->isVisible(), "Overview shows its drawer" + at);
					expect(drawer->tour_tab_shown(), "the Tour tab shows for an author and for a published tour" + at);
					const auto principles = qt::drawer_principles{ .NestedTabs = false };
					const auto tabs       = std::string_view{ tour } == "draft"
						? std::vector{ qt::overview_drawer_tab::status, qt::overview_drawer_tab::commits, qt::overview_drawer_tab::comments, qt::overview_drawer_tab::tour, qt::overview_drawer_tab::agent }
						: std::vector{ qt::overview_drawer_tab::tour };
					for (const auto tab : tabs) {
						drawer->show_tab(tab);
						settle();
						const auto which = tab == qt::overview_drawer_tab::status ? QStringLiteral("status")
							: tab == qt::overview_drawer_tab::commits             ? QStringLiteral("commits")
							: tab == qt::overview_drawer_tab::comments            ? QStringLiteral("comments")
							: tab == qt::overview_drawer_tab::tour                ? QStringLiteral("tour-%1").arg(QString::fromLatin1(tour))
																				  : QStringLiteral("agent");
						const auto where = "Overview's " + which.toStdString() + at;
						require_whole(*drawer->header(), where + " header", &principles);
						if (tab != qt::overview_drawer_tab::agent) {
							require_drawer(*drawer, where);
						} else {
							require_still(*drawer, where);
						}
						if (tab == qt::overview_drawer_tab::tour) {
							require_whole(*drawer->tour_summary(), where + " summary", &principles);
						}
						save(window, QStringLiteral("overview-%1-%2-%3").arg(which, QString::fromLatin1(name)).arg(width));
					}
				}
			}
		}
	}

	// ---- Author's drawer, and a local draft's tabs ---------------------------

	template <typename T>
	[[nodiscard]] auto made(T aResult, const std::string& aWhat)
	{
		expect(aResult.has_value(), aWhat);
		return std::move(*aResult);
	}

	[[nodiscard]] auto oid(const char aDigit) -> core::git_commit_oid { return core::parse_git_commit_oid(std::string(40U, aDigit)).value(); }

	/// \brief An organization's workflow with long names everywhere a name
	/// can be long: the workflow, its origin, its tasks and a program path.
	[[nodiscard]] auto long_workflow() -> core::workflow_configuration
	{
		const auto command = [](std::string aId, const core::workflow_slot aSlot, std::string aTask, const bool aRequired = false) {
			auto action        = core::workflow_action{ };
			action.Id          = std::move(aId);
			action.Slot        = aSlot;
			action.Task        = std::move(aTask);
			action.Binding     = core::workflow_binding::command;
			action.ProgramName = "synthetic-organization-pull-request-companion";
			action.Arguments   = { "--request", "{request}", "--response", "{response}" };
			action.Effects     = { core::workflow_effect::read_context, core::workflow_effect::run_check };
			action.Required    = aRequired;
			return action;
		};
		auto describe    = core::workflow_action{ };
		describe.Id      = "describe";
		describe.Slot    = core::workflow_slot::propose_description;
		describe.Task    = "Draft the description from the ticket, the design notes and the tour";
		describe.Binding = core::workflow_binding::agent;
		describe.Agent   = "writer";
		describe.Prompt  = "Draft a description.";
		describe.Effects = { core::workflow_effect::write_proposal };
		auto made        = core::workflow_configuration{ };
		made.PortableId  = "synthetic-organization-platform";
		made.Name        = "Synthetic Organization platform team pull request preparation";
		made.Origin      = "Synthetic Organization Platform Engineering Productivity";
		made.Actions     = { command("context", core::workflow_slot::gather_context, "Gather the ticket's context, linked designs and previous review threads"), describe,
							 command("template", core::workflow_slot::check_preparation, "Check the description against the organization's pull request template", true),
							 command("publish", core::workflow_slot::publish_draft, "Create the pull request with the organization's publisher"),
							 command("follow", core::workflow_slot::finish_publication, "Link the ticket and upload the screenshots to the review system") };
		return made;
	}

	/// \brief A local draft whose workflow holds a handed-off command, an
	/// agent row, a required check reported not met with a long finding, the
	/// organization's publisher chosen and a follow-up that waits.
	[[nodiscard]] auto workflow_draft() -> application::local_draft_workbench_projection
	{
		auto change     = core::draft_path_change{ };
		change.Path     = "src/engine/renderer/a-directory-name-long-enough-to-matter/frame_resize_budget.cpp";
		change.Change   = core::draft_change::modified;
		change.Left     = core::draft_side{ .Mode = 0100644, .Object = core::parse_git_entry_oid(std::string(40U, '2')).value() };
		change.Right    = core::draft_side{ .Mode = 0100644, .Object = core::parse_git_entry_oid(std::string(40U, '3')).value() };
		auto first      = core::local_draft_candidate{ };
		first.Head      = oid('a');
		first.TargetTip = oid('b');
		first.Base      = oid('c');
		first.Changes.push_back(std::move(change));
		auto worktree                  = core::local_draft_worktree{ };
		worktree.Location              = "/work/engine";
		worktree.Repository            = { .Volume = 1, .ObjectLow = 10 };
		worktree.Worktree              = { .Volume = 1, .ObjectLow = 11 };
		auto target                    = core::chosen_target{ };
		target.Target.Remote           = "origin";
		target.Target.Repository.Host  = "github.com";
		target.Target.Repository.Owner = "synthetic-owner";
		target.Target.Repository.Name  = "synthetic-repository";
		target.Target.Branch           = "main";
		auto draft                     = made(core::create_local_draft({ }, { std::string(32U, '1') }, worktree, "feature/renderer-resize-budget-with-a-long-branch-name", target, { }, first, 100),
											  "the draft is created");
		draft                          = made(core::select_workflow(draft, draft.Version, long_workflow(), 101), "the workflow is selected");
		draft                          = made(core::begin_action(draft, draft.Version, "template", { }, 102), "the check is handed off");
		auto unmet                     = core::workflow_response{ };
		unmet.Invocation               = core::find_record(*draft.Workflow, "template")->Invocation;
		unmet.Draft                    = draft.Id.Value;
		unmet.Action                   = "template";
		unmet.Outcome                  = core::workflow_outcome::findings;
		auto finding                   = core::workflow_finding{ };
		finding.Check                  = "template";
		finding.State                  = core::workflow_finding_state::unmet;
		finding.Detail                 = "The Testing section is missing; see docs/contributing/pull-request-template-for-the-platform-team.md";
		unmet.Findings.push_back(std::move(finding));
		draft                     = made(core::admit_workflow_response(draft, draft.Version, unmet, 103), "the check reports not met");
		draft                     = made(core::begin_action(draft, draft.Version, "context", { }, 104), "the context is handed off");
		draft.Workflow->Publisher = core::workflow_publisher::external;

		auto projected           = application::local_draft_workbench_projection{ };
		projected.Stage          = application::local_draft_stage::open;
		projected.Outcome        = application::local_draft_open_outcome::resumed;
		projected.Location       = draft.Worktree.Location;
		projected.Shown          = 1U;
		projected.Branch         = draft.Branch;
		projected.Source         = core::source_state::branch;
		projected.Draft          = draft;
		projected.AgentAvailable = true;
		// [[BPR-2511]]. The publish steps' push, behind Show command.
		projected.Publishing.Checked = true;
		projected.Publishing.Branch  = core::hosted_branch_state::missing;
		projected.Publishing.Push    = core::named_push{ .Directory  = "/work/engine",
														 .Repository = "https://github.com/synthetic-owner/synthetic-repository.git",
														 .Command    = "git -C /work/engine push https://github.com/synthetic-owner/synthetic-repository.git " + std::string(40U, 'a')
															 + ":refs/heads/feature/renderer-resize-budget-with-a-long-branch-name" };
		auto& workflow               = projected.Workflow;
		auto  option                 = application::local_draft_workflow_option{ };
		option.Id                    = "synthetic-organization-platform";
		option.Name                  = long_workflow().Name;
		option.Origin                = long_workflow().Origin;
		workflow.Available.push_back(std::move(option));
		workflow.UpdateAvailable = true;
		for (const auto& action : draft.Workflow->Workflow.Actions) {
			auto view   = application::local_draft_workflow_action_view{ };
			view.Action = action;
			if (const auto* const record = core::find_record(*draft.Workflow, action.Id); record != nullptr) {
				view.Record = *record;
			}
			if (action.Binding == core::workflow_binding::agent) {
				view.AgentName = "Writer agent with a long name";
			} else {
				view.Command      = { action.ProgramName, "--request", "/Users/someone/Library/Application Support/BetterPullReview/workflow/requests/0001/request.json" };
				view.CommandLine  = action.ProgramName + " --request '/Users/someone/Library/Application Support/BetterPullReview/workflow/requests/0001/request.json' --response "
														 "'/Users/someone/Library/Application Support/BetterPullReview/workflow/requests/0001/response.json'";
				view.RequestPath  = "/Users/someone/Library/Application Support/BetterPullReview/workflow/requests/0001/request.json";
				view.ResponsePath = "/Users/someone/Library/Application Support/BetterPullReview/workflow/requests/0001/response.json";
			}
			workflow.Actions.push_back(std::move(view));
		}
		return projected;
	}

	/// \brief [[BPR-2460]]. My pull request with no worktree here: the row's
	/// two buttons and the longest reason a refused set-up gives, Git's own
	/// words with a long address and an unbroken token in them. [[BPR-2633]].
	/// The refusal is a Fetch and Update whose fetch failed, so Fetch and
	/// Update stands in the row as well.
	[[nodiscard]] auto refused_worktree() -> application::author_worktree_projection
	{
		auto pullRequest             = core::pull_request_checkout{ };
		pullRequest.Repository.Host  = "ghe.a-rather-long-enterprise-host-name.example.test";
		pullRequest.Repository.Owner = "an-organization-with-a-long-name";
		pullRequest.Repository.Name  = "engine-with-a-long-repository-name";
		pullRequest.HeadRepository   = pullRequest.Repository;
		pullRequest.Number           = 12'345U;
		pullRequest.HeadRef          = "agent/a-rather-long-branch-name/that-a-remote-agent-made-for-search-ranking";
		pullRequest.BaseRef          = "main";
		pullRequest.Head             = core::parse_git_commit_oid(std::string(40U, 'a'));
		auto outcome                 = application::author_worktree_outcome{ };
		outcome.Refusal              = core::worktree_refusal::fetch_failed;
		outcome.Location             = "/Users/someone/Documents/GitHub/a-rather-long-directory-name/engine-with-a-long-repository-name-pr-12345";
		outcome.Message              = "fatal: unable to access 'https://ghe.a-rather-long-enterprise-host-name.example.test/an-organization-with-a-long-name/engine-with-a-long-repository-name.git/': "
									   "The requested URL returned error: 403\nremote: 0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
		outcome.Update               = core::plan_worktree_update(pullRequest, outcome.Location, pullRequest.HeadRef,
																  core::worktree_verdict{ .Refusal = core::worktree_refusal::head_missing, .HeadRemote = "origin", .BaseRemote = "origin" });
		auto shown                   = application::author_worktree_projection{ };
		shown.PullRequest            = std::move(pullRequest);
		shown.GitAvailable           = true;
		shown.Offer                  = core::decide_worktree_offer({ .PullRequest = true, .GitAvailable = true, .Updatable = outcome.Update.has_value() });
		shown.Outcome                = std::move(outcome);
		return shown;
	}

	/// \brief Gestures that go somewhere, so the worktree buttons are drawn.
	[[nodiscard]] auto worktree_gestures() -> qt::author_worktree_dispatch
	{
		return {
			.ChooseExisting = [](const std::string&) { },
			.Plan           = [](const std::string&, const std::string&) { },
			.SetUp          = [] { },
			.Stop           = [] { },
			.Dismiss        = [] { },
			.Open           = [](const core::local_draft_id&) { },
			.Update         = [] { },
		};
	}

	/// [[BPR-2629]]. The publish steps in every state that has words or
	/// controls of its own, with names as long as a real branch's.
	void test_the_publish_steps_fit(qt::workbench_window& aWindow, const QWidget& aDrawer, const application::local_changes_projection& aDeclined, const std::string& aAt, const QString& aName)
	{
		auto* const workflow = aWindow.local_draft()->workflow();
		workflow->set_publication_dispatch({ .Check = [] { }, .Refresh = [] { }, .Create = [](const std::string&) { }, .Recover = [] { }, .Associate = [](std::uint64_t) { }, .Copy = [](const std::string&) { } });
		const auto judge = [&](const application::local_draft_workbench_projection& aProjection, const application::local_changes_projection& aChanges, const char* aState, const char* aControl) {
			aWindow.present_local_draft(aProjection);
			aWindow.present_local_changes(aChanges);
			settle();
			const auto* const control = workflow->control(QString::fromLatin1(aControl));
			expect(control != nullptr, std::string{ aState } + " offers " + aControl + aAt + ": " + workflow->text().toStdString());
			expect(control->width() >= control->sizeHint().width(), std::string{ aState } + ": " + aControl + " is not cut" + aAt);
			require_drawer(aDrawer, std::string{ "Author's publish steps, " } + aState + aAt);
			save(aWindow, QStringLiteral("author-publish-steps-%1-%2").arg(QString::fromLatin1(aState), aName));
		};
		auto pushable     = aDeclined;
		pushable.Declined = false;
		pushable.Command  = std::nullopt;
		judge(workflow_draft(), pushable, "to-push", "localDraftWorkflowPush");
		auto pushing    = pushable;
		pushing.Running = application::local_changes_operation::pushing;
		judge(workflow_draft(), pushing, "pushing", "localDraftWorkflowStopPush");
		auto stopped    = pushable;
		stopped.Failure = application::local_changes_failure{ .Operation = application::local_changes_operation::pushing,
															  .Message   = "remote: Permission to synthetic-owner/synthetic-repository.git denied to another-account.\nfatal: unable to access" };
		judge(workflow_draft(), stopped, "push-stopped", "localDraftWorkflowPush");
		auto there                = pushable;
		there.Push                = { .State = core::local_push_state::up_to_date };
		there.Hosted.Observed     = true;
		auto behind               = workflow_draft();
		behind.Publishing.Checked = true;
		behind.Publishing.Branch  = core::hosted_branch_state::differs;
		behind.Publishing.Push    = core::named_push{ .Command = "git -C /work/engine push" };
		judge(behind, there, "candidate-behind", "localDraftPublicationRefresh");
		auto ready                        = workflow_draft();
		ready.Publishing.AccountAvailable = true;
		ready.Publishing.Checked          = true;
		ready.Publishing.Branch           = core::hosted_branch_state::matches;
		ready.Publishing.Digest           = "digest";
		if (ready.Draft->Workflow) {
			// The built-in creation, not the workflow's own publisher.
			ready.Draft->Workflow.reset();
		}
		judge(ready, there, "ready", "localDraftPublicationCreate");
		auto refused                               = ready;
		refused.Draft->Publication                 = core::local_draft_publication{ };
		refused.Draft->Publication->Journal.Phase  = core::local_publication_phase::refused;
		refused.Draft->Publication->Journal.Create = core::local_step_state::failed;
		refused.Draft->Publication->Journal.Reason = "GitHub refused it (HTTP 403): Resource not accessible by this account.";
		judge(refused, there, "refused", "tourBannerPreviewAgain");
		auto lost                              = refused;
		lost.Draft->Publication->Journal.Phase = core::local_publication_phase::uncertain;
		judge(lost, there, "answer-lost", "tourBannerCheckStatus");
		auto open                = ready;
		open.Publishing.Refusal  = core::local_publication_refusal::pull_request_exists;
		open.Publishing.Existing = core::local_publication_link{ .Number = 123'456U };
		judge(open, there, "already-open", "localDraftPublicationAssociate");
	}

	/// \brief Each of Author's drawer tabs, then (on a local draft) the
	/// draft's Review and Overview tabs, at the narrowest and a wide width.
	void test_the_author_drawer_fits()
	{
		for (const auto& [mode, name] : themes) {
			auto profile = profile_for(mode);
			for (const auto width : { 280U, 760U }) {
				for (const auto local : { false, true }) {
					qt::workbench_window window;
					open_review(window, profile, width == 280U ? 1'280 : 1'920, width);
					const auto at = std::string{ " " } + name + " at " + std::to_string(width) + (local ? " (local draft)" : " (my pull request)");
					if (local) {
						window.show_local_draft(QStringLiteral("Renderer resize budget"));
						window.present_local_draft(workflow_draft());
					} else {
						window.set_pull_request_author_case(core::author_case::open_pull_request);
						// [[BPR-2460]]. No worktree here: both buttons and a
						// refusal in Git's own words.
						window.set_author_worktree_dispatch(worktree_gestures());
						window.present_author_worktree(refused_worktree());
					}
					settle();
					present_tour(window);
					window.choose_modality(qt::review_modality::author);
					settle();
					auto* const drawer = window.conversations_drawer();
					expect(window.current_modality() == qt::review_modality::author && drawer->isVisible(), "Author shows its drawer" + at);
					if (!local) {
						auto* const workflow = window.local_draft()->workflow();
						auto* const setUp    = workflow->findChild<QPushButton*>(QStringLiteral("authorSetUpWorktree"));
						auto* const choose   = workflow->findChild<QPushButton*>(QStringLiteral("authorChooseWorktree"));
						auto* const reason   = workflow->findChild<QLabel*>(QStringLiteral("authorWorktreeReason"));
						expect(setUp != nullptr && setUp->isVisibleTo(drawer) && choose != nullptr && choose->isVisibleTo(drawer) && reason != nullptr && reason->isVisibleTo(drawer),
							   "the worktree row shows both buttons and the reason" + at);
						expect(setUp->width() >= setUp->sizeHint().width() && choose->width() >= choose->sizeHint().width(), "neither worktree button is cut" + at);
						auto* const update = workflow->findChild<QPushButton*>(QStringLiteral("authorUpdateWorktree"));
						expect(update != nullptr && update->isVisibleTo(drawer) && update->width() >= update->sizeHint().width(), "Fetch and Update shows beside the refusal, whole" + at);
						expect(workflow->row_text("branch").isEmpty() && workflow->row_text("create").isEmpty(), "a pull request read from GitHub shows no publish steps" + at);
						// The left drawer's ask holds the same row at its own width.
						auto* const ask = window.findChild<QWidget*>(QStringLiteral("workbenchAuthorAsk"));
						expect(ask != nullptr, "This update has its ask" + at);
						// Judged where this window shows the left drawer: the
						// host, not this course, opens it for Author.
						if (ask->isVisible()) {
							for (auto* const part : ask->findChildren<QWidget*>()) {
								if (part->isVisibleTo(ask)) {
									expect(part->geometry().left() >= 0 && part->geometry().right() < ask->width(), "the ask's " + part->objectName().toStdString() + " stays inside its drawer" + at);
								}
							}
						}
					}
					auto* const tabs = window.author_tabs();
					// [[BPR-2653]]. Workflow and Agent. Feedback is a row of the
					// Workflow, shown only for a draft associated with a pull
					// request (judged below).
					expect(tabs != nullptr && tabs->isVisible() && tabs->count() == 2 && window.feedback_open_report_button() == nullptr, "Author's two tabs show, with no Feedback row" + at);
					if (local) {
						expect(window.local_draft()->workflow()->external_publisher()->isVisible(), "the publisher choice shows on the local draft" + at);
					}
					for (int index = 0; index < tabs->count(); ++index) {
						if (!tabs->isTabVisible(index)) {
							continue;
						}
						tabs->setCurrentIndex(index);
						settle();
						const auto where = "Author's " + tabs->tabText(index).toStdString() + at;
						require_drawer(*drawer, where);
						save(window, QStringLiteral("author-%1-%2-%3-%4").arg(tabs->tabText(index).toLower(), QString::fromLatin1(name), local ? QStringLiteral("draft") : QStringLiteral("pull")).arg(width));
					}
					if (!local) {
						// A worktree already set up: the one button, Open Worktree.
						auto set       = refused_worktree();
						set.Outcome    = std::nullopt;
						set.Associated = core::local_draft_id{ std::string(32U, '1') };
						set.Offer      = core::decide_worktree_offer({ .PullRequest = true, .Associated = true, .GitAvailable = true });
						window.present_author_worktree(set);
						tabs->setCurrentIndex(0);
						settle();
						auto* const open = window.local_draft()->workflow()->findChild<QPushButton*>(QStringLiteral("authorOpenWorktree"));
						expect(open != nullptr && open->isVisibleTo(drawer), "a worktree set up for the pull request is offered to open" + at);
						require_drawer(*drawer, "Author's Workflow with a worktree set up" + at);
						save(window, QStringLiteral("author-workflow-worktree-set-up-%1-%2").arg(QString::fromLatin1(name)).arg(width));
					}
					if (local) {
						// [[BPR-2508]]. The branch row with Push and, the author
						// having declined BetterPullReview's Git, the push to
						// run by hand opened under Show command.
						auto changes             = application::local_changes_projection{ };
						changes.Active           = true;
						changes.Observed         = true;
						changes.Subject.Worktree = "/work/engine";
						changes.Subject.Branch   = "feature/renderer-resize-budget-with-a-long-branch-name";
						changes.Push.State       = core::local_push_state::missing;
						changes.Push.Offered     = true;
						changes.Declined         = true;
						changes.Command          = core::local_push_command{ .Text = "git push https://github.com/synthetic-owner/synthetic-repository.git "
																					 "feature/renderer-resize-budget-with-a-long-branch-name:refs/heads/feature/renderer-resize-budget-with-a-long-branch-name" };
						window.present_local_changes(changes);
						tabs->setCurrentIndex(0);
						settle();
						auto* const workflow = window.local_draft()->workflow();
						auto* const show     = workflow->findChild<QPushButton*>(QStringLiteral("localDraftWorkflowShowPush"));
						expect(show != nullptr && workflow->findChild<QPushButton*>(QStringLiteral("localDraftWorkflowPush")) != nullptr, "the branch row offers Push and Show command" + at);
						show->click();
						settle();
						expect(workflow->findChild<QLineEdit*>(QStringLiteral("localDraftWorkflowPushCommand")) != nullptr, "Show command shows the push" + at);
						require_drawer(*drawer, "Author's Workflow with the push to run by hand" + at);
						save(window, QStringLiteral("author-workflow-publication-push-%1-%2").arg(QString::fromLatin1(name)).arg(width));
						test_the_publish_steps_fit(window, *drawer, changes, at, QStringLiteral("%1-%2").arg(QString::fromLatin1(name)).arg(width));
						// RFC-BPR-0122 ([[BPR-2105]]). The draft associated with its
						// pull request: Feedback, with the longest words it says,
						// a diverged branch's recovery naming both commits.
						{
							auto associated   = workflow_draft();
							auto draft        = *associated.Draft;
							draft.Association = core::local_draft_association{ .Host    = "github.com",
																			   .Owner   = "synthetic-owner",
																			   .Name    = "synthetic-repository",
																			   .Number  = 4096U,
																			   .HeadRef = draft.Branch };
							associated.Draft  = draft;
							window.present_local_draft(associated);
							auto apart            = changes;
							apart.Status.Head     = oid('d');
							apart.Status.Branch   = draft.Branch;
							apart.Hosted.Observed = true;
							apart.Hosted.Tip      = oid('e');
							apart.Hosted.TipKnown = true;
							apart.Hosted.Ahead    = 2U;
							apart.Hosted.Behind   = 3U;
							apart.Push.State      = core::local_push_state::diverged;
							apart.Push.Offered    = false;
							window.present_local_changes(apart);
							window.choose_modality(qt::review_modality::author);
							settle();
							// [[BPR-2653]] (owner, 2026-12-16: "Both could just be
							// opened from a button in workflow I think"). Feedback is
							// a row of the Workflow: where it stands, the branch's
							// standing while it must be recovered, and Open Feedback
							// Report. The items are a report in a document's tab
							// ([[BPR-2634]]).
							tabs->setCurrentIndex(0);
							settle();
							auto* const workflowArea = window.local_draft()->workflow();
							const auto  feedbackRow  = [workflowArea] { return workflowArea->findChild<QWidget*>(QStringLiteral("localDraftChecklist_feedback")); };
							const auto  feedbackSays = [&feedbackRow]() -> QLabel* {
								auto* const row = feedbackRow();
								return row != nullptr ? row->findChild<QLabel*>(QStringLiteral("localDraftWorkflowState")) : nullptr;
							};
							expect(tabs->count() == 2 && feedbackRow() != nullptr && feedbackRow()->isVisibleTo(drawer) && feedbackSays() != nullptr && feedbackSays()->text() == QStringLiteral("Not read yet"),
								   "an associated draft has Feedback's row in the Workflow, and no Feedback tab" + at);
							{
								auto* const standing = workflowArea->findChild<QLabel*>(QStringLiteral("workbenchFeedbackStanding"));
								expect(window.feedback_head_shown().State == core::feedback_head_state::diverged && !window.author_feedback_page()->isVisible() && standing != nullptr && standing->isVisibleTo(drawer)
										   && !standing->text().isEmpty() && standing->parentWidget() == feedbackRow(),
									   "Feedback's row shows the diverged branch's recovery" + at);
								expect(standing != nullptr && standing->hasHeightForWidth() && standing->height() >= standing->heightForWidth(standing->width()), "the recovery's words are whole" + at);
							}
							expect(window.feedback_open_report_button() != nullptr && window.feedback_open_report_button()->isVisibleTo(drawer)
									   && window.feedback_open_report_button()->text() == QStringLiteral("Open Feedback Report")
									   && window.feedback_open_report_button()->width() >= window.feedback_open_report_button()->sizeHint().width(),
								   "Open Feedback Report is whole" + at);
							require_drawer(*drawer, "Author's Feedback with a recovery task" + at);
							save(window, QStringLiteral("author-feedback-diverged-%1-%2").arg(QString::fromLatin1(name)).arg(width));
							// RFC-BPR-0122 ([[BPR-2106]]). Its items: a conversation
							// placed, one whose lines changed, a review, a failed
							// required check, one waiting on the reviewer.
							{
								const auto path   = std::string{ "src/engine/renderer/a-directory-name-long-enough-to-matter/frame_resize_budget.cpp" };
								auto       source = core::feedback_source{ .Host = "github.com", .Repository = "synthetic-owner/synthetic-repository", .Number = 4096U, .Viewer = "synthetic-author", .Head = std::string(40U, 'e'), .ThreadsRead = true };
								source.Threads    = {
									{ .Id = "T1", .Path = path, .Line = 42U, .OriginalLine = 42U, .Posts = { { .Id = "c1", .Author = "synthetic-reviewer", .Body = "issue: The budget is read before the resize settles, so a frame of the old size can still be drawn at the new one." }, { .Id = "c2", .Author = "synthetic-author", .Body = "Good catch. Is reading it after `settle()` enough?" }, { .Id = "c3", .Author = "synthetic-reviewer", .Body = "Yes, after `settle()` it holds." } } },
									{ .Id = "T2", .Path = path, .Line = 77U, .OriginalLine = 77U, .Outdated = true, .Posts = { { .Id = "c4", .Author = "second-synthetic-reviewer", .Body = "nit: This name says *budget* but holds a deadline." } } },
									{ .Id = "T3", .Path = path, .Line = 12U, .OriginalLine = 12U, .Posts = { { .Id = "c5", .Author = "synthetic-reviewer", .Body = "question: Why a copy here?" }, { .Id = "c6", .Author = "synthetic-author", .Body = "The caller keeps changing it." } } },
									{ .Id = "T4", .Path = path, .Line = 5U, .OriginalLine = 5U, .Resolved = true, .Posts = { { .Id = "c7", .Author = "synthetic-reviewer", .Body = "Done." } } },
								};
								source.Reviews            = { { .Id = "R1", .Author = "synthetic-reviewer", .Body = "Close. The resize path needs one more look before this goes in.", .Kind = core::feedback_review_kind::changes_requested } };
								source.Checks             = { { .Name = "build (windows-latest)", .Run = "check:9", .Commit = std::string(40U, 'e'), .Required = true, .Failed = true } };
								auto placed               = associated;
								placed.FeedbackPlacements = {
									{ .Item = "thread:T1", .State = core::feedback_place_state::placed, .Candidate = draft.Candidates.back().Ordinal, .First = 44U, .Last = 44U, .ReviewerFirst = 42U, .ReviewerLast = 42U },
									{ .Item = "thread:T2", .State = core::feedback_place_state::lines_changed, .Candidate = draft.Candidates.back().Ordinal, .ReviewerFirst = 77U, .ReviewerLast = 77U, .ReviewerLines = "\tconst auto budget = frame_deadline(aClock, aFrames);\n" },
								};
								window.set_feedback_source(source);
								window.present_local_draft(placed);
								settle();
								const auto& shown = window.feedback_shown();
								expect(shown.Items.size() == 4U && shown.Awaiting.size() == 1U && shown.Resolved == 1U && shown.Items[0].NewReply,
									   "Feedback lists the items, one waiting on the reviewer, one resolved, a new reply marked" + at);
								expect(feedbackSays() != nullptr && feedbackSays()->isVisibleTo(drawer) && feedbackSays()->text() == QStringLiteral("The feedback, 4 to answer")
										   && feedbackSays()->toolTip().startsWith(QStringLiteral("4 to answer, 1 waiting on the reviewer, 1 resolved.")),
									   "Feedback's row says the stage and what is to answer, and its tooltip the read's counts: " + (feedbackSays() != nullptr ? feedbackSays()->text().toStdString() : std::string{ "no row" }) + at);
								require_drawer(*drawer, "Author's Feedback row with its counts" + at);
								save(window, QStringLiteral("author-feedback-summary-%1-%2").arg(QString::fromLatin1(name)).arg(width));
								// [[BPR-2634]]. The report opens as a document's tab, where
								// the comparison stood, and the drawer holds its chats.
								tests::stand_in_for_document_tabs(window);
								window.feedback_open_report_button()->click();
								settle();
								auto* const page = window.author_feedback_page();
								{
									const auto& strip  = window.document_tabs()->tabs();
									const auto  active = std::ranges::find(strip, true, &qt::document_tab_presentation::Active);
									expect(window.feedback_report_shown() && page->isVisibleTo(window.document_column()) && !window.comparison_surface()->isVisible(),
										   "Feedback's report stands where the comparison stood" + at);
									expect(active != strip.end() && active->Report && active->Name == QStringLiteral("Feedback on #4096"), "its tab is named for the pull request" + at);
									expect(window.report_chats() != nullptr && window.report_chats()->isVisibleTo(drawer)
											   && window.report_chats()->heading()->text() == QStringLiteral("Chats about this feedback") && !workflowArea->isVisibleTo(drawer),
										   "beside the report the drawer holds its chats" + at);
									expect(qt::text_zoom_root_of(*page) == page, "the report is a reading surface: Text zoom scales it" + at);
									const auto* const content = page->findChild<QWidget*>(QStringLiteral("workbenchFeedbackContent"));
									expect(content != nullptr && content->width() <= page->width() && content->width() > 0, "the items keep the report's measure inside the page" + at);
								}
								const auto cards = page->findChildren<QFrame*>(QStringLiteral("workbenchFeedbackItem"));
								// [[BPR-2607]]. The disposition is a pill that opens its choices.
								const auto choices = page->findChildren<QToolButton*>(QStringLiteral("workbenchFeedbackDisposition"));
								expect(cards.size() == 4 && choices.size() == 4 && choices.back()->menu()->actions().size() == 3 && choices.front()->menu()->actions().size() == 5,
									   "each item has a disposition: four for a conversation, Fix and Not from this change for a check" + at);
								expect(page->findChild<QAbstractButton*>(QStringLiteral("workbenchFeedbackShow")) != nullptr
										   && page->findChild<QLabel*>(QStringLiteral("workbenchFeedbackReviewerLines")) != nullptr,
									   "a placed item's place opens its lines; a changed one shows the reviewer's" + at);
								// The page keeps RFC-BPR-0085's principles: no column of
								// buttons, no style sheet, no line saying there is none.
								const auto principles = qt::drawer_principles{ };
								expect(page->findChild<QLabel*>(QStringLiteral("workbenchFeedbackCounts"))->text() == QStringLiteral("4 to answer, 1 waiting on the reviewer, 1 resolved."),
									   "the counts are one line" + at);
								// [[BPR-2643]]. What is left to decide is counted beside
								// the counts, with the way to the next of them: "I wish I
								// could jump to next not decided."
								{
									const auto  undecided = core::undecided_feedback_items(window.feedback_shown());
									auto* const count     = window.feedback_undecided_label();
									auto* const next      = window.feedback_next_undecided_button();
									expect(!undecided.empty() && count != nullptr && count->isVisibleTo(page) && count->text() == QStringLiteral("%1 undecided").arg(undecided.size()),
										   "the head counts the undecided items" + at);
									expect(next != nullptr && next->isVisibleTo(page) && next->text() == QStringLiteral("Next undecided") && next->width() >= next->sizeHint().width()
											   && next->parentWidget() == count->parentWidget() && next->geometry().left() >= count->geometry().right(),
										   "Next undecided stands whole beside the count" + at);
									next->click();
									settle();
									expect(window.feedback_undecided_at() == undecided.front(), "Next undecided goes to the first undecided item" + at);
								}
								require_whole(*page, "Feedback's report with its items" + at, &principles);
								require_drawer(*drawer, "the chats beside Feedback's report" + at);
								save(window, QStringLiteral("author-feedback-items-%1-%2").arg(QString::fromLatin1(name)).arg(width));
								// [[BPR-2643]]. Find on the page ("I wish cmd+f find worked
								// on this page"): the pane's bar, whole inside the page at
								// every width, with a match marked.
								{
									auto* const find = window.findChild<QAction*>(QStringLiteral("sourceFindAction"));
									auto* const bar  = window.feedback_find_bar();
									find->trigger();
									settle();
									expect(window.feedback_find_shown() && bar != nullptr && bar->isVisibleTo(page), "Find opens the report's bar" + at);
									bar->query_editor()->setPlainText(QStringLiteral("to answer"));
									bar->flush();
									settle();
									const auto place = QRect{ bar->mapTo(page, QPoint{ 0, 0 }), bar->size() };
									expect(window.feedback_find_matches() >= 1U && window.feedback_find_text() == QStringLiteral("to answer") && page->rect().contains(place),
										   "Find finds the page's words and its bar stands inside the page (" + std::to_string(place.left()) + ".." + std::to_string(place.right()) + " of "
											   + std::to_string(page->width()) + ")" + at);
									require_whole(*page, "Feedback's report with Find open" + at, &principles);
									save(window, QStringLiteral("author-feedback-find-%1-%2").arg(QString::fromLatin1(name)).arg(width));
									bar->Dispatch(qt::source_find_gesture::close);
									settle();
									expect(!window.feedback_find_shown() && !bar->isVisible(), "the bar's Close closes Find" + at);
								}
								// RFC-BPR-0123 ([[BPR-2108]]). Evaluated: a Fix with its plan,
								// Needs your answer, Not from this change, one item not
								// evaluated, and Accept all for the undecided.
								{
									auto evaluated           = placed;
									auto withProposals       = draft;
									withProposals.Evaluation = core::feedback_evaluation{
										.Candidate = draft.Candidates.back().Ordinal,
										.Agent     = "synthetic-agent",
										.AgentName = "Synthetic agent with a long display name",
										.Asked     = { { .Item = "check:build (windows-latest)", .Seen = "check:9" }, { .Item = "review:R1", .Seen = "R1" }, { .Item = "thread:T1", .Seen = "c3" }, { .Item = "thread:T2", .Seen = "c4" } },
										.Proposals = { { .Item = "check:build (windows-latest)", .Verdict = core::feedback_verdict::not_from_this_change, .Reason = "The same job fails on the target branch's last three runs, before this change." },
													   { .Item = "thread:T1", .Verdict = core::feedback_verdict::fix, .Reason = "The budget is read before settle() at " + path + ":44, so the first frame after a resize can use the old size.", .Plan = "Read frame_budget() after settle() in resize_frame() (" + path + ":44-46), and add a resize test that draws one frame." },
													   { .Item = "thread:T2", .Verdict = core::feedback_verdict::needs_your_answer, .Reason = "Renaming it is a choice about the public name; only you can say whether callers outside this change use it." } },
										.At        = 1
									};
									evaluated.Draft = withProposals;
									// [[BPR-2607]]. Offered Evaluate feedback: each card has its
									// Select box, and the long path the reason cites is a link.
									// [[BPR-2634]]. And the asks: each a core plan with the
									// brief for its items, handed to the dispatch.
									struct asked_suggestion
									{
										core::feedback_suggestion_plan  Plan;
										core::feedback_evaluation_brief Brief;
									};
									auto asks                  = std::vector<asked_suggestion>{ };
									auto offered               = qt::local_draft_dispatch{ };
									offered.FeedbackAgentReady = [] { return true; };
									offered.EvaluateFeedback   = [](core::feedback_evaluation_brief) { };
									offered.SuggestFeedback    = [&asks](core::feedback_suggestion_plan aPlan, core::feedback_evaluation_brief aBrief) { asks.push_back({ std::move(aPlan), std::move(aBrief) }); };
									auto stops                 = 0;
									offered.StopAsking         = [&stops] { ++stops; };
									window.local_draft()->set_dispatch(std::move(offered));
									evaluated.AgentAvailable = true;
									window.present_local_draft(evaluated);
									settle();
									const auto faces = page->findChildren<QAbstractButton*>(QStringLiteral("workbenchFeedbackSelect"));
									expect(faces.size() == 4 && std::ranges::all_of(faces, [](const QAbstractButton* aFace) { return aFace->isCheckable() && aFace->focusPolicy() != Qt::NoFocus; }),
										   "each item's face is its Select" + at);
									const auto linked = page->findChildren<QLabel*>(QStringLiteral("workbenchFeedbackProposalReason"));
									expect(std::ranges::count_if(linked, [](const QLabel* aLabel) { return aLabel->property("bprCodeReferences").toInt() == 1; }) == 1,
										   "the reason's code reference is a link" + at);
									const auto proposals = page->findChildren<QWidget*>(QStringLiteral("workbenchFeedbackProposal"));
									expect(proposals.size() == 3 && page->findChildren<QLabel*>(QStringLiteral("workbenchFeedbackNotEvaluated")).size() == 1,
										   "three proposals and one item not evaluated" + at);
									expect(page->findChildren<QPushButton*>(QStringLiteral("workbenchFeedbackAccept")).size() == 2, "Accept on each proposed disposition, none on Needs your answer" + at);
									expect(window.feedback_accept_all_button()->isVisibleTo(page) && window.feedback_accept_all_button()->text() == QStringLiteral("Accept all (2)"),
										   "Accept all counts the undecided items" + at);
									require_whole(*page, "Feedback's report with the agent's proposals" + at, &principles);
									require_drawer(*drawer, "the chats beside Feedback's report with proposals" + at);
									save(window, QStringLiteral("author-feedback-evaluated-%1-%2").arg(QString::fromLatin1(name)).arg(width));
									// [[BPR-2634]]. Text zoom scales the report as it scales an
									// agent's: larger type in the same measure, nothing cut.
									{
										const auto* const words  = page->findChild<QLabel*>(QStringLiteral("workbenchFeedbackProposalLead"));
										const auto        before = words->fontInfo().pointSizeF();
										const auto        column = page->findChild<QWidget*>(QStringLiteral("workbenchFeedbackContent"))->width();
										expect(qt::set_text_zoom(window, 150U), "the text zoom moves" + at);
										settle();
										expect(words->fontInfo().pointSizeF() > before * 1.3 && page->findChild<QWidget*>(QStringLiteral("workbenchFeedbackContent"))->width() == column,
											   "the report's words grow with Text zoom and its measure stays" + at);
										require_whole(*page, "Feedback's report at 150% text zoom" + at, &principles);
										save(window, QStringLiteral("author-feedback-zoomed-%1-%2").arg(QString::fromLatin1(name)).arg(width));
										expect(qt::set_text_zoom(window, 100U), "the text zoom returns" + at);
										settle();
										expect(qFuzzyCompare(words->fontInfo().pointSizeF(), before), "the report's words return to their size" + at);
									}
									// [[BPR-2639]]. The owner rejected the first look at the
									// asks: an item's is a small glyph beside its disposition,
									// in the card's top right corner, and the report's is
									// Address all in the agent's accent. Each dispatches the
									// core's plan. There is no asking every item again.
									{
										const auto suggests  = page->findChildren<QToolButton*>(QStringLiteral("workbenchFeedbackItemSuggest"));
										const auto suggestOf = [page](const QString& aItem) -> QToolButton* {
											for (auto* const found : page->findChildren<QToolButton*>(QStringLiteral("workbenchFeedbackItemSuggest"))) {
												if (found->property("bprFeedbackItem").toString() == aItem) {
													return found;
												}
											}
											return nullptr;
										};
										auto* const addressAll = window.feedback_address_all_button();
										auto*       review     = suggestOf(QStringLiteral("review:R1"));
										auto* const first      = suggestOf(QStringLiteral("thread:T1"));
										expect(suggests.size() == 4 && review != nullptr && first != nullptr && review->isVisibleTo(page) && review->isEnabled() && qt::agent_run_control(*review)
												   && first->property("bprPhase").toString() == QStringLiteral("suggested") && review->property("bprPhase").toString() == QStringLiteral("not_suggested"),
											   "every item offers its own ask as a glyph, in the agent's accent" + at);
										expect(page->findChildren<QPushButton*>(QStringLiteral("workbenchFeedbackItemAsk")).isEmpty() && page->findChild<QWidget*>(QStringLiteral("workbenchFeedbackAskAll")) == nullptr
												   && page->findChild<QWidget*>(QStringLiteral("workbenchFeedbackAskAllAgain")) == nullptr,
											   "no Ask for a suggestion button, no Ask for all and no Ask again for all" + at);
										// Beside the disposition, at its left, level with it and no
										// taller, the two at the card's top right corner.
										for (auto* const glyph : suggests) {
											auto* const       holder = glyph->parentWidget();
											const auto* const pill   = holder->findChild<QToolButton*>(QStringLiteral("workbenchFeedbackDisposition"));
											const QWidget*    card   = holder;
											while (card != nullptr && card->objectName() != QStringLiteral("workbenchFeedbackItem")) {
												card = card->parentWidget();
											}
											const auto item = glyph->property("bprFeedbackItem").toString().toStdString();
											expect(pill != nullptr && card != nullptr && holder->objectName() == QStringLiteral("workbenchFeedbackItemAnswer"), "the glyph and the disposition share one corner of " + item + at);
											const auto glyphAt = QRect{ glyph->mapTo(card, QPoint{ 0, 0 }), glyph->size() };
											const auto pillAt  = QRect{ pill->mapTo(card, QPoint{ 0, 0 }), pill->size() };
											expect(glyph->isVisibleTo(page) && glyphAt.right() < pillAt.left() && pillAt.left() - glyphAt.right() <= 8 && std::abs(glyphAt.center().y() - pillAt.center().y()) <= 1
													   && glyphAt.height() <= pillAt.height() + 1 && glyphAt.width() == glyphAt.height() && glyphAt.width() <= 26,
												   "the glyph sits beside the disposition of " + item + ", level with it and small (" + std::to_string(glyphAt.width()) + " by " + std::to_string(glyphAt.height())
													   + ", " + std::to_string(pillAt.left() - glyphAt.right()) + " from the pill)" + at);
											// Within the card's own padding of its top and right edges.
											expect(card->width() - pillAt.right() <= 24 && glyphAt.top() <= 20 && pillAt.top() <= 20,
												   "the two stand at the top right corner of " + item + " (" + std::to_string(card->width() - pillAt.right()) + " from the right, " + std::to_string(glyphAt.top()) + " from the top)" + at);
											expect(glyph->text().isEmpty() && !glyph->accessibleName().isEmpty() && !glyph->toolTip().isEmpty() && !glyph->accessibleDescription().isEmpty(),
												   "the glyph has no words of its own, and a name, a tooltip and a description for " + item + at);
										}
										expect(first->accessibleName() == QStringLiteral("Suggest an answer again for @synthetic-reviewer on %1:42").arg(QString::fromStdString(path))
												   && first->toolTip() == QStringLiteral("Suggest an answer again with the agent.") && review->accessibleName() == QStringLiteral("Suggest an answer again for @synthetic-reviewer's review"),
											   "the glyph is named for what it does and for its item (" + first->accessibleName().toStdString() + ")" + at);
										// A sibling of Enhance's glyph, and not it.
										{
											const auto drawn   = first->icon().pixmap(QSize{ 32, 32 }).toImage().convertToFormat(QImage::Format_ARGB32);
											const auto enhance = qt::enhance_icon(first->palette()).pixmap(QSize{ 32, 32 }).toImage().convertToFormat(QImage::Format_ARGB32);
											const auto agent   = qt::drawer_icon(qt::drawer_glyph::agent, first->palette()).pixmap(QSize{ 32, 32 }).toImage().convertToFormat(QImage::Format_ARGB32);
											auto       inked   = 0;
											for (auto y = 0; y < drawn.height(); ++y) {
												for (auto x = 0; x < drawn.width(); ++x) {
													inked += drawn.pixelColor(x, y).alpha() > 128 ? 1 : 0;
												}
											}
											expect(!drawn.isNull() && inked > 40 && drawn.size() == enhance.size() && drawn != enhance && drawn != agent,
												   "the glyph is drawn, and is neither Enhance's nib nor the Agent tab's sparks" + at);
										}
										// Address all: the accent as its words on a wash of the
										// accent, at the head's right end.
										{
											const auto* const head     = page->findChild<QWidget*>(QStringLiteral("workbenchFeedbackHead"));
											const auto        place    = QRect{ addressAll->mapTo(head, QPoint{ 0, 0 }), addressAll->size() };
											const auto        accent   = qt::agent_accent(page->palette());
											const auto        ground   = page->palette().color(QPalette::Active, QPalette::Window);
											const auto        image    = addressAll->grab().toImage().convertToFormat(QImage::Format_ARGB32);
											const auto        wash     = image.pixelColor(static_cast<int>(4.0 * image.devicePixelRatio()), image.height() / 2);
											const auto        distance = [](const QColor& aOne, const QColor& aOther) { return std::abs(aOne.red() - aOther.red()) + std::abs(aOne.green() - aOther.green()) + std::abs(aOne.blue() - aOther.blue()); };
											auto              worded   = false;
											for (auto y = 0; y < image.height() && !worded; ++y) {
												for (auto x = 0; x < image.width() && !worded; ++x) {
													worded = distance(image.pixelColor(x, y), accent) <= 6;
												}
											}
											expect(addressAll->isVisibleTo(page) && addressAll->isEnabled() && addressAll->text() == QStringLiteral("Address all") && qt::agent_run_control(*addressAll)
													   && addressAll->property("bprItems").toInt() == 1 && addressAll->toolTip().contains(QStringLiteral("the 1 item you have not decided")),
												   "Address all is the report's one ask, about the items with no decision and no suggestion (" + addressAll->text().toStdString() + ")" + at);
											expect(head != nullptr && head->width() - place.right() <= 22 && addressAll->width() >= addressAll->sizeHint().width(), "Address all is whole at the head's right end" + at);
											expect(worded && distance(wash, ground) >= 12 && distance(wash, accent) < distance(ground, accent),
												   "Address all wears the agent's accent: its words in it, on a wash of it (" + wash.name().toStdString() + " on " + ground.name().toStdString() + ")" + at);
											expect(contrast(accent, wash) >= 4.5, "Address all's words read on its wash (" + std::to_string(contrast(accent, wash)) + ")" + at);
										}
										first->click();
										settle();
										expect(asks.size() == 1U && asks.back().Plan.Scope == core::feedback_suggestion_scope::item && asks.back().Plan.Items == std::vector<std::string>{ "thread:T1" }
												   && asks.back().Brief.Asked.size() == 1U && asks.back().Brief.Asked.front().Item == "thread:T1",
											   "the glyph on an item dispatches a plan and a brief for that item alone" + at);
										addressAll->click();
										settle();
										expect(asks.size() == 2U && asks.back().Plan.Scope == core::feedback_suggestion_scope::all && asks.back().Plan.Items == std::vector<std::string>{ "review:R1" }
												   && asks.back().Plan.Skipped.size() == 3U && asks.back().Brief.Asked.size() == 1U,
											   "Address all dispatches one plan that leaves out the items already suggested for" + at);
										// While a request is with the agent the page says so: on
										// Address all, and on each item it covers, whose glyph is
										// then Stop.
										auto running       = evaluated;
										running.Asking     = true;
										running.Suggesting = core::feedback_suggestion_request{ .Id = 7U, .Scope = core::feedback_suggestion_scope::all, .Asked = { { .Item = "review:R1", .Seen = "R1" } } };
										window.present_local_draft(running);
										settle();
										review = suggestOf(QStringLiteral("review:R1"));
										expect(addressAll->isVisibleTo(page) && addressAll->text() == QStringLiteral("Addressing 1 item…") && !addressAll->isEnabled() && addressAll->width() >= addressAll->sizeHint().width(),
											   "a request in force shows on Address all" + at);
										expect(review != nullptr && review->property("bprPhase").toString() == QStringLiteral("asking") && review->isEnabled() && !qt::agent_run_control(*review)
												   && review->accessibleName().startsWith(QStringLiteral("Stop asking about")) && !suggestOf(QStringLiteral("thread:T1"))->isEnabled(),
											   "and on its item, whose glyph is Stop; the other items wait" + at);
										addressAll->click();
										suggestOf(QStringLiteral("thread:T1"))->click();
										settle();
										expect(asks.size() == 2U && stops == 0, "nothing is asked while a request is in force" + at);
										review->click();
										settle();
										expect(stops == 1 && asks.size() == 2U, "the glyph of an item being asked about stops the question" + at);
										require_whole(*page, "Feedback's report while the agent is asked" + at, &principles);
										save(window, QStringLiteral("author-feedback-asking-%1-%2").arg(QString::fromLatin1(name)).arg(width));
										window.present_local_draft(evaluated);
										settle();
										expect(addressAll->text() == QStringLiteral("Address all") && addressAll->isEnabled() && qt::agent_run_control(*suggestOf(QStringLiteral("review:R1"))),
											   "the request over, the asks are offered again" + at);
									}
									// [[BPR-2634]]. Chat on an item is the report's item chat:
									// the item is its subject, it opens in the drawer beside the
									// report, the drawer lists it, and a reply it drafts joins
									// the pull request's unsent replies.
									{
										auto subjects = std::vector<core::follow_up_subject>{ };
										auto replies  = std::vector<std::pair<std::string, std::string>>{ };
										auto replaced = false;
										window.set_feedback_chat_dispatch([&subjects](core::follow_up_subject aSubject) { subjects.push_back(std::move(aSubject)); });
										window.set_feedback_reply_dispatch([&replies, &replaced](std::vector<std::pair<std::string, std::string>> aReplies, const bool aReplace, std::function<void(std::optional<std::size_t>)> aDone) {
											replaced = aReplace;
											replies  = std::move(aReplies);
											aDone(replies.size());
										});
										settle();
										const auto chats = page->findChildren<QPushButton*>(QStringLiteral("workbenchFeedbackItemChat"));
										const auto chat  = std::ranges::find_if(chats, [](const QPushButton* aButton) { return aButton->property("bprFeedbackItem").toString() == QStringLiteral("thread:T1"); });
										expect(chats.size() == 4 && chat != chats.end() && (*chat)->isVisibleTo(page) && (*chat)->text() == QStringLiteral("Chat"), "every item offers Chat" + at);
										(*chat)->click();
										settle();
										const auto key = core::feedback_chat_key("thread:T1");
										expect(subjects.size() == 1U && subjects.front().Key == key && subjects.front().Kind == core::follow_up_subject_kind::thread && subjects.front().Replies
												   && subjects.front().Thread.size() == 3U && subjects.front().Path == path && core::valid(subjects.front())
												   && window.feedback_chat_subject(key) == std::optional{ subjects.front() },
											   "Chat hands the item to the item chat as its subject" + at);
										window.present_item_chats({ core::item_chat_summary{ .Key = key, .Rounds = 1U, .Excerpt = "Is reading it after settle() enough?", .ExcerptAsked = true } });
										settle();
										expect(window.report_chats()->rows().size() == 1U && window.report_chats()->rows().front().Key == key, "the drawer lists the item's chat beside the report" + at);
										expect(window.open_item_side_chat() && window.item_side_chat()->in_drawer(), "the item's chat opens in the drawer beside the report" + at);
										settle();
										require_whole(*page, "Feedback's report with Chat on its items" + at, &principles);
										require_drawer(*drawer, "an item's chat beside Feedback's report" + at);
										save(window, QStringLiteral("author-feedback-chat-%1-%2").arg(QString::fromLatin1(name)).arg(width));
										expect(window.feedback_chat_reply_text(key) == std::optional{ std::string{ } } && window.draft_feedback_chat_reply(key, QStringLiteral("After settle() it holds; fixed."))
												   && replaced && replies == std::vector<std::pair<std::string, std::string>>{ { "T1", "After settle() it holds; fixed." } },
											   "a reply the chat drafts joins the pull request's unsent replies" + at);
										expect(!window.draft_feedback_chat_reply(core::feedback_chat_key("check:build (windows-latest)"), QStringLiteral("words")) && replies.size() == 1U,
											   "a failed check takes no reply" + at);
										window.item_side_chat()->set_column_open(false);
										window.present_item_chats({ });
										window.set_feedback_chat_dispatch({ });
										window.set_feedback_reply_dispatch({ });
										settle();
										expect(page->findChildren<QPushButton*>(QStringLiteral("workbenchFeedbackItemChat")).isEmpty(), "with no chat composed, no item offers one" + at);
									}
									// [[BPR-2607]], RFC-BPR-0123 ([[BPR-2109]]). A fix the run
									// reports for the item decided Fix: its report stands on
									// the card, and the stage is Changes and replies before
									// any reply is drafted.
									auto fixed        = withProposals;
									fixed.Feedback    = { { .Item = "thread:T1", .Disposition = core::feedback_disposition::fix, .Seen = "c3" } };
									fixed.FeedbackFix = core::feedback_fix_record{
										.Run       = 1U,
										.After     = draft.Candidates.back().Ordinal,
										.Agent     = "synthetic-agent",
										.AgentName = "Synthetic agent with a long display name",
										.Items     = { { .Item = "thread:T1", .Outcome = core::feedback_fix_outcome::changed, .Run = 1U, .Files = { path }, .Summary = "Reads the budget after settle(), so the first frame after a resize uses the new size." } },
										.At        = 2
									};
									evaluated.Draft = fixed;
									window.present_local_draft(evaluated);
									settle();
									expect(window.feedback_stage_shown() == core::feedback_stage::changes_and_replies, "a fix reported moves Feedback to Changes and replies" + at);
									expect(page->findChildren<QLabel*>(QStringLiteral("workbenchFeedbackFixReport")).size() == 1, "the fixed item says what the run reports" + at);
									require_whole(*page, "Feedback's report with a fix reported" + at, &principles);
									require_drawer(*drawer, "the chats beside Feedback's report with a fix reported" + at);
									save(window, QStringLiteral("author-feedback-fixed-%1-%2").arg(QString::fromLatin1(name)).arg(width));
									// [[BPR-2663]] (owner, 2026-12-17: "This should start a
									// session in the chats drawer so I can follow the
									// transcript"). A fix run is a session of the drawer's chats:
									// it opens there while it goes, with the agent's live work
									// and Stop; ended, its turn holds the account; closed, it is
									// the list's first row.
									{
										auto* const session  = window.change_session_chat();
										const auto  question = std::string{ "Fix the review feedback accepted on this pull request: 1 item." };
										auto        going    = application::local_change_projection{ };
										going.Active         = true;
										going.Stage          = application::local_change_stage::running;
										going.Kind           = core::change_run_kind::fix_feedback;
										going.Question       = question;
										going.AgentName      = "Synthetic agent with a long display name";
										going.Subject.Draft  = fixed.Id.Value;
										going.Activity       = core::agent_turn_activity{
											.Doing       = core::agent_doing::running,
											.Subject     = "ctest --preset dev --output-on-failure -R '^qt_renderer_budget_after_settle_at_every_scale$'",
											.Helpers     = { { .Id = "h1", .Description = "Look for every caller of the frame budget in the renderer", .Last = "Reading src/renderer/frame_budget_with_a_long_name.cpp" } },
											.FilesRead   = 14U,
											.Commands    = 2U,
											.CommandsRun = { "cmake --build --preset dev --target test_better_pull_review_renderer_budget_with_a_long_target_name" },
										};
										expect(session != nullptr && !session->open() && window.report_chats()->page() != core::report_chats_page::chat, "no session shows before a fix run" + at);
										window.present_feedback_fix(going, true, { });
										settle();
										expect(session->open() && session->isVisibleTo(drawer) && session->running() && window.report_chats()->page() == core::report_chats_page::chat,
											   "a fix run that starts opens its session in the drawer" + at);
										expect(session->questions() == QStringList{ QString::fromStdString(question) } && session->stop_button()->isVisibleTo(session)
												   && session->header()->isVisibleTo(session) && !session->invitation()->isVisibleTo(session),
											   "the running turn says what was asked, with Stop under it" + at);
										require_whole(*page, "Feedback's report while a fix run goes" + at, &principles);
										require_drawer(*drawer, "the Changes session while a fix run goes" + at);
										save(window, QStringLiteral("author-feedback-session-running-%1-%2").arg(QString::fromLatin1(name)).arg(width));
										// The host reads what changed: the turn still runs.
										going.Stage = application::local_change_stage::observing;
										window.present_feedback_fix(going, true, { });
										settle();
										expect(session->step_label()->isVisibleTo(session) && session->running(), "reading what changed is said beside Stop" + at);
										require_drawer(*drawer, "the Changes session while what changed is read" + at);
										// Ended, and the draft keeps the run as the session's turn.
										const auto account = std::string{ "Reads the budget after `settle()`, so the first frame after a resize uses the new size.\n\n- `src/renderer/frame_budget_with_a_long_name.cpp`: the read moved\n- `tests/renderer/frame_budget_tests.cpp`: a resize case" };
										auto       asked   = core::append_turn(fixed, fixed.Version, core::local_changes_thread, "synthetic-agent", "Synthetic agent with a long display name", core::local_turn{ .Author = true, .Text = question }, 3);
										expect(asked.has_value(), "the draft keeps the run's question" + at);
										auto answered = core::append_turn(asked->first, asked->first.Version, core::local_changes_thread, "synthetic-agent", "Synthetic agent with a long display name",
																		  core::local_turn{ .Author = false, .Text = account, .CostMicros = 412000U }, 3);
										expect(answered.has_value(), "and its account" + at);
										auto ended  = going;
										ended.Stage = application::local_change_stage::idle;
										ended.Kind.reset();
										ended.Activity.reset();
										ended.Ended  = core::change_run_kind::fix_feedback;
										ended.Answer = account;
										window.present_feedback_fix(ended, true, { });
										settle();
										// [[BPR-2664]]. Under the account, what was found after the run.
										expect(session->questions().size() == 1 && session->answers().size() == 1 && session->answers().front().startsWith(QString::fromStdString(account))
												   && session->answers().front().contains(QStringLiteral("What BetterPullReview found after the run")) && !session->running() && !session->stop_button()->isVisibleTo(session),
											   "the ended run's account is its turn, with what was found after it" + at);
										evaluated.Draft = answered->first;
										window.present_local_draft(evaluated);
										settle();
										expect(session->open() && session->questions().size() == 1 && session->answers().size() == 1 && session->live_turn() == "changes-turn-1",
											   "the run the draft keeps is the same one turn" + at);
										require_whole(*page, "Feedback's report after a fix run" + at, &principles);
										require_drawer(*drawer, "the Changes session after a fix run" + at);
										save(window, QStringLiteral("author-feedback-session-ended-%1-%2").arg(QString::fromLatin1(name)).arg(width));
										// Close comes back to the list, whose first row is the session.
										session->close_button()->click();
										settle();
										const auto& listed = window.report_chats()->rows();
										expect(!session->open() && window.report_chats()->page() == core::report_chats_page::list && listed.size() == 1U && listed.front().Key == core::change_session_chat_key
												   && listed.front().Kind == core::report_chat_kind::changes && listed.front().Rounds == 1U && listed.front().Activity == core::item_chat_activity::read,
											   "closed, the session is a row of the report's chats, read" + at);
										expect(window.report_chats()->row_button(0U) != nullptr && window.report_chats()->row_button(0U)->accessibleName() == QStringLiteral("Session: Changes to this worktree"),
											   "the row is named as a session" + at);
										require_drawer(*drawer, "the Changes session's row among the report's chats" + at);
										save(window, QStringLiteral("author-feedback-session-row-%1-%2").arg(QString::fromLatin1(name)).arg(width));
										// A further run while the list shows: the row says so, and the session comes in front.
										going.Stage = application::local_change_stage::recording;
										going.Activity.reset();
										window.present_feedback_fix(going, true, { });
										settle();
										expect(session->open() && session->isVisibleTo(drawer) && session->step_label()->isVisibleTo(session) && session->questions().size() == 1,
											   "the next run opens the session again while the worktree is recorded" + at);
										require_drawer(*drawer, "the Changes session while the worktree is recorded" + at);
										window.present_feedback_fix(ended, true, { });
										settle();
										session->close_button()->click();
										settle();
										window.report_chats()->row_button(0U)->click();
										settle();
										expect(session->open() && window.report_chats()->page() == core::report_chats_page::chat, "the row opens the session again" + at);
										session->close_button()->click();
										evaluated.Draft = fixed;
										window.present_local_draft(evaluated);
										window.present_feedback_fix({ }, true, { });
										settle();
										expect(!session->open() && window.report_chats()->rows().empty(), "a draft that kept no run lists no session" + at);
									}
									// [[BPR-2664]] (owner, 2026-12-17: "just a black hole of
									// visibility"). The pull request moved ahead: This update
									// says the branch's standing and offers Fetch and Update
									// under it, and its longest refusal still fits.
									{
										auto behind              = apart;
										behind.Hosted.Ahead      = 0U;
										behind.Hosted.Behind     = 3U;
										behind.Push.State        = core::local_push_state::behind;
										auto read                = refused_worktree();
										read.PullRequest->Number = 4096U;
										read.Outcome->Location   = draft.Worktree.Location;
										read.Offer               = { };
										window.set_author_worktree_dispatch({ .UpdateExisting = [](const std::string&) { } });
										window.present_author_worktree(read);
										window.present_local_changes(behind);
										settle();
										auto* const panel = window.local_draft()->local_changes();
										expect(window.feedback_recovery_shown().Step == core::feedback_recovery_step::fetch_and_update && window.feedback_recovery_shown().BlocksRun,
											   "a branch behind its pull request is to be fetched and updated before a run" + at);
										expect(panel->update_button()->text() == QStringLiteral("Fetch and Update") && !panel->banner()->text().contains(QStringLiteral("Push refused"))
												   && panel->banner()->text().contains(QStringLiteral("has commits this branch does not")),
											   "This update says the standing, not a refused push" + at);
										for (int index = 0; index < tabs->count(); ++index) {
											if (!tabs->isTabVisible(index)) {
												continue;
											}
											tabs->setCurrentIndex(index);
											settle();
											require_drawer(*drawer, "Author's " + tabs->tabText(index).toStdString() + " with a branch behind its pull request" + at);
											if (panel->isVisibleTo(drawer)) {
												expect(panel->update_button()->isVisibleTo(panel), "Fetch and Update shows under the standing line" + at);
												require_whole(*panel->update_button(), "This update's Fetch and Update" + at);
												save(window, QStringLiteral("author-update-behind-%1-%2").arg(QString::fromLatin1(name)).arg(width));
											}
										}
										expect(window.feedback_update_outcome()->text().contains(QStringLiteral("403")), "the report's head says the last refusal in Git's words" + at);
										window.set_author_worktree_dispatch({ });
										window.present_author_worktree({ });
										window.present_local_changes(apart);
										tabs->setCurrentIndex(0);
										settle();
									}
									// [[BPR-2639]]. The owner: "why does this feedback document
									// table follow me out of author into discuss and review? I
									// can't even figure out how to close it." The report's tab
									// is Author's, and it closes by its own cross, by Close
									// report and by Close Tab.
									{
										auto* const strip    = window.document_tabs();
										const auto  reported = [strip]() -> std::optional<core::document_tab_id> {
											const auto found = std::ranges::find(strip->tabs(), true, &qt::document_tab_presentation::Report);
											return found == strip->tabs().end() ? std::nullopt : std::optional{ found->Id };
										};
										const auto reportStands = [&window, page] { return window.feedback_report_shown() && page->isVisibleTo(window.document_column()) && !window.comparison_surface()->isVisible(); };
										const auto gone         = [&window, page, strip] {
											return !window.feedback_report_shown() && !page->isVisible() && window.comparison_surface()->isVisibleTo(window.document_column()) && strip->tabs().empty();
										};
										expect(reportStands() && reported().has_value(), "the report is open in Author" + at);
										// The cross: on the tab at rest, whole, at the tab's end,
										// and named for the tab it closes.
										{
											auto* const cross = strip->close_button_of(*reported());
											const auto  index = strip->index_of(*reported());
											expect(cross != nullptr && index.has_value() && cross->isVisibleTo(strip) && !cross->underMouse(), "the report's tab has a close control at rest" + at);
											const auto tab   = strip->tab_bar()->tabRect(*index);
											const auto place = QRect{ cross->mapTo(strip->tab_bar(), QPoint{ 0, 0 }), cross->size() };
											expect(tab.contains(place) && place.width() >= 16 && place.height() >= 16, "the close control is whole inside its tab" + at);
											expect(cross->accessibleName() == QStringLiteral("Close Feedback on #4096") && cross->toolTip() == QStringLiteral("Close report"), "the close control is named for its tab" + at);
											// Drawn, in ink that reads on the tab.
											const auto image  = cross->grab().toImage().convertToFormat(QImage::Format_ARGB32);
											const auto ground = image.pixelColor(1, 1);
											auto       best   = 1.0;
											for (auto y = 0; y < image.height(); ++y) {
												for (auto x = 0; x < image.width(); ++x) {
													best = std::max(best, contrast(image.pixelColor(x, y), ground));
												}
											}
											expect(best >= 3.0, "the close control's cross reads on its tab at rest (" + std::to_string(best) + ")" + at);
										}
										// Out of Author, the tab and the page are gone; back in
										// Author, the report is back. A local draft's Discuss is
										// its Review.
										for (const auto away : { qt::review_modality::discuss, qt::review_modality::review, qt::review_modality::overview }) {
											const auto left = " (mode " + std::to_string(static_cast<int>(away)) + ")";
											window.choose_modality(away);
											settle();
											expect(window.current_modality() != qt::review_modality::author, "the window left Author" + left + at);
											expect(gone(), "out of Author the report's tab and page are gone" + left + at);
											expect(away == qt::review_modality::overview || window.report_chats() == nullptr || !window.report_chats()->isVisibleTo(drawer), "and the drawer no longer holds its chats" + left + at);
											window.choose_modality(qt::review_modality::author);
											settle();
											expect(reportStands() && reported().has_value() && strip->close_button_of(*reported()) != nullptr, "back in Author the report is open again" + left + at);
										}
										// The cross closes it, and a report the author closed
										// stays closed across the modes.
										strip->close_button_of(*reported())->click();
										settle();
										expect(gone() && window.current_modality() == qt::review_modality::author, "the tab's close control closes the report" + at);
										window.choose_modality(qt::review_modality::review);
										settle();
										window.choose_modality(qt::review_modality::author);
										settle();
										expect(gone(), "a report the author closed stays closed on returning to Author" + at);
										// Open Feedback Report opens it again; Close report closes it.
										tabs->setCurrentIndex(0);
										settle();
										expect(window.feedback_open_report_button() != nullptr && window.feedback_open_report_button()->isVisibleTo(drawer), "with the report closed the Workflow's row offers it again" + at);
										window.feedback_open_report_button()->click();
										settle();
										expect(reportStands() && reported().has_value(), "Open Feedback Report opens it again" + at);
										auto* const closeReport = window.feedback_close_report_button();
										expect(closeReport != nullptr && closeReport->isVisibleTo(page) && closeReport->text() == QStringLiteral("Close report") && closeReport->width() >= closeReport->sizeHint().width(),
											   "the report's head has Close report, whole" + at);
										closeReport->click();
										settle();
										expect(gone(), "Close report closes the report" + at);
										// And the keyboard's Close Tab.
										window.open_feedback_report();
										settle();
										auto* const closeTab = window.findChild<QAction*>(QStringLiteral("closeDocumentTabAction"));
										expect(reportStands() && closeTab != nullptr && closeTab->isEnabled(), "Close Tab is offered on the report" + at);
										closeTab->trigger();
										settle();
										expect(gone(), "Close Tab closes the report" + at);
										// Asked for from another left, it opens in Author.
										window.choose_modality(qt::review_modality::review);
										settle();
										window.open_feedback_report();
										settle();
										expect(window.current_modality() == qt::review_modality::author && reportStands(), "opening the report from Review enters Author" + at);
										require_whole(*page, "Feedback's report opened again" + at, &principles);
									}
									window.local_draft()->set_dispatch({ });
								}
								window.set_feedback_source(std::nullopt);
							}
							tabs->setCurrentIndex(0);
							window.present_local_draft(workflow_draft());
							window.present_local_changes(changes);
							settle();
							expect(tabs->count() == 2 && window.feedback_open_report_button() == nullptr
									   && window.local_draft()->workflow()->findChild<QWidget*>(QStringLiteral("localDraftChecklist_feedback")) == nullptr,
								   "a draft not on GitHub has no Feedback row" + at);
							// [[BPR-2634]]. Nor a report: its tab closed with it.
							expect(!window.feedback_report_shown() && !window.author_feedback_page()->isVisible() && window.comparison_surface()->isVisible()
									   && window.document_tabs()->tabs().empty(),
								   "a draft not on GitHub has no Feedback report" + at);
							window.set_document_tab_dispatch({ });
						}
						// The local draft in Review: Comments (its notes), Tour and Agent.
						window.choose_modality(qt::review_modality::review);
						settle();
						for (int index = 0; index < window.tray_tabs()->count(); ++index) {
							if (!window.tray_tabs()->isTabVisible(index)) {
								continue;
							}
							window.tray_tabs()->setCurrentIndex(index);
							settle();
							require_drawer(*drawer, "the local draft's Review " + window.tray_tabs()->tabText(index).toStdString() + at);
						}
						// And on Overview: no Status until its pull request exists.
						window.choose_modality(qt::review_modality::overview);
						settle();
						auto* const overview = window.overview_page()->status_drawer();
						overview->adopt({ .Width = std::min(width, application::maximum_status_drawer_width), .State = core::workbench_drawer_state::expanded });
						settle();
						for (const auto tab : { qt::overview_drawer_tab::comments, qt::overview_drawer_tab::tour, qt::overview_drawer_tab::agent }) {
							overview->show_tab(tab);
							settle();
							if (overview->isVisible() && overview->current_tab() == tab) {
								require_still(*overview, "the local draft's Overview tab " + std::to_string(static_cast<int>(tab)) + at);
							}
						}
					}
					window.hide();
				}
			}
		}
	}

	/// \brief [[BPR-2506]]. A wrapped sentence that opens a drawer tab is as
	/// tall as its words at the drawer's width, sits below the tab bar and
	/// ends above what follows it. The owner's Author Tour tab with no tour
	/// cut the invitation's first and last lines in half: its label had two
	/// lines' height for three.
	void require_sentence_whole(const QWidget& aTabs, const QLabel* aSentence, const QWidget* aBelow, const std::string& aWhere)
	{
		if (aSentence == nullptr || !aSentence->isVisible()) {
			failures.push_back(aWhere + ": the sentence is not shown");
			return;
		}
		const auto* const window = aSentence->window();
		const auto        top    = aSentence->mapTo(window, QPoint{ 0, 0 }).y();
		const auto        under  = aTabs.mapTo(window, QPoint{ 0, aTabs.height() }).y();
		const auto        needs  = aSentence->heightForWidth(aSentence->width());
		if (!aSentence->hasHeightForWidth() || aSentence->height() < needs) {
			failures.push_back(aWhere + ": the sentence is " + std::to_string(aSentence->height()) + " px tall at " + std::to_string(aSentence->width()) + " wide, its words need " + std::to_string(needs)
							   + (aSentence->hasHeightForWidth() ? "" : " (its height does not follow its width)"));
		}
		if (top < under) {
			failures.push_back(aWhere + ": the sentence starts at " + std::to_string(top) + ", under the tab bar ending at " + std::to_string(under));
		}
		if (aBelow != nullptr && aBelow->isVisible()) {
			const auto next = aBelow->mapTo(window, QPoint{ 0, 0 }).y();
			if (top + aSentence->height() > next) {
				failures.push_back(aWhere + ": the sentence ends at " + std::to_string(top + aSentence->height()) + ", over " + describe(*aBelow).toStdString() + " at " + std::to_string(next));
			}
		}
	}

	/// \brief [[BPR-2506]]. Author's Tour tab with no tour yet, and its Agent
	/// tab: each opening sentence whole at the narrowest drawer and wider.
	void test_the_author_opening_sentences_are_whole()
	{
		for (const auto& [mode, name] : themes) {
			auto profile = profile_for(mode);
			for (const auto width : { 280U, 340U, 760U }) {
				qt::workbench_window window;
				open_review(window, profile, width == 760U ? 1'920 : 1'280, width);
				window.set_pull_request_author_case(core::author_case::open_pull_request);
				author_with_tour_tab(window);
				window.tour_editor()->set_dispatch([](core::tour_command) { }, [](qt::tour_editor_action) { });
				{
					application::tour_presentation none;
					none.Draft = std::make_shared<const core::review_tour>(core::review_tour{ .Id = core::tour_draft_id{ 1 } });
					window.tour_editor()->present(none);
				}
				window.choose_modality(qt::review_modality::author);
				settle();
				const auto  at     = std::string{ " " } + name + " at " + std::to_string(width);
				auto* const tabs   = window.author_tabs();
				auto* const drawer = window.conversations_drawer();
				// [[BPR-2653]]. Author's row is Workflow and Agent; the tour is
				// prepared from the Workflow's Review tour row, whose button
				// is whole and names what it prepares.
				expect(tabs != nullptr && tabs->isVisible() && tabs->count() == 2 && tabs->tabText(0) == QStringLiteral("Workflow") && tabs->tabText(1) == QStringLiteral("Agent"), "Author's tabs are Workflow and Agent" + at);
				{
					auto* const prepare = window.local_draft()->workflow()->control(QStringLiteral("authorReviewTour"));
					expect(prepare != nullptr && prepare->isVisibleTo(drawer) && prepare->text() == QStringLiteral("Prepare tour") && prepare->width() >= prepare->sizeHint().width(),
						   "the Workflow's Review tour row offers Prepare tour, whole" + at);
					expect(!window.tour_invitation()->isVisibleTo(drawer) && !window.tour_editor()->isVisibleTo(drawer), "and nothing of the Tour tab stands in Author's drawer" + at);
				}
				require_drawer(*drawer, "Author's Workflow with the Review tour row" + at);
				save(window, QStringLiteral("author-workflow-tour-row-%1-%2").arg(QString::fromLatin1(name)).arg(width));
				// Its siblings: every wrapped sentence the Workflow and Agent
				// tabs show is whole and below the tabs.
				for (int index = 0; index < tabs->count(); ++index) {
					if (!tabs->isTabVisible(index)) {
						continue;
					}
					tabs->setCurrentIndex(index);
					settle();
					const auto where   = "Author's " + tabs->tabText(index).toStdString() + at;
					auto       wrapped = 0;
					for (const auto* const label : drawer->findChildren<QLabel*>()) {
						if (label->isVisible() && label->wordWrap() && !label->text().isEmpty() && label->maximumHeight() == QWIDGETSIZE_MAX) {
							++wrapped;
							require_sentence_whole(*tabs, label, nullptr, where + " " + describe(*label).toStdString());
						}
					}
					expect(wrapped > 0, where + " shows a wrapped sentence to judge");
					require_drawer(*drawer, where);
				}
				window.hide();
			}
		}
	}

	void test_the_sheet_and_pages_fit()
	{
		for (const auto& [mode, name] : themes) {
			auto profile = profile_for(mode);
			for (const auto wide : { false, true }) {
				qt::workbench_window window;
				open_review(window, profile, 1'920, 375U);
				if (!wide) {
					window.resize(window.minimumSizeHint().width(), 900);
					window.resize(std::max(window.minimumWidth(), window.minimumSizeHint().width()), 900);
					settle();
				}
				const auto at = std::string{ " " } + name + (wide ? " in a wide window (" : " in the narrowest window (") + std::to_string(window.width()) + ")";

				// Compose review: the sheet, then its expanded page.
				window.review_submission_editor_view()->present(sheet_review());
				window.compose_review_action()->trigger();
				settle();
				auto* const sheet = window.review_sheet();
				expect(window.review_sheet_open() && sheet->isVisible(), "Finish review opens the sheet" + at);
				expect(sheet->geometry().left() >= 0 && sheet->geometry().right() < sheet->parentWidget()->width(), "the sheet lies inside the window" + at);
				const auto principles = qt::drawer_principles{ };
				require_whole(*sheet, "the Compose review sheet" + at, &principles);
				save(window, QStringLiteral("sheet-%1-%2").arg(QString::fromLatin1(name), wide ? QStringLiteral("wide") : QStringLiteral("narrowest")));
				sheet->expand_button()->click();
				settle();
				auto* const page = window.findChild<QScrollArea*>(QStringLiteral("composeReviewPage"));
				expect(page != nullptr && page->isVisible(), "Expand opens the focused page" + at);
				require_whole(*page, "the Compose review page" + at);
				save(window, QStringLiteral("compose-page-%1-%2").arg(QString::fromLatin1(name), wide ? QStringLiteral("wide") : QStringLiteral("narrowest")));
				window.findChild<QPushButton*>(QStringLiteral("composeReviewPageBack"))->click();
				settle();
				window.close_review_sheet();
				settle();

				// RFC-BPR-0133. The tour's tab: its document in the main pane,
				// between both drawers, with what GitHub will show open.
				window.choose_modality(qt::review_modality::review);
				present_tour(window);
				author_with_tour_tab(window);
				window.open_tour_tab();
				window.tour_editor()->show_stops();
				window.tour_editor()->show_publication(true);
				settle();
				auto* const tourTab = window.tour_document();
				expect(window.tour_tab_shown() && tourTab != nullptr && tourTab->isVisible() && window.findChild<QWidget*>(QStringLiteral("workbenchTourPage")) == nullptr, "the tour is written in its tab, and no tour page remains" + at);
				require_whole(*tourTab, "the tour's tab" + at);
				save(window, QStringLiteral("tour-tab-%1-%2").arg(QString::fromLatin1(name), wide ? QStringLiteral("wide") : QStringLiteral("narrowest")));
				// [[BPR-2639]]. The owner: "Please make sure the tour tab also
				// gets that close button if it doesnt have it". The tour's tab
				// has the strip's close control at rest, as every document tab
				// has; it closes the tab, and Prepare review tour opens it again.
				{
					auto* const strip  = window.document_tabs();
					const auto  toured = [strip]() -> std::optional<core::document_tab_id> {
						const auto found = std::ranges::find(strip->tabs(), true, &qt::document_tab_presentation::Tour);
						return found == strip->tabs().end() ? std::nullopt : std::optional{ found->Id };
					};
					expect(toured().has_value(), "the tour's tab is in the strip" + at);
					auto* const cross = strip->close_button_of(*toured());
					const auto  index = strip->index_of(*toured());
					expect(cross != nullptr && index.has_value() && cross->isVisibleTo(strip) && !cross->underMouse(), "the tour's tab has a close control at rest" + at);
					const auto place = QRect{ cross->mapTo(strip->tab_bar(), QPoint{ 0, 0 }), cross->size() };
					expect(strip->tab_bar()->tabRect(*index).contains(place) && place.width() >= 16 && place.height() >= 16, "the tour tab's close control is whole inside its tab" + at);
					expect(cross->accessibleName().startsWith(QStringLiteral("Close ")) && cross->toolTip() == QStringLiteral("Close tour"), "the tour tab's close control is named" + at);
					cross->click();
					settle();
					expect(!window.tour_tab_shown() && !tourTab->isVisible() && strip->tabs().empty() && window.comparison_surface()->isVisibleTo(window.document_column()),
						   "the tour tab's close control closes the tour's tab" + at);
					// The application offers Prepare review tour while the pull
					// request's tour is presented (`window_tours.cpp`).
					expect(window.prepare_tour_action() != nullptr && window.prepare_tour_action()->isVisible(), "Prepare review tour is the author's" + at);
					window.prepare_tour_action()->setEnabled(true);
					window.prepare_tour_action()->trigger();
					settle();
					expect(window.tour_tab_shown() && tourTab->isVisible() && toured().has_value() && strip->close_button_of(*toured()) != nullptr && window.current_modality() == qt::review_modality::author,
						   "Prepare review tour opens the tour's tab again, with its close control" + at);
				}
				window.publish(application::document_tabs_projection{ });
				settle();
				window.hide();
			}
		}
	}
	/// \brief The Agent tab's card for a session that read an earlier head.
	enum class pinned_card : std::uint8_t {
		/// Offered as the session opens, before a question.
		offered,
		/// A question was refused: the two ways back, each resends it.
		refused,
		/// Work is in the way of the move: the reconcile choices first.
		reconcile,
	};

	/// \brief Where a push button is drawn in \p aCard. A native button's
	/// widget is larger than its face, so two widgets may overlap where their
	/// faces do not.
	[[nodiscard]] auto face_in(const QPushButton& aButton, const QWidget& aCard) -> QRect
	{
		auto face   = aButton.rect();
		auto option = QStyleOptionButton{ };
		option.initFrom(&aButton);
		if (const auto item = aButton.style()->subElementRect(QStyle::SE_PushButtonLayoutItem, &option, &aButton); item.isValid()) {
			face = item;
		}
		return face.translated(aButton.mapTo(&aCard, QPoint{ 0, 0 }));
	}

	/// \brief Every way the card's buttons fail to fit it, and the tab pans.
	[[nodiscard]] auto card_faults(const qt::agent_tab_view& aTab) -> QStringList
	{
		auto              found = QStringList{ };
		const auto* const card  = aTab.banner();
		auto              shown = std::vector<const QPushButton*>{ };
		for (const auto* const button : card->findChildren<QPushButton*>()) {
			if (button->isVisibleTo(card)) {
				shown.push_back(button);
			}
		}
		for (const auto* const button : shown) {
			const auto place = QRect{ button->mapTo(card, QPoint{ 0, 0 }), button->size() };
			if (place.left() < 0 || place.right() >= card->width()) {
				found.push_back(QStringLiteral("%1 spans %2..%3 of the card's %4").arg(describe(*button)).arg(place.left()).arg(place.right() + 1).arg(card->width()));
			}
			// A button that wraps its words needs its longest word and the
			// lines they take at its width; one with shorter words to show,
			// those; any other, its one line.
			const auto wraps = button->hasHeightForWidth();
			const auto needs = wraps ? QSize{ button->minimumSizeHint().width(), button->heightForWidth(button->width()) } : QSize{ button->minimumSizeHint().width(), button->sizeHint().height() };
			if (button->width() < needs.width() || button->height() < needs.height()) {
				found.push_back(QStringLiteral("%1 is %2x%3, its words need %4x%5").arg(describe(*button)).arg(button->width()).arg(button->height()).arg(needs.width()).arg(needs.height()));
			}
		}
		for (std::size_t first = 0U; first < shown.size(); ++first) {
			for (std::size_t second = first + 1U; second < shown.size(); ++second) {
				if (face_in(*shown[first], *card).intersects(face_in(*shown[second], *card))) {
					found.push_back(QStringLiteral("%1 lies over %2").arg(describe(*shown[first]), describe(*shown[second])));
				}
			}
		}
		for (const auto* const scroll : aTab.findChildren<QScrollArea*>()) {
			if (scroll->isVisible() && scroll->widget() != nullptr && scroll->widget()->width() > scroll->viewport()->width()) {
				found.push_back(QStringLiteral("the conversation is %1 wide in a %2 px drawer column").arg(scroll->widget()->width()).arg(scroll->viewport()->width()));
			}
		}
		return found;
	}

	/// \brief Every way the card fails to stand on the question field, in
	/// view wherever the thread is scrolled, with its two choices on one
	/// line. Owner, attended review 2026-11-25: "surely we can find a way to
	/// fit both options on one line at the narrowest drawer. Also it being at
	/// the top of the transcript is weird since we auto scroll to the
	/// bottom."
	[[nodiscard]] auto placement_faults(const qt::agent_tab_view& aTab, const QWidget& aComposer) -> QStringList
	{
		auto              found  = QStringList{ };
		const auto* const card   = aTab.banner();
		auto* const       thread = aTab.findChild<QScrollArea*>(QStringLiteral("agentConversationScroll"));
		expect(thread != nullptr, "the Agent tab's thread is a scroll area");
		const auto in    = [&aTab](const QWidget& aPart) { return QRect{ aPart.mapTo(&aTab, QPoint{ 0, 0 }), aPart.size() }; };
		const auto place = in(*card);
		if (!aTab.banner_docked()) {
			found.push_back(QStringLiteral("the card is not on the question field"));
		}
		for (const auto* parent = card->parentWidget(); parent != nullptr && parent != &aTab; parent = parent->parentWidget()) {
			if (qobject_cast<const QAbstractScrollArea*>(parent) != nullptr) {
				found.push_back(QStringLiteral("the card is inside %1, which scrolls it away").arg(describe(*parent)));
			}
		}
		if (thread->isAncestorOf(card) || in(*thread).bottom() >= place.top()) {
			found.push_back(QStringLiteral("the card (top %1) is not under the thread (bottom %2)").arg(place.top()).arg(in(*thread).bottom()));
		}
		if (const auto field = in(aComposer); place.bottom() >= field.top() || field.top() - place.bottom() > 40) {
			found.push_back(QStringLiteral("the card (bottom %1) does not stand on the question field (top %2)").arg(place.bottom()).arg(field.top()));
		}
		// In view, whole, with the thread at its start and at its end.
		auto* const bar = thread->verticalScrollBar();
		for (const auto value : { bar->minimum(), bar->maximum() }) {
			bar->setValue(value);
			settle();
			const auto now = in(*card);
			if (now != place || !aTab.rect().contains(now) || card->visibleRegion().boundingRect() != card->rect()) {
				found.push_back(QStringLiteral("the card is not whole in view with the thread scrolled to %1 of %2..%3 (%4,%5 %6x%7 in a tab of %8x%9)")
									.arg(value)
									.arg(bar->minimum())
									.arg(bar->maximum())
									.arg(now.left())
									.arg(now.top())
									.arg(now.width())
									.arg(now.height())
									.arg(aTab.width())
									.arg(aTab.height()));
			}
		}
		// The thread keeps room to be read above it.
		if (thread->viewport()->height() < 120) {
			found.push_back(QStringLiteral("the card leaves the thread %1 px").arg(thread->viewport()->height()));
		}
		// Its two choices: one line, the first then the second, each one
		// line tall.
		const auto* const first  = aTab.banner_first_button();
		const auto* const second = aTab.banner_second_button();
		if (!first->isVisibleTo(card) || !second->isVisibleTo(card)) {
			found.push_back(QStringLiteral("the card does not show its two choices"));
			return found;
		}
		const auto one = in(*first);
		const auto two = in(*second);
		if (one.top() != two.top() || one.height() != two.height() || one.right() >= two.left()) {
			found.push_back(QStringLiteral("the two choices are not on one line: \"%1\" at %2,%3 %4x%5 and \"%6\" at %7,%8 %9x%10")
								.arg(first->text())
								.arg(one.left())
								.arg(one.top())
								.arg(one.width())
								.arg(one.height())
								.arg(second->text())
								.arg(two.left())
								.arg(two.top())
								.arg(two.width())
								.arg(two.height()));
		}
		for (const auto* const choice : { first, second }) {
			if (choice->hasHeightForWidth() || choice->height() != choice->sizeHint().height()) {
				found.push_back(QStringLiteral("%1 is not one line tall (%2, one line is %3)").arg(describe(*choice)).arg(choice->height()).arg(choice->sizeHint().height()));
			}
		}
#if defined(Q_OS_MACOS) || defined(Q_OS_WIN)
		// In the typefaces these platforms draw the drawer in, the whole
		// words fit the narrowest drawer; the shorter words are for a
		// typeface that is wider.
		if (first->shortened() || second->shortened()) {
			found.push_back(QStringLiteral("a choice draws its shorter words: \"%1\" is %2 wide and needs %3").arg(first->text()).arg(first->width()).arg(first->sizeHint().width()));
		}
#endif
		return found;
	}

	/// \brief The card in each state at each width. As a look (\p aLookRoot
	/// set) it draws Light and Dark under the system appearance each is used
	/// in and checks the card alone; otherwise every theme, and the whole
	/// drawer with it.
	void test_the_pinned_revision_card_fits(const QString& aLookRoot = { })
	{
		const auto look   = !aLookRoot.isEmpty();
		const auto folder = look ? QStringLiteral("%1/%2-%3").arg(aLookRoot, QGuiApplication::platformName(), QApplication::style()->name().toLower()) : QString{ };
		expect(!look || QDir{ }.mkpath(folder), "the look's directory exists");
		const auto tag   = qEnvironmentVariable("BPR_PINNED_CARD_RENDER_TAG", QStringLiteral("card"));
		const auto scale = QString::number(qRound(qApp->devicePixelRatio() * 100.0));
		// The head the session read is named by seven of the widest digits a
		// revision can hold, so the two choices are measured at their widest.
		const auto earlier  = *core::parse_git_commit_oid("9696969696969696969696969696969696969696");
		const auto binding  = core::agent_revision_binding{ .Host = core::git_host_id{ 1 }, .Repository = core::repository_id{ 2 }, .PullRequest = core::pull_request_id{ 3 }, .BaseOid = *core::parse_git_commit_oid("1111111111111111111111111111111111111111"), .HeadOid = *core::parse_git_commit_oid("2222222222222222222222222222222222222222"), .LeftEpoch = core::epoch_ordinal{ 1 }, .RightEpoch = core::epoch_ordinal{ 2 } };
		auto       pinned   = binding;
		pinned.HeadOid      = earlier;
		auto profile        = core::agent_profile{ };
		profile.Id          = core::entry_profile_id(core::agent_protocol::codex_jsonl_exec, 1U);
		profile.Protocol    = core::agent_protocol::codex_jsonl_exec;
		profile.DisplayName = "Fixture agent";
		profile.Executable  = "/usr/bin/true";
		const auto widths   = look ? std::vector<std::uint32_t>{ 280U, 300U, 340U } : std::vector<std::uint32_t>{ 280U, 300U, 340U, 760U };
		for (const auto& [mode, name] : themes) {
			const auto dark = mode == core::appearance_mode::dark || mode == core::appearance_mode::high_contrast_dark;
			if (look) {
				if (mode != core::appearance_mode::light && mode != core::appearance_mode::dark) {
					continue;
				}
				QGuiApplication::styleHints()->setColorScheme(dark ? Qt::ColorScheme::Dark : Qt::ColorScheme::Light);
			}
			auto appearance = profile_for(mode);
			for (const auto width : widths) {
				qt::workbench_window window;
				open_review(window, appearance, width == 760U ? 1'920 : 1'280, width);
				auto* const drawer = window.conversations_drawer();
				auto* const tab    = window.agent_tab();
				auto* const chat   = window.side_chat();
				window.tray_tabs()->setCurrentIndex(2);
				window.agent_panel()->offer_profiles(std::vector{ profile });
				settle();
				const auto at = std::string{ " " } + name + " at " + std::to_string(width);
				// [[BPR-2599]]. Or at its floor, which grows with a wider font.
				expect(drawer->isVisible() && drawer->width() == std::max(static_cast<int>(width), drawer->minimumWidth()) && tab->isVisible(), "the Agent tab shows in a drawer of that width" + at);
				chat->set_dispatch([](const qt::side_chat_intent&) { });
				tab->set_pinned_conversation_dispatch([](core::agent_continuation) { return false; });
				tab->set_move_reconcile_dispatch([](core::conversation_reconcile) { return false; });
				const auto present = [&](const core::agent_revision_binding& aRead) {
					const auto session = core::agent_session{ .Id = core::agent_session_id{ 1U }, .Profile = profile.Id, .Binding = aRead };
					chat->present(qt::side_chat_projection{
						.Session        = session,
						.Continuations  = core::offer_agent_continuations(session, binding),
						.Chat           = { .Scope = { .Kind = core::agent_chat_scope_kind::pull_request } },
						.PrivateContext = { .Session = session.Id },
					});
					settle();
				};
				auto       generation = std::uint64_t{ 0U };
				const auto stop       = [&](const bool aWorkInTheWay) {
					window.agent_tab()->question_editor()->setPlainText(QStringLiteral("Review this pull request"));
					tab->ask_button()->click();
					settle();
					auto identity                 = application::agent_invocation_projection_identity{ };
					identity.ApplicationSession   = core::application_session_id{ 1U };
					identity.Session.Id           = core::agent_session_id{ 9U };
					identity.InvocationGeneration = ++generation;
					window.agent_panel()->admit(identity);
					settle();
					auto result               = application::agent_run_result{ .Session = identity.Session.Id, .Outcome = application::agent_run_outcome::private_storage_failure };
					result.RefusalReason      = aWorkInTheWay ? "This conversation's workspace at 9696969 has uncommitted edits, so it was not moved to 2222222. No question was sent."
															  : "This conversation is pinned to an earlier revision, 9696969. Choose Continue at 9696969 to keep asking about that revision, or New session to ask at 2222222. No question was sent.";
					result.StandardError      = result.RefusalReason;
					result.PinnedConversation = core::offer_pinned_conversation({ .Pinned = pinned, .Observed = binding, .Remembers = true });
					if (aWorkInTheWay) {
						result.MoveRefusal = core::decide_conversation_move({ .Pinned = pinned, .Observed = binding, .Remembers = true, .Resumable = true, .Workspace = core::conversation_workspace_state::local_edits });
					}
					window.agent_panel()->finish(identity, result);
					settle();
				};
				const auto judge = [&](const pinned_card aState, const char* const aName) {
					settle();
					const auto where   = std::string{ "the Agent tab's pinned-revision card, " } + aName + at;
					const auto choices = tab->banner()->findChildren<QPushButton*>();
					const auto buttons = std::ranges::count_if(choices, [&](const QPushButton* aButton) { return aButton->isVisibleTo(tab->banner()); });
					expect(tab->banner()->isVisible() && tab->state() == (aState == pinned_card::offered ? qt::agent_tab_state::head_moved : qt::agent_tab_state::stopped)
							   && buttons == (aState == pinned_card::reconcile ? 5 : 2),
						   where + " shows its " + (aState == pinned_card::reconcile ? "five" : "two") + " choices (" + std::to_string(buttons) + ")");
					if (look) {
						expect(drawer->grab().save(QStringLiteral("%1/%2-%3-%4-%5-%6.png").arg(folder, tag, QString::fromLatin1(name), scale, QString::fromLatin1(aName)).arg(width), "PNG"), "the look is saved");
					} else {
						save(window, QStringLiteral("agent-pinned-card-%1-%2-%3").arg(QString::fromLatin1(aName), QString::fromLatin1(name)).arg(width));
						// The whole drawer, the refused turn under the card
						// with it: the refusal is said once, in words that
						// wrap, and never again in a code block that pans.
						require_drawer(*drawer, where);
					}
					if (const auto faults = card_faults(*tab) + placement_faults(*tab, *window.agent_tab()->question_editor()); !faults.isEmpty()) {
						failures.push_back(where + ": " + faults.join(QStringLiteral("; ")).toStdString());
					}
					// The same card in its three states: one title, the
					// choices in one order, in the words RFC-BPR-0130 gives
					// the card and History.
					if (tab->findChild<QLabel*>(QStringLiteral("agentStateTitle"))->text() != QStringLiteral("This session read 9696969") || tab->banner_first_button()->text() != QStringLiteral("Continue at 9696969")
						|| tab->banner_second_button()->text() != QStringLiteral("New session") || tab->banner_first_button()->toolTip().isEmpty() || tab->banner_second_button()->toolTip().isEmpty()) {
						failures.push_back(where + ": the card says which head the session read, then Continue at it and New session: " + tab->findChild<QLabel*>(QStringLiteral("agentStateTitle"))->text().toStdString() + " / "
										   + tab->banner_first_button()->text().toStdString() + " / " + tab->banner_second_button()->text().toStdString());
					}
				};
				// RFC-BPR-0130, AC04. The header is one row in every theme at
				// every width: a pull request's title too long for it ends in
				// an ellipsis, keeps one line and is whole in its tooltip, and
				// every part of the row lies inside the row and the drawer.
				{
					const auto longTitle = QStringLiteral("#2368 Queued prompt rows leave the pending list once their turn begins, at every drawer width");
					tab->set_session_title(longTitle);
					settle();
					const auto* const row     = tab->header();
					const auto* const subject = row->subject();
					const auto        inside  = drawer->rect().contains(QRect{ row->mapTo(drawer, QPoint{ 0, 0 }), row->size() });
					if (!row->isVisibleTo(drawer) || !inside || (width < 760U && !row->title_cut()) || (row->title_cut() && (!row->shown_title().endsWith(QChar{ 0x2026 }) || subject->toolTip() != longTitle))
						|| (!row->title_cut() && row->shown_title() != longTitle) || subject->height() >= 2 * subject->fontMetrics().lineSpacing() || !row->history_tool()->isVisibleTo(drawer)) {
						failures.push_back("the header is one row with History, its long title cut with an ellipsis and whole in its tooltip" + at + ": \"" + row->shown_title().toStdString() + "\"");
					}
					for (const auto* const part : row->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
						if (part->isVisibleTo(row) && !row->rect().contains(part->geometry())) {
							failures.push_back("the header's " + part->objectName().toStdString() + " lies inside its row" + at);
						}
					}
				}
				// A session with turns enough to scroll in any typeface, opened
				// after the head moved.
				tab->set_session_title(QStringLiteral("#17 Keep review snapshots deterministic"));
				tab->present_thread({ qt::agent_thread_turn{ .Question = QStringLiteral("What does this change do?"),
															 .Answer   = QStringLiteral("It sorts the snapshot's files before hashing them, so two reads of one head give the same digest."),
															 .Footer   = QStringLiteral("Answered") },
									  qt::agent_thread_turn{ .Question = QStringLiteral("Which files does it touch?"),
															 .Answer   = QStringLiteral("The snapshot reader and its tests. The reader sorts by path before it hashes; the tests read one head twice and compare the two digests, in both orders the "
																						"file system may list the files in."),
															 .Footer   = QStringLiteral("Answered") },
									  qt::agent_thread_turn{ .Question = QStringLiteral("Is anything left unsorted?"),
															 .Answer   = QStringLiteral("The submodule list keeps the order Git gives it, which is already stable for one head. Nothing else that reaches the digest is read in directory "
																						"order, and the cache key is the digest itself."),
															 .Footer   = QStringLiteral("Answered") } });
				present(pinned);
				judge(pinned_card::offered, "offered");
				present(binding);
				stop(false);
				judge(pinned_card::refused, "refused");
				// The refused turn is the thread's last, just above the
				// card: it says why, and the card does not say it again.
				if (tab->banner_text() != QStringLiteral("Your message is kept and is sent when you choose.")) {
					failures.push_back("after a refused question the card says only that the message is kept" + at + ": " + tab->banner_text().toStdString());
				}
				// Sent to the failure from elsewhere, the reader is shown the
				// thread's end, where the refused turn is; the card is in
				// view already.
				if (auto* const bar = tab->findChild<QScrollArea*>(QStringLiteral("agentConversationScroll"))->verticalScrollBar(); bar->maximum() > bar->minimum()) {
					bar->setValue(bar->minimum());
					settle();
					tab->reveal_run_failure();
					settle();
					if (bar->value() != bar->maximum()) {
						failures.push_back("revealing a refused question shows the thread's end, where its turn says why" + at + ": " + std::to_string(bar->value()) + " of " + std::to_string(bar->maximum()));
					}
				} else if (width == 280U) {
					failures.push_back("in the narrowest drawer the refused turn's thread is taller than its room, so its end can be shown" + at);
				}
				// Owner, attended review 2026-11-25: "This made the drawer
				// have a horizontal scroll which should have been
				// disallowed by our tests." The application refused the
				// question before any agent ran: the turn says so once and
				// does not show the same words again as what the agent wrote.
				if (const auto said = tab->turn_answer(tab->turn_count() - 1U); said.contains(QStringLiteral("It wrote")) || !said.contains(QStringLiteral("No question was sent."))) {
					failures.push_back("the refused turn says the refusal once, and not as what the agent wrote" + at + ": " + said.toStdString());
				}
				stop(true);
				judge(pinned_card::reconcile, "reconcile");
				// Offered again after a refused question: neither choice
				// starts a run, so neither keeps the refused card's accent.
				present(pinned);
				if (tab->state() != qt::agent_tab_state::head_moved || qt::agent_run_control(*tab->banner_first_button()) || qt::agent_run_control(*tab->banner_second_button())) {
					failures.push_back("offered after a refused question, the card's choices wear the ordinary roles" + at);
				}
				// A run that stopped for a reason of its own reports in the
				// same place, on the question field under its stopped turn,
				// with Resend and Show the log; and with the log shown, which
				// is as long as the agent wrote and has lines no space breaks.
				present(binding);
				if (auto* const dismiss = tab->stopped_dismiss_button(); dismiss != nullptr && dismiss->isVisible()) {
					dismiss->click();
					settle();
				}
				{
					window.agent_tab()->question_editor()->setPlainText(QStringLiteral("Review this pull request"));
					tab->ask_button()->click();
					settle();
					auto identity                 = application::agent_invocation_projection_identity{ };
					identity.ApplicationSession   = core::application_session_id{ 1U };
					identity.Session.Id           = core::agent_session_id{ 9U };
					identity.InvocationGeneration = ++generation;
					window.agent_panel()->admit(identity);
					settle();
					auto result    = application::agent_run_result{ };
					result.Session = identity.Session.Id;
					result.Outcome = application::agent_run_outcome::nonzero_exit;
					for (auto index = 1; index <= 30; ++index) {
						result.StandardError += "error line " + std::to_string(index) + "\n";
					}
					window.agent_panel()->finish(identity, result);
					settle();
				}
				const auto stopped = [&](const char* const aName) {
					settle();
					const auto where = std::string{ "the Agent tab's stopped card, " } + aName + at;
					expect(tab->banner()->isVisible() && tab->state() == qt::agent_tab_state::stopped && tab->banner_first_button()->isVisibleTo(tab->banner()) && tab->banner_first_button()->text() == QStringLiteral("Resend")
							   && tab->banner_second_button()->isVisibleTo(tab->banner()),
						   where + " shows Resend and its log's toggle");
					if (look) {
						expect(drawer->grab().save(QStringLiteral("%1/%2-%3-%4-%5-%6.png").arg(folder, tag, QString::fromLatin1(name), scale, QString::fromLatin1(aName)).arg(width), "PNG"), "the look is saved");
					} else {
						save(window, QStringLiteral("agent-stopped-card-%1-%2-%3").arg(QString::fromLatin1(aName), QString::fromLatin1(name)).arg(width));
						require_drawer(*drawer, where);
					}
					if (const auto faults = card_faults(*tab) + placement_faults(*tab, *window.agent_tab()->question_editor()); !faults.isEmpty()) {
						failures.push_back(where + ": " + faults.join(QStringLiteral("; ")).toStdString());
					}
				};
				stopped("stopped");
				if (tab->banner_text() != QStringLiteral("Your message is kept.") || tab->banner_second_button()->text() != QStringLiteral("Show the log")) {
					failures.push_back("a stopped run's card says the message is kept and offers its log" + at + ": " + tab->banner_text().toStdString() + " / " + tab->banner_second_button()->text().toStdString());
				}
				tab->banner_second_button()->click();
				stopped("stopped-log");
				{
					const auto* const log   = tab->stopped_log();
					const auto        limit = qt::agent_tab_view::stopped_log_lines * log->fontMetrics().lineSpacing() + 2;
					if (!log->isVisibleTo(tab) || log->height() != limit || log->verticalScrollBar()->maximum() <= 0 || log->horizontalScrollBar()->maximum() > log->horizontalScrollBar()->minimum() || log->horizontalScrollBar()->isVisible()
						|| tab->banner_second_button()->text() != QStringLiteral("Hide the log")) {
						failures.push_back("a long log is nine lines tall on the card, scrolls inside it and pans nowhere" + at + ": " + std::to_string(log->height()) + " px of " + std::to_string(limit) + ", sideways range "
										   + std::to_string(log->horizontalScrollBar()->maximum() - log->horizontalScrollBar()->minimum()));
					}
				}
				tab->banner_second_button()->click();
				settle();
			}
		}
		if (look) {
			std::cout << "pinned-card-look: " << folder.toStdString() << ", device pixel ratio " << qApp->devicePixelRatio() << '\n';
		}
	}
	/// \brief A finding card the Agent tab restores with a turn, at a place.
	[[nodiscard]] auto finding_card_at(const std::string& aPath, const std::uint32_t aLine, const std::size_t aOrdinal) -> qt::agent_restored_finding_card
	{
		auto card                     = qt::agent_restored_finding_card{ };
		card.Session                  = (std::uint64_t{ 1U } << 63U) | 5U;
		card.Ordinal                  = aOrdinal;
		card.Finding.Path             = aPath;
		card.Finding.Lines.Begin      = aLine - 1U;
		card.Finding.Lines.End        = aLine;
		card.Finding.Claim            = "The snapshot reader hashes files in the order the file system lists them.";
		card.Finding.SuggestedComment = "issue: sort the paths before hashing so two reads of one head agree.";
		return card;
	}

	/// \brief [[BPR-2335]]. The Agent tab holding answered turns never pans
	/// sideways: a typed question's answer, a review report from a suggested
	/// prompt with its summary and the cards it holds, and a turn with a
	/// finding card the report does not hold, each with its question, times
	/// and foot. The drawer is dragged to its narrowest width and a wide one,
	/// in each theme, with the application font as it is and 1.6 times as
	/// large, as a person may choose (rows wrap, as `detail::wrapping_row`
	/// does). At 1.6 times the report's summary, its compact ring beside the
	/// legend, made the conversation 1 px wider than the narrowest drawer.
	void test_the_agent_tab_with_answered_turns_fits()
	{
		const auto report   = QStringLiteral("# Review of #17\n\n**Verdict:** Needs changes\n\nThe snapshot reader sorts most of what it hashes.\n\n"
											 "## Must fix\n\n### issue: Submodules hash in listing order\n\n`src/snapshot_reader.cpp:12-13`\n\nTwo reads of one head can disagree.\n\n"
											 "## Questions\n\n### question: Is the cache key stable?\n\n`src/snapshot_cache.cpp:4`\n\nIt is the digest itself?\n\n"
											 "## Small things\n\n### nitpick: Name the sort key\n\n`src/snapshot_reader.cpp:9`\n\nA name says why.\n\n"
											 "### suggestion: Share the path order\n\n`src/snapshot_order.cpp:2`\n\nOne helper for both readers.\n\n"
											 "## Good\n\n### praise: Both orders are tested\n\n`tests/snapshot_reader_tests.cpp:1`\n\nThe tests read one head twice.\n");
		const auto asked    = QDateTime{ QDate{ 2026, 11, 20 }, QTime{ 9, 41 } };
		const auto answered = asked.addSecs(95);
		auto       profile  = core::agent_profile{ };
		profile.Id          = core::claude_stream_json_profile_id;
		profile.DisplayName = "Claude Code";
		profile.Executable  = "/usr/bin/true";
		profile.Protocol    = core::agent_protocol::claude_stream_json;
		const auto original = QApplication::font();
		const auto larger   = [&original] {
			auto font = original;
			font.setPointSizeF(original.pointSizeF() * 1.6);
			return font;
		}();
		for (const auto& [mode, name] : themes) {
			auto                 appearance = profile_for(mode);
			qt::workbench_window window;
			open_review(window, appearance, 1'920, 760U);
			window.tray_tabs()->setCurrentIndex(2);
			window.agent_panel()->offer_profiles(std::vector{ profile });
			settle();
			auto* const selector = window.agent_panel()->profile_selector();
			selector->setCurrentIndex(selector->findData(QVariant::fromValue<qulonglong>(profile.Id.value())));
			auto* const tab = window.agent_tab();
			tab->refresh();
			tab->set_draft_all_dispatch([](const qt::agent_draft_all_request&, const qt::agent_draft_all_done&) { }, [](std::uint64_t, const qt::agent_draft_all_undo_done&) { });
			tab->set_session_title(QStringLiteral("#17 Keep review snapshots deterministic"));
			tab->present_thread({ qt::agent_thread_turn{ .Question   = QStringLiteral("What does this change do, and which files does it touch?"),
														 .Answer     = QStringLiteral("It sorts the snapshot's files before hashing them, so two reads of one head give the same digest. It touches `src/snapshot_reader.cpp` and its tests."),
														 .AskedAt    = asked,
														 .AnsweredAt = answered,
														 .Outcome    = core::agent_turn_outcome::answered },
								  qt::agent_thread_turn{ .Question   = QStringLiteral("Review this pull request for correctness and determinism."),
														 .Name       = QStringLiteral("Review"),
														 .Answer     = report,
														 .AskedAt    = asked.addSecs(300),
														 .AnsweredAt = answered.addSecs(300),
														 .Outcome    = core::agent_turn_outcome::answered,
														 .Cards      = { finding_card_at("src/snapshot_reader.cpp", 12U, 0U), finding_card_at("src/snapshot_cache.cpp", 4U, 1U), finding_card_at("src/elsewhere.cpp", 50U, 2U) } },
								  qt::agent_thread_turn{ .Question   = QStringLiteral("Is anything left unsorted?"),
														 .Answer     = QStringLiteral("The submodule list keeps the order Git gives it, which is stable for one head."),
														 .AskedAt    = asked.addSecs(600),
														 .AnsweredAt = answered.addSecs(600),
														 .Outcome    = core::agent_turn_outcome::answered,
														 .Cards      = { finding_card_at("src/submodules.cpp", 7U, 0U) } } });
			settle();
			expect(tab->isVisible() && tab->turn_count() == 3U, std::string{ "the Agent tab shows its three answered turns in " } + name);
			expect(tab->turn_report_tally(1U) != nullptr && tab->turn_report_tally(1U)->isVisible(), std::string{ "the report turn shows its summary in " } + name);
			expect(std::ranges::any_of(tab->finding_cards(), [](const QWidget* aCard) { return aCard->isVisible(); }), std::string{ "a finding card the report does not hold is shown in " } + name);
			// As a person does it: the drawer dragged narrow and wide again,
			// and the font made larger and back, with the turns already shown.
			// A layout that fits only when it is built at its width fails here.
			struct state
			{
				std::uint32_t Width;
				bool          Larger;
			};
			for (const auto& [width, enlarged] : { state{ 280U, false }, state{ 760U, false }, state{ 760U, true }, state{ 280U, true }, state{ 280U, false } }) {
				QApplication::setFont(enlarged ? larger : original);
				settle();
				drag_conversations_drawer(window, width);
				const auto at = std::string{ " " } + name + " at " + std::to_string(width) + (enlarged ? ", larger font" : "");
				// [[BPR-2599]] (owner, 2026-12-10, A). The drawer's floor grows
				// with the font, so a larger font stops the drag at that floor.
				const auto floor = window.conversations_drawer()->minimumWidth();
				expect(!enlarged || floor > 280, "the drawer's floor grows with the larger font" + at);
				expect(window.conversations_drawer()->width() == std::max(static_cast<int>(width), floor), "the drawer is dragged to its width, or its floor" + at);
				save(window, QStringLiteral("agent-answered-turns-%1-%2%3").arg(QString::fromLatin1(name)).arg(width).arg(enlarged ? QStringLiteral("-larger") : QString{ }));
				require_drawer(*window.conversations_drawer(), "the Agent tab with answered turns" + at);
			}
			QApplication::setFont(original);
			settle();
		}
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	QApplication application{ argc, argv };
	// A look: the pinned-revision card's renders and its checks, nothing else,
	// so the same binary draws and measures it under the native look too. The
	// scale in each file's name is `QT_SCALE_FACTOR` times the screen's own ratio.
	if (const auto root = qEnvironmentVariable("BPR_PINNED_CARD_RENDER_ROOT"); !root.isEmpty()) {
		test_the_pinned_revision_card_fits(root);
		for (const auto& failure : failures) {
			std::cerr << "CLIPPED: " << failure << '\n';
		}
		expect(failures.empty(), std::to_string(failures.size()) + " states of the pinned-revision card do not fit");
		std::cout << "pinned-card-look:pass dpr=" << application.devicePixelRatio() << '\n';
		return EXIT_SUCCESS;
	}
	const auto scale = qEnvironmentVariable("QT_SCALE_FACTOR").toDouble();
	if (scale > 0) {
		expect(qFuzzyCompare(application.devicePixelRatio(), scale), "the requested display scale is effective");
	}
	test_the_checks_catch_clipping();
	test_the_status_drawer_fits();
	test_the_drawer_tabs_fit();
	test_the_pinned_revision_card_fits();
	test_the_agent_tab_with_answered_turns_fits();
	test_the_overview_conversation_tabs_fit();
	test_the_author_drawer_fits();
	test_the_author_opening_sentences_are_whole();
	test_the_sheet_and_pages_fit();
	for (const auto& failure : failures) {
		std::cerr << "CLIPPED: " << failure << '\n';
	}
	expect(failures.empty(), std::to_string(failures.size()) + " surface states are clipped or break the principles");
	std::cout << "drawer-surfaces-fit:pass dpr=" << application.devicePixelRatio() << '\n';
	return EXIT_SUCCESS;
}
