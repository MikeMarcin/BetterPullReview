#include "bpr/qt/github_conversation_panel.hpp"

#include "bpr/core/discuss_layout.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/github_conversation_model.hpp"

#include "bpr/qt/discuss_quick_filters_editor.hpp"
#include "conversation_file_identities.hpp"
#include "conversation_glyphs.hpp"
#include "discuss_filters_menu.hpp"
#include "discuss_header.hpp"
#include "github_presentation_text.hpp"

#include <QAccessible>
#include <QActionGroup>
#include <QApplication>
#include <QComboBox>
#include <QFileInfo>
#include <QFont>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QItemSelectionModel>
#include <QLabel>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QToolButton>
#include <QTreeView>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace bpr::qt {
	namespace {
		/// \brief RFC-BPR-0146 ([[BPR-2578]]). File's last choice, as Tree
		/// names its group.
		[[nodiscard]] auto not_on_a_file_text() -> QString
		{
			return QStringLiteral("Not on a file");
		}

		[[nodiscard]] auto endpoint_is_current(
			const application::github_conversation_projection& aNode,
			const bool                                         aLeftHasCurrentDiffRevision,
			const bool                                         aRightHasCurrentDiffRevision) noexcept -> bool
		{
			if (aNode.SemanticAnchor) {
				return true;
			}
			if (!aNode.DiffSide.has_value()) {
				return false;
			}
			const auto side = github_conversation_source_side(
				static_cast<int>(*aNode.DiffSide));
			return side.has_value()
				&& (*side == core::diff_side::left
						? aLeftHasCurrentDiffRevision
						: aRightHasCurrentDiffRevision);
		}

		[[nodiscard]] auto with_endpoint_placement(
			std::vector<application::github_conversation_projection> aConversations,
			const bool                                               aLeftHasCurrentDiffRevision,
			const bool                                               aRightHasCurrentDiffRevision)
			-> std::vector<application::github_conversation_projection>
		{
			for (auto& conversation : aConversations) {
				if (conversation.AnchorAvailability
					!= application::github_conversation_anchor_availability::current) {
					continue;
				}
				const auto side = conversation.DiffSide.has_value()
					? github_conversation_source_side(
						  static_cast<int>(*conversation.DiffSide))
					: std::nullopt;
				if (!side.has_value()) {
					conversation.AnchorAvailability = application::
						github_conversation_anchor_availability::missing_side;
				} else if (!endpoint_is_current(
							   conversation,
							   aLeftHasCurrentDiffRevision,
							   aRightHasCurrentDiffRevision)) {
					conversation.AnchorAvailability = application::
						github_conversation_anchor_availability::selected_comparison_mismatch;
				}
			}
			return aConversations;
		}

		/// \brief Whether a root is anchored at exactly this line of the current comparison.
		[[nodiscard]] auto anchored_to_line(
			const application::github_conversation_projection& aNode,
			const core::source_line_ref&                       aLine,
			const bool                                         aLeftHasCurrentDiffRevision,
			const bool                                         aRightHasCurrentDiffRevision) -> bool
		{
			if (aNode.SemanticAnchor) {
				return *aNode.SemanticAnchor == aLine;
			}
			if (aNode.AnchorAvailability
					!= application::github_conversation_anchor_availability::current
				|| !aNode.Line.has_value() || *aNode.Line == 0U
				|| !endpoint_is_current(
					aNode,
					aLeftHasCurrentDiffRevision,
					aRightHasCurrentDiffRevision)) {
				return false;
			}
			const auto side = github_conversation_source_side(
				static_cast<int>(*aNode.DiffSide));
			return side.has_value() && *side == aLine.Side
				&& *aNode.Line - 1U == aLine.Line;
		}

		/// \brief Keeps the threads whose root is anchored in one file.
		///
		/// \details A reply carries no anchor — only a thread's root names a
		/// path — so membership is decided at the root and inherited. Filtering
		/// node by node would keep a root without its replies, or keep a reply
		/// whose root was dropped and present it as a top-level remark.
		///
		/// Roots are found by following `ParentId`, which is single and optional,
		/// so every chain terminates. A parent naming a node that is not in the
		/// projection is treated as a root: the alternative is discarding a
		/// comment because its ancestor is missing, and a visible orphan is
		/// better than a silent omission.
		///
		/// `aFiles` holds the file identity of each node's path, index for index.
		[[nodiscard]] auto anchored_to(
			const std::vector<application::github_conversation_projection>&
														aConversations,
			const std::span<const core::file_identity>  aFiles,
			const std::optional<core::file_identity>&   aFile,
			const std::optional<core::source_line_ref>& aLine,
			const bool                                  aLeftHasCurrentDiffRevision,
			const bool                                  aRightHasCurrentDiffRevision)
			-> std::vector<application::github_conversation_projection>
		{
			auto byId = std::unordered_map<std::string_view, std::size_t>{ };
			byId.reserve(aConversations.size());
			for (auto index = std::size_t{ 0U }; index < aConversations.size();
				 ++index) {
				byId.emplace(aConversations[index].Id, index);
			}

			const auto rootMatches = [&](std::size_t aIndex) {
				const auto anchorMatches = [&](const std::size_t aNodeIndex) {
					const auto& node = aConversations[aNodeIndex];
					if (aFile.has_value()
						&& (node.Path.empty() || aFiles[aNodeIndex] != *aFile)) {
						return false;
					}
					return !aLine.has_value()
						|| anchored_to_line(node, *aLine, aLeftHasCurrentDiffRevision, aRightHasCurrentDiffRevision);
				};
				// Bounded by the node count, so a projection that somehow
				// contained a cycle cannot spin here.
				for (auto step = std::size_t{ 0U }; step <= aConversations.size();
					 ++step) {
					const auto& node = aConversations[aIndex];
					if (!node.ParentId.has_value()) {
						return anchorMatches(aIndex);
					}
					const auto parent = byId.find(*node.ParentId);
					if (parent == byId.end()) {
						return anchorMatches(aIndex);
					}
					aIndex = parent->second;
				}
				return false;
			};

			auto kept = std::vector<application::github_conversation_projection>{ };
			kept.reserve(aConversations.size());
			for (auto index = std::size_t{ 0U }; index < aConversations.size();
				 ++index) {
				if (rootMatches(index)) {
					kept.push_back(aConversations[index]);
				}
			}
			return kept;
		}

		/// [[BPR-1089]]. The drill-down pill's caption: one line at its own
		/// width, ended with an ellipsis when the band's row is short;
		/// `text()` stays whole and the tooltip says it all.
		class eliding_caption final : public QLabel
		{
		public:
			using QLabel::QLabel;

			[[nodiscard]] auto minimumSizeHint() const -> QSize override { return { 1, QLabel::minimumSizeHint().height() }; }

		protected:
			void paintEvent(QPaintEvent* const aEvent) override
			{
				static_cast<void>(aEvent);
				auto       painter = QPainter{ this };
				const auto shown   = fontMetrics().elidedText(text(), Qt::ElideRight, contentsRect().width());
				painter.setPen(palette().color(foregroundRole()));
				painter.drawText(contentsRect(), static_cast<int>(Qt::AlignVCenter | Qt::AlignLeft) | Qt::TextSingleLine, shown);
			}
		};
	} // namespace

	github_conversation_panel::github_conversation_panel(QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("pullRequestConversationGroup"));
		setAccessibleName(QStringLiteral("Read-only GitHub threads"));

		auto* const layout = new QVBoxLayout{ this };
		layout->setContentsMargins(0, 0, 0, 0);
		layout->setSpacing(0);

		AvailabilityLabel = new QLabel{ this };
		AvailabilityLabel->setObjectName(
			QStringLiteral("reviewThreadAvailability"));
		AvailabilityLabel->setAccessibleName(
			QStringLiteral("Review-thread availability"));
		AvailabilityLabel->setWordWrap(true);
		AvailabilityLabel->setContentsMargins(8, 6, 8, 6);
		detail::set_plain_text_label(AvailabilityLabel);
		layout->addWidget(AvailabilityLabel);

		Stack = new QStackedWidget{ this };
		Stack->setObjectName(QStringLiteral("githubConversationState"));
		auto* const empty = new QWidget{ Stack };
		empty->setObjectName(QStringLiteral("githubConversationEmptyState"));
		Stack->addWidget(empty);

		Model = new github_conversation_model{ this };

		auto* const loaded = new QWidget{ Stack };
		loaded->setObjectName(QStringLiteral("githubConversationLoaded"));
		auto* const column = new QVBoxLayout{ loaded };
		column->setContentsMargins(0, 0, 0, 0);
		column->setSpacing(0);

		// [[BPR-1337]]. Discuss's top: one band, drawn in the language of
		// Threads' bar, that wraps when the list is narrowed beside the
		// composer. Beside the code the drawer shows this file only, and its
		// filters sit on the tab row.
		DiscussControls = new discuss_band{ loaded };
		DiscussControls->setObjectName(QStringLiteral("conversationDiscussControls"));
		DiscussControls->setAccessibleName(QStringLiteral("Discuss filters"));
		DiscussFlow = new discuss_flow_layout{ DiscussControls };
		DiscussFlow->setContentsMargins(12, discuss_page::bar_edge, 16, discuss_page::bar_edge);
		DiscussFlow->setSpacing(discuss_page::bar_spacing);

		// The scope: the whole pull request or one file, as one two-way choice,
		// with the file chosen inside it while File is on.
		auto* const scopeBox    = new QWidget{ DiscussControls };
		ScopeBox                = scopeBox;
		auto* const scopeLayout = new QHBoxLayout{ scopeBox };
		scopeLayout->setContentsMargins(0, 0, 0, 0);
		scopeLayout->setSpacing(0);
		// [[BPR-2171]]. The owner, 2026-11-13: the "Pull request | File"
		// choice becomes one toggle, Only this file. The whole pull request
		// is the toggle off; its button stays, unseen, as the choice's other
		// half.
		auto* const wholePr = new discuss_tool{ scopeBox };
		wholePr->set_shape(discuss_tool_shape::chip);
		wholePr->setToolButtonStyle(Qt::ToolButtonTextOnly);
		ScopeWholePr = wholePr;
		ScopeWholePr->setObjectName(QStringLiteral("conversationScopeWholePullRequest"));
		ScopeWholePr->setText(QStringLiteral("Pull request"));
		ScopeWholePr->setAccessibleName(QStringLiteral("Whole pull request"));
		ScopeWholePr->setAccessibleDescription(QStringLiteral(
			"Lists every thread of the pull request in file order"));
		ScopeWholePr->setToolTip(QStringLiteral("Every thread in the pull request, in file order"));
		ScopeWholePr->setCheckable(true);
		ScopeWholePr->setFocusPolicy(Qt::NoFocus);
		ScopeWholePr->hide();
		auto* const thisFile = new discuss_tool{ scopeBox };
		thisFile->set_shape(discuss_tool_shape::chip);
		thisFile->set_glyph(conversation_glyph::file);
		// New words, so they are read, not guessed from a glyph.
		thisFile->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
		ScopeThisFile = thisFile;
		ScopeThisFile->setObjectName(QStringLiteral("conversationScopeThisFile"));
		ScopeThisFile->setText(QStringLiteral("Only this file"));
		ScopeThisFile->setAccessibleDescription(QStringLiteral(
			"List only the selected thread's file; off lists the whole pull request"));
		thisFile->set_toggle_tip(QStringLiteral("Only one file's threads. Pull request comments and review summaries are not on a file, so they are left out"));
		thisFile->set_toggle_name(QStringLiteral("Only this file"));
		ScopeThisFile->setCheckable(true);
		ScopeThisFile->setChecked(true);
		ScopeThisFile->setFocusPolicy(Qt::StrongFocus);
		DiscussFileChoice = new QComboBox{ scopeBox };
		DiscussFileChoice->setObjectName(QStringLiteral("conversationFileScope"));
		DiscussFileChoice->setAccessibleName(QStringLiteral("Thread file scope"));
		DiscussFileChoice->setSizeAdjustPolicy(QComboBox::AdjustToMinimumContentsLengthWithIcon);
		DiscussFileChoice->setMinimumContentsLength(14);
		DiscussFileChoice->setMaximumWidth(360);
		DiscussFileChoice->setToolTip(QStringLiteral("The file whose threads are listed"));
		// RFC-BPR-0146 ([[BPR-2576]]). Laid out by its own rectangle, and no
		// taller than the band's row. The macOS style draws a combo box past
		// its layout rectangle, and a box layout makes room for that even
		// while the combo box is hidden: the band's row was 36 where List's
		// is 30, and the List | Cards switch stood 3 lower in Cards.
		DiscussFileChoice->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		DiscussFileChoice->setMaximumHeight(discuss_page::control_height);
		scopeLayout->addWidget(ScopeWholePr);
		scopeLayout->addWidget(ScopeThisFile);
		scopeLayout->addSpacing(6);
		scopeLayout->addWidget(DiscussFileChoice);
		DiscussFlow->addWidget(scopeBox);
		connect(DiscussFileChoice, &QComboBox::currentTextChanged, this, [this](const QString& aPath) {
			// RFC-BPR-0146 ([[BPR-2578]]). Not on a file is the whole pull
			// request's time order, narrowed to what is on no file.
			const auto offFile = discuss_not_on_a_file();
			DiscussFile        = aPath.isEmpty() || offFile ? std::nullopt : std::optional{ core::file_identity_of(aPath.toStdString()) };
			if (ScopeThisFile->isChecked()) {
				Cards->set_scope(offFile ? cards_scope::whole_pull_request : cards_scope::this_file);
				apply_filters();
			}
			if (Discuss) {
				refresh_projection();
			}
			if (DiscussFilterObserver) {
				DiscussFilterObserver();
			}
		});

		auto* const clearFilters = new discuss_tool{ DiscussControls };
		clearFilters->set_shape(discuss_tool_shape::chip);
		clearFilters->set_glyph(conversation_glyph::clear_filters);
		clearFilters->setToolButtonStyle(Qt::ToolButtonIconOnly);
		ClearFilters = clearFilters;
		ClearFilters->setObjectName(QStringLiteral("conversationClearFilters"));
		ClearFilters->setText(QStringLiteral("Clear"));
		ClearFilters->setAccessibleName(QStringLiteral("Clear filters"));
		ClearFilters->setAccessibleDescription(QStringLiteral("Show every thread of the pull request, with no filter"));
		ClearFilters->setToolTip(QStringLiteral("Clear filters"));
		ClearFilters->setFocusPolicy(Qt::StrongFocus);
		DiscussControls->hide();
		// RFC-BPR-0146 ([[BPR-2577]]). Filters: every filter in one menu, with
		// how many are on and not quick, each of which has a pill.
		auto* const filtersButton = new discuss_tool{ DiscussControls };
		filtersButton->set_shape(discuss_tool_shape::chip);
		filtersButton->set_glyph(conversation_glyph::filters);
		filtersButton->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
		FiltersButton = filtersButton;
		FiltersButton->setObjectName(QStringLiteral("conversationFilters"));
		FiltersButton->setText(QStringLiteral("Filters"));
		FiltersButton->setFocusPolicy(Qt::StrongFocus);
		FiltersButton->hide();
		DiscussFlow->addWidget(FiltersButton);
		connect(FiltersButton, &QToolButton::clicked, this, [this] { open_filters_menu(); });
		for (const auto filter : core::every_discuss_filter) {
			auto* const pill = new discuss_pill{ DiscussControls };
			pill->setObjectName(QStringLiteral("conversationFilterPill_%1").arg(QString::fromLatin1(core::stable_id(filter).data(), static_cast<qsizetype>(core::stable_id(filter).size()))));
			auto* const pillLayout = new QHBoxLayout{ pill };
			pillLayout->setContentsMargins(10, 0, 4, 0);
			pillLayout->setSpacing(4);
			auto* const caption = new QLabel{ pill };
			caption->setObjectName(QStringLiteral("conversationFilterPillCaption"));
			detail::set_plain_text_label(caption);
			auto* const off = new discuss_tool{ pill };
			off->set_shape(discuss_tool_shape::bare);
			off->set_glyph(conversation_glyph::dismiss);
			off->setObjectName(QStringLiteral("conversationFilterPillOff"));
			off->setText(QStringLiteral("×"));
			off->setFocusPolicy(Qt::StrongFocus);
			pillLayout->addWidget(caption);
			pillLayout->addWidget(off);
			pill->hide();
			DiscussFlow->addWidget(pill);
			Pills[static_cast<std::size_t>(filter)] = pill_widgets{ .Pill = pill, .Caption = caption, .Off = off };
			connect(off, &QToolButton::clicked, this, [this, filter] { turn_off(filter); });
		}

		// [[BPR-1290]]. Only new and Hide resolved, as two icons on the tab row.
		ReadTools = new QWidget{ this };
		ReadTools->setObjectName(QStringLiteral("conversationReadTools"));
		ReadToolsRow = new QHBoxLayout{ ReadTools };
		// The two filters are boxed toggles: a gap between them, and a
		// little more before the arrows, which are bare.
		ReadToolsRow->setContentsMargins(0, 0, 3, 0);
		ReadToolsRow->setSpacing(4);
		auto* const unread = new discuss_tool{ ReadTools };
		unread->set_glyph(conversation_glyph::only_new);
		FilterUnread = unread;
		FilterUnread->setObjectName(QStringLiteral("conversationFilterUnread"));
		FilterUnread->setCheckable(true);
		FilterUnread->setFocusPolicy(Qt::StrongFocus);
		auto* const unresolved = new discuss_tool{ ReadTools };
		unresolved->set_glyph(conversation_glyph::hide_resolved);
		FilterUnresolved = unresolved;
		FilterUnresolved->setObjectName(QStringLiteral("conversationFilterUnresolved"));
		FilterUnresolved->setCheckable(true);
		FilterUnresolved->setFocusPolicy(Qt::StrongFocus);
		ReadToolsRow->addWidget(FilterUnread);
		ReadToolsRow->addWidget(FilterUnresolved);
		// The owner, 2026-12-01, of the Overview's "1 reply to you": "I should
		// be able to click on '1 reply to you' in the overview to see the
		// replies to me in discuss? Although more useful would be unread,
		// unresolved, and unresponded to (by me) replies to me." Discuss's
		// chip for them, after the quick filters, where a count's listing
		// also stands: off until chosen, or until the Overview's count is
		// pressed. It carries the count the Overview shows. It is the band's
		// own item, so a narrow band wraps it onto a row of its own.
		// [[BPR-2471]]. The owner, 2026-12-02: "more commonly what I want to
		// see is all threads i commented on, even if there are no new replies
		// sometimes my comments get outdated because people make changes
		// without posting replies and those are hard to find. Or sometimes I
		// can't recall if I have open questions that havent been addressed."
		// Threads you're in: every thread I posted in, read or not, answered
		// or not, outdated or not. Whether it is resolved is Hide resolved's
		// to say, so the two combine. Before Replies to you, the narrower
		// question of the same person; the band's own item, so it wraps.
		auto* const mine = new discuss_tool{ DiscussControls };
		mine->set_shape(discuss_tool_shape::chip);
		mine->set_glyph(conversation_glyph::you);
		mine->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
		FilterMine = mine;
		FilterMine->setObjectName(QStringLiteral("conversationFilterMine"));
		FilterMine->setText(QStringLiteral("Threads you're in"));
		mine->set_toggle_name(QStringLiteral("Threads you're in"));
		mine->set_toggle_tip(QStringLiteral("Only threads you have commented in, outdated and resolved ones included"));
		FilterMine->setCheckable(true);
		FilterMine->setFocusPolicy(Qt::StrongFocus);
		FilterMine->hide();
		DiscussFlow->addWidget(FilterMine);
		auto* const replies = new discuss_tool{ DiscussControls };
		replies->set_shape(discuss_tool_shape::chip);
		replies->set_glyph(conversation_glyph::reply);
		replies->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
		FilterReplies = replies;
		FilterReplies->setObjectName(QStringLiteral("conversationFilterReplies"));
		FilterReplies->setText(QStringLiteral("Replies to you"));
		replies->set_toggle_name(QStringLiteral("Replies to you"));
		replies->set_toggle_tip(QStringLiteral("Only unresolved threads with a new reply to you that you have not answered"));
		FilterReplies->setCheckable(true);
		FilterReplies->setFocusPolicy(Qt::StrongFocus);
		FilterReplies->hide();
		DiscussFlow->addWidget(FilterReplies);
		// [[BPR-2171]]. The owner, 2026-11-13: "treating bot comments
		// differently should be a quick filter at the top not always true".
		// Beside Hide resolved, in Discuss, off until chosen.
		auto* const bots = new discuss_tool{ DiscussControls };
		bots->set_shape(discuss_tool_shape::chip);
		bots->set_glyph(conversation_glyph::bot);
		bots->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
		FilterBots = bots;
		FilterBots->setObjectName(QStringLiteral("conversationFoldBots"));
		// RFC-BPR-0146: one control for both layouts. Tree leaves out a
		// thread only bots wrote; Cards folds each run of bot comments.
		FilterBots->setText(QStringLiteral("Hide bots"));
		bots->set_toggle_name(QStringLiteral("Hide bots"));
		FilterBots->setAccessibleDescription(QStringLiteral("Tree leaves out threads only bots wrote; Cards folds each run of bot comments to one row"));
		bots->set_toggle_tip(QStringLiteral("Hide bots: Tree leaves out threads only bots wrote, and Cards folds each run of bot comments to one row. A bot is a GitHub App, or an author you marked as one in this repository"));
		FilterBots->setCheckable(true);
		FilterBots->setFocusPolicy(Qt::StrongFocus);
		FilterBots->hide();
		DiscussFlow->addWidget(FilterBots);
		connect(ClearFilters, &QToolButton::clicked, this, [this] {
			// [[BPR-1808]]. Overview's Comments has no scope: Review's stays.
			if (Conversation) {
				clear_conversation_filters();
				return;
			}
			ScopeWholePr->setChecked(true);
			FilterUnread->setChecked(false);
			FilterUnresolved->setChecked(false);
			FilterReplies->setChecked(false);
			FilterMine->setChecked(false);
			FilterBots->setChecked(false);
			clear_listing();
			// Owner amendment, 2026-12-09: Find, Label and Show are on this
			// bar too, so Clear clears them.
			if (DiscussClearExtras) {
				DiscussClearExtras();
			}
			tell_filter_choice();
		});
		// [[BPR-1089]]. An Overview count's drill-down: a pill with the count's
		// own mark, its caption and a × that shows every conversation again.
		ListingRow = new discuss_pill{ DiscussControls };
		ListingRow->setObjectName(QStringLiteral("conversationListingRow"));
		auto* const listingLayout = new QHBoxLayout{ ListingRow };
		listingLayout->setContentsMargins(8, 0, 4, 0);
		listingLayout->setSpacing(6);
		ListingMark = new QLabel{ ListingRow };
		ListingMark->setObjectName(QStringLiteral("conversationListingMark"));
		ListingCaption = new eliding_caption{ ListingRow };
		ListingCaption->setObjectName(QStringLiteral("conversationListingCaption"));
		// One line at its own width, so × follows the words; it may shrink
		// in a narrow panel rather than widen it.
		ListingCaption->setMinimumWidth(1);
		detail::set_plain_text_label(ListingCaption);
		auto* const clearListing = new discuss_tool{ ListingRow };
		clearListing->set_shape(discuss_tool_shape::bare);
		clearListing->set_glyph(conversation_glyph::dismiss);
		ClearListing = clearListing;
		ClearListing->setObjectName(QStringLiteral("conversationClearListing"));
		ClearListing->setText(QStringLiteral("×"));
		ClearListing->setToolTip(QStringLiteral("Show every thread"));
		ClearListing->setAccessibleName(QStringLiteral("Show every thread"));
		ClearListing->setFocusPolicy(Qt::StrongFocus);
		listingLayout->addWidget(ListingMark);
		listingLayout->addWidget(ListingCaption);
		listingLayout->addWidget(ClearListing);
		DiscussFlow->addWidget(ListingRow);
		ListingRow->hide();
		DiscussFlow->addWidget(ClearFilters);
		connect(ClearListing, &QToolButton::clicked, this, [this] { clear_listing(); });

		// The counts at the right end of the band; Clear filters stands with
		// the filters it clears ([[BPR-2577]]).
		DiscussSummary = new discuss_counts{ DiscussControls };
		DiscussSummary->setObjectName(QStringLiteral("conversationDiscussSummary"));
		DiscussSummary->setAccessibleName(QStringLiteral("Threads summary"));
		DiscussFlow->add_trailing(DiscussSummary);
		column->addWidget(DiscussControls);
		DiscussColumn = column;

		// [[BPR-1808]]. Overview's Comments filtered to nothing: why, and the
		// one click that shows the whole conversation again.
		ConversationEmpty = new QWidget{ loaded };
		ConversationEmpty->setObjectName(QStringLiteral("conversationFilteredEmpty"));
		auto* const emptyColumn = new QVBoxLayout{ ConversationEmpty };
		emptyColumn->setContentsMargins(16, 18, 16, 18);
		emptyColumn->setSpacing(4);
		ConversationEmptyTitle = new QLabel{ ConversationEmpty };
		ConversationEmptyTitle->setObjectName(QStringLiteral("conversationFilteredEmptyTitle"));
		auto titleFont = ConversationEmptyTitle->font();
		titleFont.setWeight(QFont::DemiBold);
		ConversationEmptyTitle->setFont(titleFont);
		detail::set_plain_text_label(ConversationEmptyTitle);
		ConversationEmptyDetail = new QLabel{ ConversationEmpty };
		ConversationEmptyDetail->setObjectName(QStringLiteral("conversationFilteredEmptyDetail"));
		ConversationEmptyDetail->setWordWrap(true);
		ConversationEmptyDetail->setForegroundRole(QPalette::PlaceholderText);
		detail::set_plain_text_label(ConversationEmptyDetail);
		ConversationEmptyClear = new QPushButton{ QStringLiteral("Clear filters"), ConversationEmpty };
		ConversationEmptyClear->setObjectName(QStringLiteral("conversationFilteredEmptyClear"));
		ConversationEmptyClear->setAccessibleDescription(QStringLiteral("Turns off Only new and Hide resolved and shows all comments"));
		ConversationEmptyClear->setFocusPolicy(Qt::StrongFocus);
		emptyColumn->addWidget(ConversationEmptyTitle);
		emptyColumn->addWidget(ConversationEmptyDetail);
		emptyColumn->addSpacing(6);
		emptyColumn->addWidget(ConversationEmptyClear, 0, Qt::AlignLeft);
		emptyColumn->addStretch(1);
		ConversationEmpty->hide();
		column->addWidget(ConversationEmpty, 1);

		Cards = new conversation_cards_view{ loaded };
		Cards->setMinimumHeight(fontMetrics().lineSpacing() * 6);
		column->addWidget(Cards, 1);
		connect(ConversationEmptyClear, &QPushButton::clicked, this, [this] {
			clear_conversation_filters();
			Cards->setFocus(Qt::OtherFocusReason);
		});
		// [[BPR-1740]]. The notice's words, and the one click a refusal
		// can offer after them.
		NoticeRow = new QWidget{ loaded };
		NoticeRow->setObjectName(QStringLiteral("conversationNoticeRow"));
		auto* const noticeLayout = new QHBoxLayout{ NoticeRow };
		noticeLayout->setContentsMargins(0, 0, 8, 0);
		noticeLayout->setSpacing(6);
		Notice = new QLabel{ NoticeRow };
		Notice->setObjectName(QStringLiteral("conversationNotice"));
		Notice->setAccessibleName(QStringLiteral("Thread notice"));
		Notice->setWordWrap(true);
		Notice->setContentsMargins(8, 4, 8, 4);
		Notice->hide();
		noticeLayout->addWidget(Notice, 1);
		auto* const noticeAction = new discuss_tool{ NoticeRow };
		noticeAction->set_shape(discuss_tool_shape::chip);
		noticeAction->setToolButtonStyle(Qt::ToolButtonTextOnly);
		NoticeAction = noticeAction;
		NoticeAction->setObjectName(QStringLiteral("conversationNoticeAction"));
		NoticeAction->setFocusPolicy(Qt::StrongFocus);
		NoticeAction->hide();
		noticeLayout->addWidget(NoticeAction, 0, Qt::AlignVCenter);
		connect(NoticeAction, &QToolButton::clicked, this, [this] {
			const auto dispatch = NoticeDispatch;
			if (dispatch) {
				dispatch();
			}
		});
		NoticeRow->hide();
		column->addWidget(NoticeRow);
		Stack->addWidget(loaded);
		// Beside a report, in Review: no file's comments, and why.
		auto* const beside = new QWidget{ Stack };
		beside->setObjectName(QStringLiteral("githubConversationBesideReport"));
		auto* const besideColumn = new QVBoxLayout{ beside };
		besideColumn->setContentsMargins(12, 12, 12, 12);
		BesideReportLabel = new QLabel{ tr("A report is in front. A file's comments show here when its tab is."), beside };
		BesideReportLabel->setObjectName(QStringLiteral("commentsBesideReport"));
		BesideReportLabel->setWordWrap(true);
		detail::set_plain_text_label(BesideReportLabel);
		besideColumn->addWidget(BesideReportLabel);
		besideColumn->addStretch(1);
		Stack->addWidget(beside);
		layout->addWidget(Stack, 1);

		// [[BPR-1781]]. Under the pull request's conversation on Overview, a
		// new comment of its own: written here, saved privately as a reply
		// is, and posted only by Send.
		NewComment = new QWidget{ this };
		NewComment->setObjectName(QStringLiteral("conversationNewComment"));
		NewComment->setAccessibleName(QStringLiteral("New comment on the pull request"));
		NewComment->setAutoFillBackground(true);
		NewComment->setBackgroundRole(QPalette::Base);
		auto* const composer = new QVBoxLayout{ NewComment };
		composer->setContentsMargins(12, 8, 12, 10);
		composer->setSpacing(6);
		NewCommentEdit = new QPlainTextEdit{ NewComment };
		NewCommentEdit->setObjectName(QStringLiteral("conversationNewCommentEditor"));
		NewCommentEdit->setAccessibleName(QStringLiteral("New comment"));
		NewCommentEdit->setPlaceholderText(QStringLiteral("Comment on the pull request…"));
		NewCommentEdit->setTabChangesFocus(true);
		NewCommentEdit->setFixedHeight(fontMetrics().lineSpacing() * 4 + 12);
		composer->addWidget(NewCommentEdit);
		auto* const foot = new QHBoxLayout{ };
		foot->setContentsMargins(0, 0, 0, 0);
		foot->setSpacing(8);
		NewCommentStatus = new QLabel{ NewComment };
		NewCommentStatus->setObjectName(QStringLiteral("conversationNewCommentStatus"));
		NewCommentStatus->setWordWrap(true);
		NewCommentStatus->setForegroundRole(QPalette::PlaceholderText);
		NewCommentStatus->setText(QStringLiteral("Nothing is posted until you press Comment."));
		detail::set_plain_text_label(NewCommentStatus);
		foot->addWidget(NewCommentStatus, 1);
		NewCommentSend = new QPushButton{ QStringLiteral("Comment"), NewComment };
		NewCommentSend->setObjectName(QStringLiteral("conversationNewCommentSend"));
		NewCommentSend->setToolTip(QStringLiteral("Post this comment to the pull request"));
		NewCommentSend->setEnabled(false);
		foot->addWidget(NewCommentSend, 0, Qt::AlignTop);
		composer->addLayout(foot);
		NewComment->hide();
		layout->addWidget(NewComment);
		connect(NewCommentEdit, &QPlainTextEdit::textChanged, this, [this] {
			if (NewCommentApplying || !NewCommentDispatch) {
				return;
			}
			const auto text = NewCommentEdit->toPlainText();
			NewCommentSent  = false;
			// Opened only once the host presents it: an open asked while
			// another draft is being sent is asked again.
			if (!NewCommentOpened) {
				NewCommentDispatch(core::conversation_reply_action::open, text);
			}
			NewCommentDispatch(core::conversation_reply_action::edit, text);
		});
		connect(NewCommentSend, &QPushButton::clicked, this, [this] {
			if (!NewCommentDispatch || !NewCommentOpened) {
				return;
			}
			NewCommentSent = true;
			NewCommentDispatch(core::conversation_reply_action::send, NewCommentEdit->toPlainText());
		});

		const auto filtersChanged = [this] {
			if (Discuss && DiscussFiltersChanged) {
				DiscussFiltersChanged();
			}
		};
		connect(FilterUnread, &QToolButton::toggled, this, [this, filtersChanged](bool) {
			apply_filters();
			filtersChanged();
		});
		connect(FilterUnresolved, &QToolButton::toggled, this, [this, filtersChanged](bool) {
			apply_filters();
			filtersChanged();
		});
		connect(FilterReplies, &QToolButton::toggled, this, [this, filtersChanged](bool) {
			apply_filters();
			filtersChanged();
		});
		connect(FilterMine, &QToolButton::toggled, this, [this, filtersChanged](bool) {
			apply_filters();
			filtersChanged();
		});
		connect(FilterBots, &QToolButton::toggled, this, [this](bool) { apply_filters(); });
		// [[BPR-1844]]. `clicked` is a press or a key, never a `setChecked`:
		// only the reviewer's own change is told, and so remembered.
		connect(FilterUnread, &QToolButton::clicked, this, [this] { tell_filter_choice(); });
		connect(FilterUnresolved, &QToolButton::clicked, this, [this] { tell_filter_choice(); });
		// [[BPR-2492]]. Fold bots is remembered as they are (owner,
		// 2026-12-03: "same as all other filter options").
		connect(FilterBots, &QToolButton::clicked, this, [this] { tell_filter_choice(); });
		// [[BPR-2494]]. And so are Replies to you and Threads you're in.
		connect(FilterReplies, &QToolButton::clicked, this, [this] { tell_filter_choice(); });
		connect(FilterMine, &QToolButton::clicked, this, [this] { tell_filter_choice(); });
		// The notes laid out anew may hold my draft where the snapshot has
		// nothing: the page follows them once the pull request is adopted.
		Cards->set_layout_observer([this] {
			align_band();
			if (Adopted) {
				show_loaded_page();
			} else {
				refresh_summary();
			}
		});
		connect(ScopeThisFile, &QToolButton::toggled, this, [this, filtersChanged](const bool aChecked) {
			// The file is chosen beside the toggle, while it is on.
			DiscussFileChoice->setVisible(aChecked);
			if (aChecked) {
				ScopeWholePr->setChecked(false);
				Cards->set_scope(discuss_not_on_a_file() ? cards_scope::whole_pull_request : cards_scope::this_file);
				filtersChanged();
			} else {
				// [[BPR-2171]]. Off is the whole pull request.
				ScopeWholePr->setChecked(true);
			}
			// RFC-BPR-0146 ([[BPR-2578]]). Not on a file is a filter on Cards'
			// list, on or off with File.
			apply_filters();
		});
		connect(ScopeWholePr, &QToolButton::toggled, this, [this](const bool aChecked) {
			if (aChecked) {
				ScopeThisFile->setChecked(false);
				Cards->set_scope(cards_scope::whole_pull_request);
			}
			if (DiscussFilterObserver) {
				DiscussFilterObserver();
			}
		});
		Cards->set_thread_dispatch([this](const std::string& aIdentity, bool) {
			auto target = Model->index_for_id(aIdentity);
			if (!target.isValid() && AnchorLine.has_value()) {
				// The selection authority holds only the selected line's
				// threads; a thread on another line widens it to the file.
				AnchorLine.reset();
				refresh_projection();
				target = Model->index_for_id(aIdentity);
			}
			if (target.isValid()) {
				choose(target);
			}
		});

		// The selection authority. It is never shown: the notes are what the
		// reviewer reads and chooses with, and they move this current index.
		View = new QTreeView{ this };
		View->setObjectName(QStringLiteral("githubConversationView"));
		View->setAccessibleName(QStringLiteral("Selected thread"));
		View->setModel(Model);
		View->setSelectionBehavior(QAbstractItemView::SelectRows);
		View->setSelectionMode(QAbstractItemView::SingleSelection);
		View->setEditTriggers(QAbstractItemView::NoEditTriggers);
		View->setHeaderHidden(true);
		View->setFocusPolicy(Qt::NoFocus);
		View->hide();
		connect(
			View->selectionModel(),
			&QItemSelectionModel::currentChanged,
			this,
			[this](const QModelIndex&) {
				// Only the panel's own restores are silent, so a change heard
				// here is never the default row.
				DefaultCurrent = false;
				synchronize_current();
			});
		arrange_filters();
		// The band's order is its reading order: scope, file, filters, the
		// drill-down's ×, Clear, then the conversations. Moving the filters
		// between the band and the tab row keeps it.
		const auto order = std::array<QWidget*, 12>{ ScopeWholePr, ScopeThisFile, DiscussFileChoice, FilterUnread, FilterUnresolved, FilterBots, FilterMine, FilterReplies, ClearListing, ClearFilters, ConversationEmptyClear, Cards };
		for (auto index = std::size_t{ 1U }; index < order.size(); ++index) {
			setTabOrder(order[index - 1U], order[index]);
		}
	}

	void github_conversation_panel::set_new_comment_offered(const bool aOffered)
	{
		NewComment->setVisible(aOffered);
	}

	void github_conversation_panel::set_new_comment_dispatch(new_comment_dispatch aDispatch)
	{
		NewCommentDispatch = std::move(aDispatch);
		NewCommentEdit->setReadOnly(!NewCommentDispatch);
		if (!NewCommentDispatch) {
			NewCommentStatus->setText(QStringLiteral("Comments are unavailable for this connection."));
		}
	}

	void github_conversation_panel::present_new_comment(const std::optional<thread_reply_presentation>& aDraft)
	{
		if (!aDraft || aDraft->Thread != core::new_pull_request_comment) {
			// Another draft is open, or the open one ended. After Send, the
			// end is the comment posted: the composer starts again empty.
			if (!aDraft && NewCommentSent) {
				NewCommentSent     = false;
				NewCommentOpened   = false;
				NewCommentApplying = true;
				NewCommentEdit->clear();
				NewCommentApplying = false;
				NewCommentSend->setEnabled(false);
				NewCommentStatus->setText(QStringLiteral("Comment posted."));
			} else if (aDraft) {
				// The host now keeps another draft open; this one is saved,
				// and is opened again when it is written in.
				NewCommentOpened = false;
			} else if (!NewCommentOpened && NewCommentDispatch && !NewCommentEdit->toPlainText().isEmpty()) {
				// Another draft's send ended while words waited here: they
				// are opened and kept now.
				const auto text = NewCommentEdit->toPlainText();
				NewCommentDispatch(core::conversation_reply_action::open, text);
				NewCommentDispatch(core::conversation_reply_action::edit, text);
			}
			return;
		}
		NewCommentOpened = true;
		if (NewCommentEdit->toPlainText() != aDraft->Body) {
			NewCommentApplying = true;
			NewCommentEdit->setPlainText(aDraft->Body);
			NewCommentApplying = false;
		}
		NewCommentEdit->setReadOnly(!aDraft->Editable);
		NewCommentSend->setEnabled(aDraft->Publishable);
		NewCommentStatus->setText(aDraft->Notice.isEmpty() ? QStringLiteral("Nothing is posted until you press Comment.") : aDraft->Notice);
	}

	void github_conversation_panel::apply_filters()
	{
		auto filters           = discuss_filters{ };
		filters.UnreadOnly     = FilterUnread->isChecked();
		filters.UnresolvedOnly = FilterUnresolved->isChecked();
		filters.Listed         = Listing;
		filters.RepliesToMe    = Discuss && FilterReplies != nullptr && FilterReplies->isChecked();
		filters.Mine           = Discuss && FilterMine != nullptr && FilterMine->isChecked();
		filters.FoldBots       = Discuss && FilterBots != nullptr && FilterBots->isChecked();
		filters.Found          = Discuss ? Found : std::nullopt;
		filters.NotOnAFile     = Discuss && discuss_not_on_a_file();
		Cards->set_filters(std::move(filters));
		arrange_bar();
		if (DiscussFilterObserver) {
			DiscussFilterObserver();
		}
	}

	void github_conversation_panel::set_discuss_bar_extras(QWidget* const aFind, QWidget* const aLabel, QWidget* const aShow)
	{
		// [[BPR-2577]]. Find leads; Label and Show are two of the faces the
		// quick filters arrange.
		DiscussFlow->set_lead(aFind);
		DiscussFlow->insert_widget(DiscussFlow->indexOf(FiltersButton), aLabel);
		DiscussFlow->insert_widget(DiscussFlow->indexOf(FiltersButton), aShow);
		BarExtras = { aFind, aLabel, aShow };
		aFind->setVisible(Discuss && !Conversation);
		arrange_bar();
	}

	void github_conversation_panel::restore_discuss_bar()
	{
		if (DiscussColumn != nullptr && DiscussControls->parentWidget() != DiscussColumn->parentWidget()) {
			DiscussColumn->insertWidget(0, DiscussControls);
			DiscussControls->setVisible(Discuss);
		}
	}

	auto github_conversation_panel::discuss_file_path() const -> std::optional<QString>
	{
		if (!Discuss || !ScopeThisFile->isChecked() || DiscussFileChoice->currentText().isEmpty()) {
			return std::nullopt;
		}
		return discuss_not_on_a_file() ? QString{ } : DiscussFileChoice->currentText();
	}

	auto github_conversation_panel::discuss_not_on_a_file() const -> bool
	{
		return ScopeThisFile->isChecked() && DiscussFileChoice->currentIndex() >= 0 && DiscussFileChoice->currentData().toBool();
	}

	auto github_conversation_panel::discuss_within() const -> std::optional<std::set<std::string>>
	{
		const auto mine    = Discuss && FilterMine->isChecked();
		const auto replies = Discuss && FilterReplies->isChecked();
		if (!mine && !replies && !Listing) {
			return std::nullopt;
		}
		auto within = std::set<std::string>{ };
		for (const auto& node : Cards->retained()) {
			if (node.ParentId.has_value() || node.Deleted) {
				continue;
			}
			if ((mine && !Cards->posted_in(node.Id)) || (replies && Cards->replies_to_me_in(node.Id) == 0U) || (Listing && !Listing->contains(node.Id))) {
				continue;
			}
			within.insert(node.Id);
		}
		return within;
	}

	void github_conversation_panel::set_found(std::optional<std::set<std::string>> aFound)
	{
		if (Found == aFound) {
			return;
		}
		Found = std::move(aFound);
		apply_filters();
	}

	void github_conversation_panel::set_discuss_clear_extras(std::function<void()> aClear)
	{
		DiscussClearExtras = std::move(aClear);
	}

	void github_conversation_panel::set_discuss_filter_observer(std::function<void()> aObserver)
	{
		DiscussFilterObserver = std::move(aObserver);
	}

	void github_conversation_panel::list_conversations(std::vector<std::string> aConversations, const QString& aCaption, const QString& aDescription, const QPixmap& aMark)
	{
		// The whole pull request, nothing else filtered: exactly the list.
		{
			const QSignalBlocker unread{ FilterUnread };
			const QSignalBlocker unresolved{ FilterUnresolved };
			const QSignalBlocker replies{ FilterReplies };
			const QSignalBlocker mine{ FilterMine };
			FilterUnread->setChecked(false);
			FilterUnresolved->setChecked(false);
			FilterReplies->setChecked(false);
			FilterMine->setChecked(false);
		}
		ScopeWholePr->setChecked(true);
		Listing = std::set<std::string>{ std::make_move_iterator(aConversations.begin()), std::make_move_iterator(aConversations.end()) };
		ListingMark->setPixmap(aMark);
		ListingMark->setVisible(!aMark.isNull());
		ListingCaption->setText(aCaption);
		ListingCaption->setAccessibleName(aCaption);
		ListingCaption->setAccessibleDescription(aDescription);
		ListingCaption->setToolTip(aDescription);
		ListingRow->show();
		apply_filters();
	}

	void github_conversation_panel::clear_listing()
	{
		if (!Listing) {
			return;
		}
		Listing.reset();
		ListingRow->hide();
		apply_filters();
		if (ListingCleared) {
			ListingCleared();
		}
	}

	auto github_conversation_panel::listing() const noexcept -> const std::optional<std::set<std::string>>&
	{
		return Listing;
	}

	auto github_conversation_panel::listing_caption() const noexcept -> QLabel*
	{
		return ListingCaption;
	}

	auto github_conversation_panel::clear_listing_button() const noexcept -> QToolButton*
	{
		return ClearListing;
	}

	void github_conversation_panel::set_listing_cleared(std::function<void()> aCleared)
	{
		ListingCleared = std::move(aCleared);
	}

	auto github_conversation_panel::discuss_view() const -> discuss_view_state
	{
		auto view    = discuss_view_state{ };
		view.Listing = Listing;
		if (Discuss) {
			view.Scope        = Cards->scope();
			view.File         = DiscussFile;
			view.OnlyNew      = FilterUnread->isChecked();
			view.HideResolved = FilterUnresolved->isChecked();
			view.RepliesToMe  = FilterReplies->isChecked();
			view.Mine         = FilterMine->isChecked();
		} else if (DiscussInitialized) {
			// What `set_discuss` restores on the way back.
			view.Scope        = DiscussScope;
			view.File         = DiscussFile;
			view.OnlyNew      = DiscussFilters.UnreadOnly;
			view.HideResolved = DiscussFilters.UnresolvedOnly;
			view.RepliesToMe  = DiscussFilters.RepliesToMe;
			view.Mine         = DiscussFilters.Mine;
		}
		return view;
	}

	void github_conversation_panel::add_discuss_control(QWidget* const aWidget)
	{
		LayoutControl = aWidget;
		DiscussFlow->set_corner(aWidget);
		aWidget->setVisible(Discuss && !Conversation);
	}

	void github_conversation_panel::clear_discuss_filters(const bool aScope, const bool aOnlyNew, const bool aHideResolved, const bool aListing, const bool aRepliesToMe, const bool aMine)
	{
		if (!Discuss) {
			return;
		}
		// Each change is the window's, not the reviewer's.
		auto changed = std::exchange(DiscussFiltersChanged, { });
		if (aScope) {
			ScopeWholePr->setChecked(true);
		}
		if (aOnlyNew) {
			FilterUnread->setChecked(false);
		}
		if (aHideResolved) {
			FilterUnresolved->setChecked(false);
		}
		if (aListing) {
			clear_listing();
		}
		if (aRepliesToMe) {
			FilterReplies->setChecked(false);
		}
		if (aMine) {
			FilterMine->setChecked(false);
		}
		DiscussFiltersChanged = std::move(changed);
	}

	auto github_conversation_panel::filter_replies_button() const noexcept -> QToolButton* { return FilterReplies; }

	auto github_conversation_panel::filter_mine_button() const noexcept -> QToolButton* { return FilterMine; }

	void github_conversation_panel::show_replies_to_me()
	{
		if (!Discuss) {
			return;
		}
		// The window's change, not the reviewer's. Only new and Hide resolved
		// stay as they are: a reply that waits is new and its thread is not
		// resolved, so neither can hide one. [[BPR-2471]]. Threads you're in
		// could: a reply that mentions me may wait where I never posted.
		auto changed = std::exchange(DiscussFiltersChanged, { });
		ScopeWholePr->setChecked(true);
		clear_listing();
		FilterMine->setChecked(false);
		FilterReplies->setChecked(true);
		DiscussFiltersChanged = std::move(changed);
	}

	void github_conversation_panel::set_replies_to_me_observer(std::function<void()> aObserver)
	{
		RepliesObserver = std::move(aObserver);
	}

	void github_conversation_panel::present_replies_to_me()
	{
		// The count the Overview shows, on the chip that lists them.
		const auto& waiting = Cards->replies_to_me();
		auto* const chip    = static_cast<discuss_tool*>(FilterReplies);
		chip->set_new_ink(Cards->accent());
		chip->set_count(waiting.Replies > 0U ? QString::number(waiting.Replies) : QString{ }, true);
		const auto threads = waiting.Conversations == 1U ? QStringLiteral("1 thread") : QStringLiteral("%1 threads").arg(waiting.Conversations);
		FilterReplies->setAccessibleDescription(
			waiting.Replies == 0U       ? QStringLiteral("No new reply to you is waiting. Shows only unresolved threads with a new reply to you that you have not answered")
				: waiting.Replies == 1U ? QStringLiteral("1 new reply to you is waiting. Shows only its thread")
										: QStringLiteral("%1 new replies to you are waiting in %2. Shows only those threads").arg(waiting.Replies).arg(threads));
		// [[BPR-2471]]. Threads you're in carries no count on its face: the
		// list is the answer. Its description says how many, and how many
		// are still open.
		const auto in   = Cards->posted_in_count();
		const auto open = Cards->posted_in_unresolved_count();
		FilterMine->setAccessibleDescription(
			in == 0U ? QStringLiteral("You have not commented in any thread of this pull request. Shows only threads you have commented in")
					 : QStringLiteral("You have commented in %1, %2 not resolved. Shows only those threads, outdated and resolved ones included")
						   .arg(in == 1U ? QStringLiteral("1 thread") : QStringLiteral("%1 threads").arg(in))
						   .arg(open));
		// Told each time, changed or not: whoever shows the count may have
		// let go of it (the Overview does when its pull request is closed).
		if (RepliesObserver) {
			RepliesObserver();
		}
	}

	auto github_conversation_panel::fold_bots_button() const noexcept -> QToolButton* { return FilterBots; }

	auto github_conversation_panel::only_this_file_button() const noexcept -> QToolButton* { return ScopeThisFile; }

	auto github_conversation_panel::discuss_files() const -> std::vector<QString>
	{
		if (ScopeThisFile->isChecked()) {
			auto files = std::vector<QString>{ };
			for (auto at = 0; at < DiscussFileChoice->count(); ++at) {
				if (!DiscussFileChoice->itemData(at).toBool()) {
					files.push_back(DiscussFileChoice->itemText(at));
				}
			}
			return files;
		}
		return Cards->listed_files();
	}

	auto github_conversation_panel::discuss_file_at() const -> std::optional<std::size_t>
	{
		if (ScopeThisFile->isChecked()) {
			// Not on a file comes after every file, and is not one.
			return DiscussFileChoice->currentIndex() < 0 || discuss_not_on_a_file() ? std::nullopt : std::optional{ static_cast<std::size_t>(DiscussFileChoice->currentIndex()) };
		}
		const auto files   = Cards->listed_files();
		const auto current = Cards->current_file();
		const auto found   = current.has_value() ? std::ranges::find(files, *current) : files.end();
		return found == files.end() ? std::nullopt : std::optional{ static_cast<std::size_t>(found - files.begin()) };
	}

	auto github_conversation_panel::step_discuss_file(const bool aForward) -> bool
	{
		const auto files = discuss_files();
		const auto at    = discuss_file_at();
		const auto next  = core::step_discuss_file(files.size(), at, aForward);
		if (!next.has_value() || next == at) {
			return false;
		}
		if (ScopeThisFile->isChecked()) {
			DiscussFileChoice->setCurrentIndex(static_cast<int>(*next));
			return true;
		}
		return Cards->show_file(files[*next]);
	}

	void github_conversation_panel::align_band()
	{
		// RFC-BPR-0146 ([[BPR-2576]]). In Discuss the band is the page's bar,
		// on the frame List's bar has: it spans the page, so no chip on it
		// moves when the layout, the column or a filter changes ([[BPR-2171]],
		// owner, ac5-only-this-file). Elsewhere the band keeps its own margins.
		if (DiscussFlow == nullptr) {
			return;
		}
		const auto page    = Discuss && !Conversation;
		const auto left    = page ? discuss_page::bar_side : 12;
		const auto right   = page ? discuss_page::bar_side : 16;
		const auto margins = DiscussFlow->contentsMargins();
		if (margins.left() != left || margins.right() != right) {
			DiscussFlow->setContentsMargins(left, discuss_page::bar_edge, right, discuss_page::bar_edge);
		}
		// The layout switch is the page's: Overview's Comments has no layouts.
		if (LayoutControl != nullptr) {
			LayoutControl->setVisible(page);
		}
		if (!BarExtras.empty() && BarExtras.front() != nullptr) {
			BarExtras.front()->setVisible(page);
		}
		arrange_bar();
	}

	void github_conversation_panel::set_discuss_filters_changed(std::function<void()> aChanged)
	{
		DiscussFiltersChanged = std::move(aChanged);
	}

	void github_conversation_panel::arrange_filters()
	{
		// Beside the code: two icons with tooltips. In Discuss: Threads'
		// two chips, in its band ([[BPR-1337]]).
		// [[BPR-1808]]. Overview's Comments shows them as Discuss's chips.
		// RFC-BPR-0146 ([[BPR-2577]]): on Discuss's bar each quick filter
		// keeps its words, as Replies to you and Threads you're in do.
		const auto icons = !Discuss && !Conversation;
		const auto words = Discuss && !Conversation;
		for (auto* const button : { FilterUnread, FilterUnresolved }) {
			auto* const tool = static_cast<discuss_tool*>(button);
			tool->set_shape(icons ? discuss_tool_shape::native : discuss_tool_shape::chip);
			tool->setToolButtonStyle(words ? Qt::ToolButtonTextBesideIcon : Qt::ToolButtonIconOnly);
			tool->setAutoRaise(icons);
			tool->setIconSize(QSize{ 16, 16 });
		}
		FilterUnread->setIcon(icons ? conversation_icon(conversation_glyph::only_new, palette()) : QIcon{ });
		FilterUnresolved->setIcon(icons ? conversation_icon(conversation_glyph::hide_resolved, palette()) : QIcon{ });
		FilterUnread->setText(QStringLiteral("Only new"));
		FilterUnresolved->setText(QStringLiteral("Hide resolved"));
		// Each tooltip ends saying whether the filter is on, as it changes.
		auto* const unread     = static_cast<discuss_tool*>(FilterUnread);
		auto* const unresolved = static_cast<discuss_tool*>(FilterUnresolved);
		unread->set_toggle_tip(QStringLiteral("Only threads with new replies"));
		unresolved->set_toggle_tip(QStringLiteral("Hide resolved threads"));
		FilterUnread->setAccessibleName(icons ? QStringLiteral("Only new") : QStringLiteral("Unread only"));
		FilterUnresolved->setAccessibleName(icons ? QStringLiteral("Hide resolved") : QStringLiteral("Unresolved only"));
		FilterUnread->setAccessibleDescription(QStringLiteral("Show only threads with a post newer than what you have read"));
		FilterUnresolved->setAccessibleDescription(QStringLiteral("Show only threads that are not resolved"));
		if (Conversation) {
			// The pull request's conversation lists comments, so its words
			// name comments; the names are the chips' own words.
			unread->set_toggle_tip(QStringLiteral("Only comments with new replies"));
			FilterUnread->setAccessibleName(QStringLiteral("Only new"));
			FilterUnread->setAccessibleDescription(QStringLiteral("Show only comments with a post newer than what you have read"));
			FilterUnresolved->setAccessibleName(QStringLiteral("Hide resolved"));
			FilterUnresolved->setAccessibleDescription(QStringLiteral("Hide resolved threads; comments and review summaries stay"));
		}
		// [[BPR-2577]]. On Discuss's page each names whether it is on.
		unread->set_toggle_name(Discuss && !Conversation ? QStringLiteral("Only new") : QString{ });
		unresolved->set_toggle_name(Discuss && !Conversation ? QStringLiteral("Hide resolved") : QString{ });
		const auto inBand = Discuss || Conversation;
		for (auto* const button : { FilterUnread, FilterUnresolved }) {
			const auto here = inBand ? DiscussFlow->indexOf(button) >= 0 : ReadToolsRow->indexOf(button) >= 0;
			if (here) {
				continue;
			}
			if (inBand) {
				ReadToolsRow->removeWidget(button);
				DiscussFlow->insert_widget(DiscussFlow->indexOf(FiltersButton), button);
			} else {
				DiscussFlow->removeWidget(button);
				ReadToolsRow->addWidget(button);
			}
		}
		FilterUnread->show();
		FilterUnresolved->show();
		arrange_bar();
	}

	auto github_conversation_panel::filter_on(const core::discuss_filter aFilter) const -> bool
	{
		switch (aFilter) {
		case core::discuss_filter::only_new:
			return FilterUnread->isChecked();
		case core::discuss_filter::replies_to_you:
			return FilterReplies->isChecked();
		case core::discuss_filter::threads_you_are_in:
			return FilterMine->isChecked();
		case core::discuss_filter::hide_resolved:
			return FilterUnresolved->isChecked();
		case core::discuss_filter::hide_bots:
			return FilterBots->isChecked();
		case core::discuss_filter::label:
			return Extras.Label;
		case core::discuss_filter::show:
			return Extras.Show;
		case core::discuss_filter::file:
			break;
		}
		return ScopeThisFile->isChecked();
	}

	auto github_conversation_panel::face_of(const core::discuss_filter aFilter) const -> QWidget*
	{
		switch (aFilter) {
		case core::discuss_filter::only_new:
			return FilterUnread;
		case core::discuss_filter::replies_to_you:
			return FilterReplies;
		case core::discuss_filter::threads_you_are_in:
			return FilterMine;
		case core::discuss_filter::hide_resolved:
			return FilterUnresolved;
		case core::discuss_filter::hide_bots:
			return FilterBots;
		case core::discuss_filter::label:
			return BarExtras.size() > 1U ? BarExtras[1].data() : nullptr;
		case core::discuss_filter::show:
			return BarExtras.size() > 2U ? BarExtras[2].data() : nullptr;
		case core::discuss_filter::file:
			break;
		}
		return ScopeBox;
	}

	auto github_conversation_panel::pill_text(const core::discuss_filter aFilter) const -> QString
	{
		switch (aFilter) {
		case core::discuss_filter::label:
			return QStringLiteral("Label: %1").arg(Extras.LabelText);
		case core::discuss_filter::show:
			return QStringLiteral("Show: %1").arg(Extras.ShowText);
		case core::discuss_filter::file:
			return DiscussFileChoice->currentText().isEmpty() ? discuss_filter_text(aFilter) : QStringLiteral("File: %1").arg(QFileInfo{ DiscussFileChoice->currentText() }.fileName());
		case core::discuss_filter::only_new:
		case core::discuss_filter::replies_to_you:
		case core::discuss_filter::threads_you_are_in:
		case core::discuss_filter::hide_resolved:
		case core::discuss_filter::hide_bots:
			break;
		}
		return discuss_filter_text(aFilter);
	}

	void github_conversation_panel::arrange_bar()
	{
		if (DiscussFlow == nullptr || FiltersButton == nullptr) {
			return;
		}
		const auto page = Discuss && !Conversation;
		if (!page) {
			// Beside the code and on Overview's Comments: Only new and Hide
			// resolved, as before; no quick filter, menu or pill.
			for (const auto filter : core::every_discuss_filter) {
				Pills[static_cast<std::size_t>(filter)].Pill->hide();
			}
			FiltersButton->hide();
			for (auto* const face : { static_cast<QWidget*>(FilterReplies), static_cast<QWidget*>(FilterMine), static_cast<QWidget*>(FilterBots) }) {
				face->hide();
			}
			for (const auto filter : { core::discuss_filter::label, core::discuss_filter::show }) {
				if (auto* const face = face_of(filter); face != nullptr) {
					face->hide();
				}
			}
			return;
		}
		auto facts = core::discuss_bar_facts{ .Quick = Quick, .On = { }, .Listing = Listing.has_value(), .Finding = Extras.Finding };
		for (const auto filter : core::every_discuss_filter) {
			facts.On[static_cast<std::size_t>(filter)] = filter_on(filter);
		}
		const auto plan = core::plan_discuss_bar(facts);
		Plan            = plan;
		auto order      = std::vector<QWidget*>{ };
		for (const auto filter : core::every_discuss_filter) {
			if (auto* const face = face_of(filter); face != nullptr) {
				face->setVisible(std::ranges::contains(plan.Quick, filter));
			}
		}
		for (const auto filter : plan.Quick) {
			if (auto* const face = face_of(filter); face != nullptr) {
				order.push_back(face);
			}
		}
		order.push_back(FiltersButton);
		FiltersButton->show();
		for (const auto filter : core::every_discuss_filter) {
			const auto& pill  = Pills[static_cast<std::size_t>(filter)];
			const auto  shown = std::ranges::contains(plan.Pills, filter);
			if (shown) {
				const auto text = pill_text(filter);
				pill.Caption->setText(text);
				pill.Pill->setAccessibleName(QStringLiteral("%1, on").arg(text));
				pill.Pill->setToolTip(QStringLiteral("%1 is on").arg(text));
				pill.Off->setAccessibleName(QStringLiteral("Turn off %1").arg(discuss_filter_text(filter)));
				pill.Off->setToolTip(QStringLiteral("Turn off %1").arg(discuss_filter_text(filter)));
				order.push_back(pill.Pill);
			}
			pill.Pill->setVisible(shown);
		}
		order.push_back(ListingRow);
		order.push_back(ClearFilters);
		ClearFilters->setVisible(plan.ClearFilters);
		auto* const filters = static_cast<discuss_tool*>(FiltersButton);
		filters->set_count(plan.Pills.empty() ? QString{ } : QString::number(plan.Pills.size()), false);
		const auto more = plan.Pills.size() == 1U ? QStringLiteral("1 more filter is on") : QStringLiteral("%1 more filters are on").arg(plan.Pills.size());
		FiltersButton->setToolTip(plan.Pills.empty() ? QStringLiteral("Every filter, and which stand on this bar: none other is on") : QStringLiteral("Every filter, and which stand on this bar: %1").arg(more));
		FiltersButton->setAccessibleName(plan.Pills.empty() ? QStringLiteral("Filters, none other on") : QStringLiteral("Filters, %1").arg(more));
		DiscussFlow->set_order(order);
		// The band's reading order is its order on screen.
		auto chain = std::vector<QWidget*>{ };
		if (!BarExtras.empty() && BarExtras.front() != nullptr) {
			chain.push_back(BarExtras.front());
		}
		for (auto* const widget : order) {
			if (widget == ScopeBox) {
				chain.push_back(ScopeThisFile);
				chain.push_back(DiscussFileChoice);
			} else if (widget == ListingRow) {
				chain.push_back(ClearListing);
			} else if (const auto pill = std::ranges::find(Pills, widget, &pill_widgets::Pill); pill != Pills.end()) {
				chain.push_back(pill->Off);
			} else {
				chain.push_back(widget);
			}
		}
		for (std::size_t index = 1U; index < chain.size(); ++index) {
			setTabOrder(chain[index - 1U], chain[index]);
		}
	}

	void github_conversation_panel::turn_off(const core::discuss_filter aFilter)
	{
		switch (aFilter) {
		case core::discuss_filter::only_new:
		case core::discuss_filter::replies_to_you:
		case core::discuss_filter::threads_you_are_in:
		case core::discuss_filter::hide_resolved:
		case core::discuss_filter::hide_bots:
			// As a press on the chip: the reviewer's change, remembered.
			if (auto* const face = static_cast<QToolButton*>(face_of(aFilter)); face->isChecked()) {
				face->click();
			}
			return;
		case core::discuss_filter::file:
			if (ScopeThisFile->isChecked()) {
				ScopeThisFile->click();
			}
			return;
		case core::discuss_filter::label:
		case core::discuss_filter::show:
			break;
		}
		if (DiscussExtraClear) {
			DiscussExtraClear(aFilter);
		}
	}

	void github_conversation_panel::set_quick_filters(const core::discuss_quick_filters& aQuick)
	{
		if (!core::valid(aQuick) || aQuick == Quick) {
			return;
		}
		Quick = aQuick;
		arrange_bar();
		if (FiltersMenu != nullptr) {
			for (const auto filter : core::every_discuss_filter) {
				if (FiltersMenu->pinned(filter) != core::is_quick(Quick, filter)) {
					FiltersMenu->close();
					break;
				}
			}
		}
	}

	auto github_conversation_panel::quick_filters() const noexcept -> const core::discuss_quick_filters&
	{
		return Quick;
	}

	void github_conversation_panel::set_quick_filters_dispatch(std::function<void(const core::discuss_quick_filters&)> aDispatch)
	{
		QuickFiltersDispatch = std::move(aDispatch);
	}

	void github_conversation_panel::set_edit_quick_filters(std::function<void()> aEdit)
	{
		EditQuickFilters = std::move(aEdit);
	}

	void github_conversation_panel::present_discuss_extras(const discuss_extras& aExtras)
	{
		if (aExtras == Extras) {
			return;
		}
		Extras = aExtras;
		arrange_bar();
	}

	void github_conversation_panel::set_discuss_extra_menus(std::function<void(core::discuss_filter, QMenu&)> aFill)
	{
		DiscussExtraMenus = std::move(aFill);
	}

	void github_conversation_panel::set_discuss_extra_clear(std::function<void(core::discuss_filter)> aClear)
	{
		DiscussExtraClear = std::move(aClear);
	}

	auto github_conversation_panel::filters_button() const noexcept -> QToolButton*
	{
		return FiltersButton;
	}

	auto github_conversation_panel::filters_menu() const noexcept -> QMenu*
	{
		return FiltersMenu;
	}

	auto github_conversation_panel::filters_menu_pin(const core::discuss_filter aFilter) const -> QRect
	{
		return FiltersMenu == nullptr ? QRect{ } : FiltersMenu->pin_rect(FiltersMenu->pin_action(aFilter));
	}

	auto github_conversation_panel::filter_pill(const core::discuss_filter aFilter) const noexcept -> QWidget*
	{
		return Pills[static_cast<std::size_t>(aFilter)].Pill;
	}

	auto github_conversation_panel::filter_pill_off(const core::discuss_filter aFilter) const noexcept -> QToolButton*
	{
		return Pills[static_cast<std::size_t>(aFilter)].Off;
	}

	auto github_conversation_panel::bar_plan() const noexcept -> const core::discuss_bar_plan&
	{
		return Plan;
	}

	auto github_conversation_panel::bar_rows() const noexcept -> int
	{
		return DiscussFlow->rows();
	}

	void github_conversation_panel::open_filters_menu()
	{
		if (FiltersMenu != nullptr) {
			FiltersMenu->close();
		}
		auto* const menu = new discuss_filters_menu{ this };
		FiltersMenu      = menu;
		menu->setObjectName(QStringLiteral("conversationFiltersMenu"));
		menu->setAttribute(Qt::WA_DeleteOnClose, true);
		const auto toggle = [this, menu](const core::discuss_filter aFilter) {
			auto* const face   = static_cast<discuss_tool*>(face_of(aFilter));
			const auto  count  = face->count();
			auto* const action = menu->addAction(conversation_icon(glyph_of_filter(aFilter), palette()),
												 count.isEmpty() ? discuss_filter_text(aFilter) : QStringLiteral("%1	%2").arg(discuss_filter_text(aFilter), count));
			action->setObjectName(QStringLiteral("conversationFiltersMenu_%1").arg(QString::fromLatin1(core::stable_id(aFilter).data(), static_cast<qsizetype>(core::stable_id(aFilter).size()))));
			action->setCheckable(true);
			action->setChecked(face->isChecked());
			menu->set_pin(action, aFilter, core::is_quick(Quick, aFilter));
			// As a press on the chip: the reviewer's change, remembered.
			connect(action, &QAction::triggered, face, [face, action] {
				if (face->isChecked() != action->isChecked()) {
					face->click();
				}
				action->setChecked(face->isChecked());
			});
		};
		menu->addSection(QStringLiteral("Waiting on me"));
		toggle(core::discuss_filter::only_new);
		toggle(core::discuss_filter::replies_to_you);
		toggle(core::discuss_filter::threads_you_are_in);
		menu->addSection(QStringLiteral("Leave out"));
		toggle(core::discuss_filter::hide_resolved);
		toggle(core::discuss_filter::hide_bots);
		menu->addSeparator();
		const auto submenu = [this, menu](const core::discuss_filter aFilter) -> QMenu* {
			auto* const inner = menu->addMenu(conversation_icon(glyph_of_filter(aFilter), palette()),
											  filter_on(aFilter) ? pill_text(aFilter) : discuss_filter_text(aFilter));
			inner->setObjectName(QStringLiteral("conversationFiltersMenu_%1").arg(QString::fromLatin1(core::stable_id(aFilter).data(), static_cast<qsizetype>(core::stable_id(aFilter).size()))));
			menu->set_pin(inner->menuAction(), aFilter, core::is_quick(Quick, aFilter));
			return inner;
		};
		if (DiscussExtraMenus) {
			DiscussExtraMenus(core::discuss_filter::label, *submenu(core::discuss_filter::label));
			DiscussExtraMenus(core::discuss_filter::show, *submenu(core::discuss_filter::show));
		}
		auto* const files = submenu(core::discuss_filter::file);
		auto* const group = new QActionGroup{ files };
		group->setExclusive(true);
		auto* const whole = files->addAction(QStringLiteral("Whole pull request"));
		whole->setObjectName(QStringLiteral("conversationFiltersMenuWholePullRequest"));
		whole->setCheckable(true);
		whole->setChecked(!ScopeThisFile->isChecked());
		group->addAction(whole);
		connect(whole, &QAction::triggered, this, [this] { turn_off(core::discuss_filter::file); });
		files->addSeparator();
		for (int index = 0; index < DiscussFileChoice->count(); ++index) {
			const auto path = DiscussFileChoice->itemText(index);
			if (DiscussFileChoice->itemData(index).toBool()) {
				files->addSeparator();
			}
			auto* const action = files->addAction(path);
			action->setCheckable(true);
			action->setChecked(ScopeThisFile->isChecked() && DiscussFileChoice->currentIndex() == index);
			group->addAction(action);
			connect(action, &QAction::triggered, this, [this, index] {
				DiscussFileChoice->setCurrentIndex(index);
				if (!ScopeThisFile->isChecked()) {
					ScopeThisFile->click();
				}
			});
		}
		menu->addSeparator();
		auto* const clear = menu->addAction(conversation_icon(conversation_glyph::clear_filters, palette()), QStringLiteral("Clear filters"));
		clear->setObjectName(QStringLiteral("conversationFiltersMenuClear"));
		clear->setEnabled(Plan.ClearFilters);
		connect(clear, &QAction::triggered, ClearFilters, &QToolButton::click);
		auto* const edit = menu->addAction(QStringLiteral("Edit Quick Filters…"));
		edit->setObjectName(QStringLiteral("conversationEditQuickFilters"));
		connect(edit, &QAction::triggered, this, [this] {
			if (EditQuickFilters) {
				EditQuickFilters();
			}
		});
		menu->set_pin_dispatch([this](const core::discuss_filter aFilter, const bool aPinned) {
			const auto next = core::pin_quick_filter(Quick, aFilter, aPinned);
			if (next == Quick) {
				return;
			}
			// Shown at once; the profile's record follows to every window.
			Quick = next;
			arrange_bar();
			if (QuickFiltersDispatch) {
				QuickFiltersDispatch(next);
			}
		});
		menu->popup(FiltersButton->mapToGlobal(QPoint{ 0, FiltersButton->height() + 6 }));
	}

	void github_conversation_panel::synchronize_current()
	{
		auto root = View->currentIndex();
		while (root.parent().isValid()) {
			root = root.parent();
		}
		const auto id = Model->id_for_index(root);
		if (Discuss) {
			DiscussSelection = Model->id_for_index(View->currentIndex());
		}
		Cards->set_current_thread(id);
	}

	void github_conversation_panel::adopt(
		const std::vector<application::github_conversation_projection>&
				aConversations,
		QString aAvailabilityText)
	{
		Adopted = true;
		AvailabilityLabel->setText(std::move(aAvailabilityText));
		if (Retained == aConversations) {
			show_loaded_page();
			synchronize_current();
			return;
		}
		Retained            = aConversations;
		const auto filePath = DiscussFileChoice->currentText();
		{
			const QSignalBlocker blocker{ DiscussFileChoice };
			DiscussFileChoice->clear();
			auto paths   = std::set<std::string>{ };
			auto offFile = false;
			for (const auto& node : Retained) {
				if (!node.ParentId && !node.Path.empty()) {
					paths.insert(node.Path);
				}
				offFile = offFile || (!node.ParentId && node.Path.empty() && !node.Deleted);
			}
			for (const auto& path : paths) {
				DiscussFileChoice->addItem(QString::fromStdString(path));
			}
			// RFC-BPR-0146 ([[BPR-2578]]). After the files, as Tree lists it.
			if (offFile) {
				DiscussFileChoice->addItem(not_on_a_file_text(), true);
			}
			const auto restored = DiscussFileChoice->findText(filePath);
			if (restored >= 0) {
				DiscussFileChoice->setCurrentIndex(restored);
			}
		}
		DiscussFile = DiscussFileChoice->currentText().isEmpty() || discuss_not_on_a_file() ? std::nullopt
																							: std::optional{ core::file_identity_of(DiscussFileChoice->currentText().toStdString()) };
		index_retained();
		refresh_projection();
	}

	auto github_conversation_panel::has_semantic_anchor(const core::source_line_ref& aLine) const -> bool
	{
		return SemanticAnchors.contains(aLine);
	}

	void github_conversation_panel::index_retained()
	{
		SemanticAnchors.clear();
		PlacedStale = true;
		EarlierRetained.clear();
		CurrentThreadCounts.clear();
		RetainedFiles = detail::conversation_file_identities(Retained, KnownFiles);
		RetainedRoot.clear();
		RetainedByRootFile.clear();
		auto byId = std::unordered_map<std::string_view, std::size_t>{ };
		byId.reserve(Retained.size());
		for (std::size_t index = 0U; index < Retained.size(); ++index) {
			if (Retained[index].SemanticAnchor) {
				SemanticAnchors.insert(*Retained[index].SemanticAnchor);
			}
			byId.emplace(Retained[index].Id, index);
		}
		// Membership is decided at the root, as `anchored_to` decides it: a
		// parent that is not retained makes its child a root, and a chain
		// longer than the forest is a cycle with no root.
		RetainedRoot.reserve(Retained.size());
		for (std::size_t index = 0U; index < Retained.size(); ++index) {
			auto root = std::optional<std::size_t>{ };
			auto node = index;
			for (auto step = std::size_t{ 0U }; step <= Retained.size(); ++step) {
				const auto& current = Retained[node];
				const auto  parent  = current.ParentId.has_value() ? byId.find(*current.ParentId) : byId.end();
				if (parent == byId.end()) {
					root = node;
					break;
				}
				node = parent->second;
			}
			RetainedRoot.push_back(root);
			const auto current = root.has_value() && Retained[*root].Kind == application::github_conversation_kind::review_thread
				&& Retained[*root].AnchorAvailability == application::github_conversation_anchor_availability::current;
			if (!current || Retained[*root].SemanticAnchor) {
				EarlierRetained.push_back(Retained[index]);
			}
			if (current && *root == index && !Retained[*root].SemanticAnchor) {
				++CurrentThreadCounts[RetainedFiles[index]];
			}
			if (root.has_value() && !Retained[*root].Path.empty()) {
				RetainedByRootFile.emplace_back(RetainedFiles[*root], index);
			}
		}
		std::ranges::sort(RetainedByRootFile);
	}

	auto github_conversation_panel::anchored() -> std::vector<application::github_conversation_projection>
	{
		if (!AnchorFile.has_value()) {
			// A line without a file is judged node by node, as before.
			ProjectionNodesVisited += Retained.size();
			return anchored_to(Retained, RetainedFiles, AnchorFile, AnchorLine, LeftHasCurrentDiffRevision, RightHasCurrentDiffRevision);
		}
		auto kept = std::vector<application::github_conversation_projection>{ };
		for (const auto& [file, index] : std::ranges::equal_range(RetainedByRootFile, *AnchorFile, { }, &std::pair<core::file_identity, std::size_t>::first)) {
			++ProjectionNodesVisited;
			const auto root = *RetainedRoot[index];
			if (!LeftHasCurrentDiffRevision && !RightHasCurrentDiffRevision && !Retained[root].SemanticAnchor
				&& Retained[root].Kind == application::github_conversation_kind::review_thread
				&& Retained[root].AnchorAvailability == application::github_conversation_anchor_availability::current) {
				continue;
			}
			if (AnchorLine.has_value() && !anchored_to_line(Retained[root], *AnchorLine, LeftHasCurrentDiffRevision, RightHasCurrentDiffRevision)) {
				continue;
			}
			kept.push_back(Retained[index]);
		}
		return kept;
	}

	auto github_conversation_panel::projection_nodes_visited() const noexcept -> std::uint64_t
	{
		return ProjectionNodesVisited;
	}

	void github_conversation_panel::set_image_dispatch(std::function<void(const std::string&, std::vector<core::markdown_image_reference>)> aDispatch)
	{
		Cards->set_image_dispatch(std::move(aDispatch));
	}

	void github_conversation_panel::set_images_shown(const bool aShown)
	{
		Cards->set_images_shown(aShown);
	}

	void github_conversation_panel::apply_markdown_image(const application::markdown_image_projection& aImage)
	{
		Cards->apply_markdown_image(aImage);
	}

	void github_conversation_panel::set_code_syntax_dispatch(std::function<void(std::vector<application::markdown_code_syntax_request>)> aDispatch)
	{
		Cards->set_code_syntax_dispatch(std::move(aDispatch));
	}

	void github_conversation_panel::apply_markdown_code_syntax(const application::markdown_code_syntax_publication& aSpans)
	{
		Cards->apply_markdown_code_syntax(aSpans);
	}

	void github_conversation_panel::set_permalink_repository(std::optional<core::markdown_repository> aRepository)
	{
		Cards->set_permalink_repository(std::move(aRepository));
	}

	void github_conversation_panel::set_permalink_dispatch(std::function<void(std::vector<application::markdown_blob_snippet_request>)> aDispatch)
	{
		Cards->set_permalink_dispatch(std::move(aDispatch));
	}

	void github_conversation_panel::apply_markdown_permalink_snippet(const application::markdown_blob_snippet_publication& aSnippet)
	{
		Cards->apply_markdown_permalink_snippet(aSnippet);
	}

	void github_conversation_panel::request_permalink_snippets()
	{
		Cards->request_permalink_snippets();
	}

	void github_conversation_panel::request_images()
	{
		Cards->request_images();
	}

	void github_conversation_panel::set_link_dispatch(std::function<void(const std::string&, const std::string&)> aDispatch)
	{
		Cards->set_link_dispatch(std::move(aDispatch));
	}

	void github_conversation_panel::set_reference_dispatch(std::function<void(core::reference_page)> aDispatch)
	{
		Cards->set_reference_dispatch(std::move(aDispatch));
	}

	void github_conversation_panel::set_label_marks(const feedback_mark_theme& aTheme)
	{
		Cards->set_label_marks(aTheme);
	}

	void github_conversation_panel::adopt_appearance(const appearance_profile& aProfile)
	{
		Cards->set_code_font(aProfile.code_font());
		// [[BPR-1562]]. Posts' fenced code in the review panes' colours.
		Cards->set_code_theme({ .Colors = code_role_colors_of(aProfile.palette()), .Variant = aProfile.variant() });
	}

	void github_conversation_panel::refresh_projection()
	{
		// Restoring by identity keeps the reviewer on the same thread.
		const auto selected = Model->id_for_index(View->currentIndex());
		auto       shown    = !Discuss && (AnchorFile.has_value() || AnchorLine.has_value())
			? anchored()
			: Retained;
		shown               = with_endpoint_placement(
			std::move(shown),
			LeftHasCurrentDiffRevision,
			RightHasCurrentDiffRevision);
		// [[BPR-1841]]. A thread shows the resolution the core projects, so a
		// resolve changes its one row here and asks GitHub for nothing more.
		if (!ProjectedResolutions.empty()) {
			for (auto& node : shown) {
				if (node.Kind != application::github_conversation_kind::review_thread) {
					continue;
				}
				if (const auto projected = ProjectedResolutions.find(node.Id); projected != ProjectedResolutions.end()) {
					node.Resolved = projected->second;
				}
			}
		}
		// [[BPR-0972]]. The notes take the whole placed forest only when it
		// changed; a new anchor alone is a new anchor file.
		if (PlacedStale) {
			PlacedRetained = with_endpoint_placement(!Discuss && AnchorFile && !LeftHasCurrentDiffRevision && !RightHasCurrentDiffRevision ? EarlierRetained : Retained, LeftHasCurrentDiffRevision, RightHasCurrentDiffRevision);
			if (!Discuss && AnchorFile && !LeftHasCurrentDiffRevision && !RightHasCurrentDiffRevision) {
				for (const auto& node : Retained) {
					if (!node.ParentId && node.Path.empty() && (node.Kind == application::github_conversation_kind::issue_comment || node.Kind == application::github_conversation_kind::review)) {
						PlacedRetained.push_back(node);
					}
				}
			}
			PlacedStale = false;
			Cards->adopt(PlacedRetained, Discuss ? DiscussFile : AnchorFile);
		} else {
			Cards->set_anchor_file(Discuss ? DiscussFile : AnchorFile);
		}
		if (Shown == shown) {
			show_loaded_page();
			synchronize_current();
			return;
		}
		Shown = std::move(shown);
		const QSignalBlocker selectionBlocker{ View->selectionModel() };
		Model->apply(Shown);
		HasThreads = !Shown.empty();
		// Select without the view's implicit reveal: a restore is not a choice.
		auto restored = Model->index_for_id(selected);
		if (!restored.isValid()) {
			restored = View->currentIndex();
		}
		if (!restored.isValid() && Model->rowCount() > 0) {
			restored       = Model->index(0, 0);
			DefaultCurrent = true;
		}
		View->selectionModel()->setCurrentIndex(restored, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
		// Set explicitly rather than through the signal, which the restore
		// above deliberately blocks.
		synchronize_current();
		show_loaded_page();
	}

	void github_conversation_panel::present_thread_resolutions(std::map<std::string, bool> aResolved)
	{
		if (ProjectedResolutions == aResolved) {
			return;
		}
		const auto effective = [](const auto& aStates, const application::github_conversation_projection& aThread) {
			const auto found = aStates.find(aThread.Id);
			return found == aStates.end() ? aThread.Resolved : found->second;
		};
		const auto changed   = Adopted && std::ranges::any_of(Retained, [&](const auto& aNode) {
								 return aNode.Kind == application::github_conversation_kind::review_thread
									 && effective(ProjectedResolutions, aNode) != effective(aResolved, aNode);
							   });
		ProjectedResolutions = std::move(aResolved);
		if (changed) {
			refresh_projection();
		}
	}

	void github_conversation_panel::clear(QString aAvailabilityText)
	{
		Adopted = false;
		DiscussSelection.clear();
		DefaultCurrent      = false;
		DiscussScope        = cards_scope::whole_pull_request;
		DiscussFilters      = { };
		ConversationFilters = { };
		DiscussInitialized  = false;
		DiscussFile.reset();
		{
			const QSignalBlocker blocker{ DiscussFileChoice };
			DiscussFileChoice->clear();
		}
		FilterUnread->setChecked(false);
		FilterUnresolved->setChecked(false);
		FilterReplies->setChecked(false);
		FilterMine->setChecked(false);
		// [[BPR-2489]]. Off until the pull request opens with the remembered
		// choice ([[BPR-2492]], [[BPR-2494]], `open_with_filters`): Fold bots
		// had stayed checked into the next one, which then folded nothing.
		FilterBots->setChecked(false);
		(Discuss ? ScopeWholePr : ScopeThisFile)->setChecked(true);
		Retained.clear();
		SemanticAnchors.clear();
		index_retained();
		Shown.clear();
		ProjectedResolutions.clear();
		AvailabilityLabel->setText(std::move(aAvailabilityText));
		Model->clear();
		Cards->clear();
		HasThreads = false;
		Stack->setCurrentIndex(BesideReport ? 2 : 0);
		// Beside a report the drawer says nothing of a file it does not hold.
		AvailabilityLabel->setVisible(!BesideReport);
	}

	void github_conversation_panel::show_loaded_page()
	{
		// [[BPR-1214]]. The page follows the snapshot, not the selected line:
		// a line no thread is on still shows the notes and their filters.
		// [[BPR-1682]]. My draft is a note too. On a pull request with
		// no conversation the "+" and Return began a draft on this hidden
		// page: no composer opened, and the line offered no "+" while the
		// draft's mark stayed on it.
		Stack->setCurrentIndex(BesideReport ? 2 : Retained.empty() && Cards->cards().empty() ? 0
																							 : 1);
		refresh_summary();
	}

	void github_conversation_panel::set_beside_report(const bool aBeside)
	{
		if (BesideReport == aBeside) {
			return;
		}
		BesideReport = aBeside;
		show_loaded_page();
	}

	void github_conversation_panel::set_beside_report_content(QWidget& aContent)
	{
		auto* const page = Stack->widget(2);
		BesideReportLabel->hide();
		page->layout()->setContentsMargins(0, 0, 0, 0);
		// The content fills the page: the stretch under the words goes.
		auto* const column = static_cast<QVBoxLayout*>(page->layout());
		if (auto* const last = column->itemAt(column->count() - 1); last != nullptr && last->spacerItem() != nullptr) {
			delete column->takeAt(column->count() - 1);
		}
		column->addWidget(&aContent, 1);
	}

	void github_conversation_panel::refresh_summary()
	{
		if (DiscussSummary == nullptr || Cards == nullptr) {
			return;
		}
		present_replies_to_me();
		if (Conversation) {
			refresh_conversation_summary();
			return;
		}
		// The availability line says what the drawer cannot show; beside a
		// file's threads the notes say it themselves. In Discuss an ordinary
		// count is the summary's to say ([[BPR-1337]]); anything else stays.
		AvailabilityLabel->setVisible(!BesideReport
									  && (Discuss ? !AvailabilityOrdinary || Retained.empty()
												  : Retained.empty() || Cards->cards().empty()));
		ConversationEmpty->hide();
		Cards->show();
		const auto conversations = Cards->thread_count();
		const auto unresolved    = Cards->unresolved_count();
		const auto fresh         = Cards->unread_thread_count();
		auto       sentence      = QStringLiteral("%1 %2, %3 unresolved, %4 new")
									   .arg(conversations)
									   .arg(conversations == 1U ? QStringLiteral("thread") : QStringLiteral("threads"))
									   .arg(unresolved)
									   .arg(fresh);
		if (Cards->cards().empty() && !Retained.empty()) {
			sentence = QStringLiteral("No threads match these filters. Clear filters to show all PR threads.");
		}
		auto notes = QStringList{ };
		if (Cards->scope() == cards_scope::this_file && DiscussFile) {
			sentence += QStringLiteral(" File scope excludes pathless PR comments and review summaries.");
			notes.push_back(QStringLiteral("Pull request comments and review summaries are not on a file, so File leaves them out."));
		}
		if (AvailabilityOrdinary && !AvailabilityLabel->text().isEmpty()) {
			notes.push_back(AvailabilityLabel->text());
		}
		DiscussSummary->setText(sentence);
		DiscussSummary->setAccessibleDescription(sentence);
		DiscussSummary->setToolTip(notes.join(QLatin1Char{ '\n' }));
		auto parts      = std::vector<discuss_count_part>(2U);
		parts[0].Number = QString::number(conversations);
		parts[0].Words  = conversations == 1U ? QStringLiteral("thread") : QStringLiteral("threads");
		parts[1].Number = QString::number(unresolved);
		parts[1].Words  = QStringLiteral("unresolved");
		static_cast<discuss_counts*>(DiscussSummary)->set_parts(std::move(parts));
		// Only new carries the count of what is new, as on Threads' bar.
		auto* const unread = static_cast<discuss_tool*>(FilterUnread);
		unread->set_new_ink(Cards->accent());
		unread->set_count(Discuss && fresh > 0U ? QString::number(fresh) : QString{ }, true);
	}

	void github_conversation_panel::set_pull_request_conversation(const bool aShown)
	{
		if (Conversation == aShown || (aShown && Discuss)) {
			Cards->show_pull_request_comments(aShown);
			return;
		}
		// [[BPR-1808]]. Overview's Comments keeps its own Only new and Hide
		// resolved, as Discuss keeps its own: each place gets back what it
		// had, and neither changes the other's.
		const auto checked = [this] { return discuss_filters{ .UnreadOnly = FilterUnread->isChecked(), .UnresolvedOnly = FilterUnresolved->isChecked() }; };
		const auto present = [this](const discuss_filters& aFilters) {
			const QSignalBlocker unread{ FilterUnread };
			const QSignalBlocker unresolved{ FilterUnresolved };
			FilterUnread->setChecked(aFilters.UnreadOnly);
			FilterUnresolved->setChecked(aFilters.UnresolvedOnly);
		};
		if (aShown) {
			ReadFilters = checked();
			present(ConversationFilters);
		} else {
			ConversationFilters = checked();
			present(ReadFilters);
		}
		Conversation = aShown;
		arrange_filters();
		align_band();
		ScopeBox->setVisible(!Conversation);
		ListingRow->setVisible(!Conversation && Listing.has_value());
		DiscussControls->setVisible(Discuss || Conversation);
		DiscussControls->setAccessibleName(Conversation ? QStringLiteral("Comment filters") : QStringLiteral("Discuss filters"));
		apply_filters();
		Cards->show_pull_request_comments(aShown);
		show_loaded_page();
	}

	auto github_conversation_panel::pull_request_conversation() const noexcept -> bool
	{
		return Conversation;
	}

	void github_conversation_panel::clear_conversation_filters()
	{
		if (!Conversation) {
			return;
		}
		FilterUnread->setChecked(false);
		FilterUnresolved->setChecked(false);
	}

	auto github_conversation_panel::reveal_in_conversation(const std::string& aIdentity) -> bool
	{
		if (!Conversation || std::ranges::any_of(Cards->cards(), [&aIdentity](const thread_card& aCard) { return aCard.Id == aIdentity; })) {
			return false;
		}
		const auto onlyNew      = FilterUnread->isChecked();
		const auto hideResolved = FilterUnresolved->isChecked();
		if (!onlyNew && !hideResolved) {
			return false;
		}
		// [[BPR-1808]]. The link asked for this comment: the filters widen
		// as Clear filters would, and the reviewer is told which went.
		clear_conversation_filters();
		const auto names = onlyNew && hideResolved ? QStringLiteral("Only new and Hide resolved") : onlyNew ? QStringLiteral("Only new")
																											: QStringLiteral("Hide resolved");
		const auto text  = QStringLiteral("To show this comment, Overview turned off %1.").arg(names);
		present_notice(text);
		QAccessibleAnnouncementEvent event{ this, text };
		event.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
		QAccessible::updateAccessibility(&event);
		return true;
	}

	auto github_conversation_panel::conversation_empty() const noexcept -> QWidget*
	{
		return ConversationEmpty;
	}

	auto github_conversation_panel::conversation_empty_title() const noexcept -> QLabel*
	{
		return ConversationEmptyTitle;
	}

	auto github_conversation_panel::conversation_empty_clear() const noexcept -> QPushButton*
	{
		return ConversationEmptyClear;
	}

	auto github_conversation_panel::clear_filters_button() const noexcept -> QToolButton*
	{
		return ClearFilters;
	}

	void github_conversation_panel::refresh_conversation_summary()
	{
		// [[BPR-1808]]. The core counted the whole conversation and what the
		// filters leave, and said why nothing is left.
		const auto& summary   = Cards->timeline_summary();
		const auto  filtering = FilterUnread->isChecked() || FilterUnresolved->isChecked();
		const auto  noun      = [](const std::size_t aCount) { return aCount == 1U ? QStringLiteral("comment") : QStringLiteral("comments"); };
		auto        parts     = std::vector<discuss_count_part>{ };
		auto        sentence  = QString{ };
		if (filtering) {
			parts.push_back({ .Number = QString::number(summary.Shown), .Words = QStringLiteral("of %1 %2 shown").arg(summary.Comments).arg(noun(summary.Comments)) });
			sentence = QStringLiteral("%1 of %2 %3 shown").arg(summary.Shown).arg(summary.Comments).arg(noun(summary.Comments));
		} else {
			parts.push_back({ .Number = QString::number(summary.Comments), .Words = noun(summary.Comments) });
			parts.push_back({ .Number = QString::number(summary.Resolved), .Words = QStringLiteral("resolved") });
			sentence = QStringLiteral("%1 %2, %3 resolved").arg(summary.Comments).arg(noun(summary.Comments)).arg(summary.Resolved);
		}
		sentence += summary.Unread == 1U ? QStringLiteral(", 1 with new replies") : QStringLiteral(", %1 with new replies").arg(summary.Unread);
		DiscussSummary->setText(sentence);
		DiscussSummary->setAccessibleDescription(sentence);
		DiscussSummary->setToolTip(QString{ });
		static_cast<discuss_counts*>(DiscussSummary)->set_parts(std::move(parts));
		auto* const unread = static_cast<discuss_tool*>(FilterUnread);
		unread->set_new_ink(Cards->accent());
		unread->set_count(summary.Unread > 0U ? QString::number(summary.Unread) : QString{ }, true);
		ClearFilters->setVisible(filtering);
		// The availability line speaks for an empty conversation, not for one
		// the filters emptied.
		AvailabilityLabel->setVisible(Retained.empty() || (Cards->cards().empty() && Cards->discuss_notes().empty() && summary.Empty == core::timeline_empty::none));

		auto title  = QString{ };
		auto detail = QString{ };
		switch (summary.Empty) {
		case core::timeline_empty::no_new:
			title  = QStringLiteral("No new replies");
			detail = QStringLiteral("You have read every comment in this conversation.");
			break;
		case core::timeline_empty::no_new_unresolved:
			title  = QStringLiteral("No new replies on unresolved comments");
			detail = summary.Unread == 1U ? QStringLiteral("The one comment with new replies is a resolved thread.")
										  : QStringLiteral("The %1 comments with new replies are resolved threads.").arg(summary.Unread);
			break;
		case core::timeline_empty::no_unresolved:
			title  = QStringLiteral("No unresolved comments");
			detail = QStringLiteral("Every comment in this conversation is a resolved thread.");
			break;
		case core::timeline_empty::no_match:
			title  = QStringLiteral("No comments match these filters");
			detail = QString{ };
			break;
		case core::timeline_empty::no_replies_to_me:
			// Discuss's filter; said here only so no reason is left unnamed.
			title  = QStringLiteral("No new replies to you");
			detail = QString{ };
			break;
		// [[BPR-2471]]. Discuss's too, named for the same reason.
		case core::timeline_empty::no_mine:
			title  = QStringLiteral("You have not commented here");
			detail = QString{ };
			break;
		case core::timeline_empty::no_mine_unresolved:
			title  = QStringLiteral("Every thread you're in is resolved");
			detail = QString{ };
			break;
		case core::timeline_empty::no_mine_new:
			title  = QStringLiteral("Nothing new in the threads you're in");
			detail = QString{ };
			break;
		case core::timeline_empty::none: break;
		}
		const auto empty = summary.Empty != core::timeline_empty::none;
		if (empty) {
			ConversationEmptyTitle->setText(title);
			ConversationEmptyDetail->setText(detail);
			ConversationEmptyDetail->setVisible(!detail.isEmpty());
			ConversationEmpty->setAccessibleName(title);
			ConversationEmpty->setAccessibleDescription(detail);
		}
		const auto announce = empty && !ConversationEmpty->isVisibleTo(this);
		// The list gives way to the message; focus on a card goes to its
		// way out.
		const auto focused = Cards->hasFocus();
		ConversationEmpty->setVisible(empty);
		Cards->setVisible(!empty);
		if (empty && focused) {
			ConversationEmptyClear->setFocus(Qt::OtherFocusReason);
		}
		if (announce && isVisible()) {
			QAccessibleAnnouncementEvent event{ ConversationEmpty, title };
			event.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
			QAccessible::updateAccessibility(&event);
		}
	}

	void github_conversation_panel::set_discuss(const bool aDiscuss)
	{
		if (Discuss == aDiscuss) {
			return;
		}
		// Discuss borrows the panel from wherever it is.
		if (aDiscuss) {
			set_pull_request_conversation(false);
		}
		const auto remembered = DiscussSelection;
		if (Discuss) {
			DiscussScope   = Cards->scope();
			DiscussFilters = Cards->filters();
		} else {
			ReadFilters = Cards->filters();
		}
		Discuss     = aDiscuss;
		PlacedStale = true;
		arrange_filters();
		align_band();
		DiscussControls->setVisible(Discuss || Conversation);
		if (Discuss) {
			if (!DiscussInitialized) {
				ScopeWholePr->setChecked(true);
				FilterUnread->setChecked(DiscussOpening.OnlyNew);
				FilterUnresolved->setChecked(DiscussOpening.HideResolved);
				FilterReplies->setChecked(DiscussOpening.RepliesToMe);
				FilterMine->setChecked(DiscussOpening.Mine);
				FilterBots->setChecked(DiscussOpening.HideBots);
				DiscussInitialized = true;
			} else {
				(DiscussScope == cards_scope::whole_pull_request ? ScopeWholePr : ScopeThisFile)->setChecked(true);
				FilterUnread->setChecked(DiscussFilters.UnreadOnly);
				FilterUnresolved->setChecked(DiscussFilters.UnresolvedOnly);
				FilterReplies->setChecked(DiscussFilters.RepliesToMe);
				FilterMine->setChecked(DiscussFilters.Mine);
				FilterBots->setChecked(DiscussFilters.FoldBots);
			}
			Cards->set_feed(true);
		} else {
			ScopeThisFile->setChecked(true);
			FilterUnread->setChecked(ReadFilters.UnreadOnly);
			FilterUnresolved->setChecked(ReadFilters.UnresolvedOnly);
			// Discuss's alone; it is given back when Discuss shows again.
			FilterReplies->setChecked(false);
			FilterMine->setChecked(false);
			Cards->set_feed(false);
		}
		// [[BPR-2489]]. The list takes what the chips now say. A chip set
		// to what it already showed sends no toggle, and the place the
		// panel came from (Overview's or Review's Comments) applied its
		// filters without Discuss's: Fold bots stayed on and folded nothing.
		apply_filters();
		refresh_projection();
		if (Discuss && !remembered.empty()) {
			const auto selected = Model->index_for_id(remembered);
			if (selected.isValid()) {
				View->setCurrentIndex(selected);
			}
		}
		show_loaded_page();
	}

	void github_conversation_panel::set_availability_ordinary(const bool aOrdinary)
	{
		AvailabilityOrdinary = aOrdinary;
		refresh_summary();
	}

	auto github_conversation_panel::discuss() const noexcept -> bool
	{
		return Discuss;
	}

	void github_conversation_panel::apply_first_filter(const application::review_comments_filter aFilter)
	{
		if (FilterUnread == nullptr || FilterUnresolved == nullptr) {
			return;
		}
		// [[BPR-1808]]. The preference is Review's tray's: while Overview's
		// Comments holds the panel, it waits in Review's kept filters.
		if (Conversation) {
			ReadFilters.UnreadOnly     = aFilter == application::review_comments_filter::unread;
			ReadFilters.UnresolvedOnly = aFilter == application::review_comments_filter::unresolved;
			return;
		}
		FilterUnread->setChecked(aFilter == application::review_comments_filter::unread);
		FilterUnresolved->setChecked(aFilter == application::review_comments_filter::unresolved);
	}

	void github_conversation_panel::open_with_filters(const core::view_filter_choice aDiscuss, const core::view_filter_choice aReviewComments)
	{
		if (FilterUnread == nullptr || FilterUnresolved == nullptr) {
			return;
		}
		DiscussOpening = aDiscuss;
		// The window's change, not the reviewer's: Discuss's notices are not told.
		auto       changed = std::exchange(DiscussFiltersChanged, { });
		const auto present = [this](const core::view_filter_choice aChoice) {
			FilterUnread->setChecked(aChoice.OnlyNew);
			FilterUnresolved->setChecked(aChoice.HideResolved);
		};
		if (Discuss) {
			present(aDiscuss);
			// [[BPR-2492]], [[BPR-2494]]. Discuss's alone; each toggle applies
			// it to the list.
			FilterBots->setChecked(aDiscuss.HideBots);
			FilterReplies->setChecked(aDiscuss.RepliesToMe);
			FilterMine->setChecked(aDiscuss.Mine);
			DiscussInitialized = true;
		} else if (DiscussInitialized) {
			DiscussFilters.UnreadOnly     = aDiscuss.OnlyNew;
			DiscussFilters.UnresolvedOnly = aDiscuss.HideResolved;
			DiscussFilters.FoldBots       = aDiscuss.HideBots;
			DiscussFilters.RepliesToMe    = aDiscuss.RepliesToMe;
			DiscussFilters.Mine           = aDiscuss.Mine;
		}
		// Review's Comments waits in its kept filters while another place
		// holds the panel, as the first-filter preference does.
		if (Discuss || Conversation) {
			ReadFilters.UnreadOnly     = aReviewComments.OnlyNew;
			ReadFilters.UnresolvedOnly = aReviewComments.HideResolved;
		} else {
			present(aReviewComments);
		}
		DiscussFiltersChanged = std::move(changed);
	}

	void github_conversation_panel::set_filter_choice_dispatch(std::function<void(core::filter_view, core::view_filter_choice)> aDispatch)
	{
		FilterChoiceDispatch = std::move(aDispatch);
	}

	void github_conversation_panel::tell_filter_choice()
	{
		// Overview's Comments keeps its filters for itself ([[BPR-1808]]).
		if (Conversation) {
			return;
		}
		const auto choice = core::view_filter_choice{
			.OnlyNew      = FilterUnread->isChecked(),
			.HideResolved = FilterUnresolved->isChecked(),
			.RepliesToMe  = Discuss && FilterReplies->isChecked(),
			.Mine         = Discuss && FilterMine->isChecked(),
			.HideBots     = Discuss && FilterBots->isChecked(),
		};
		// [[BPR-2492]]. The next pull request opens with this choice unless
		// another window chooses later; Discuss entered while it loads shows
		// it already, and the remembered choice is applied once it opens.
		if (Discuss) {
			DiscussOpening = choice;
		}
		if (FilterChoiceDispatch) {
			FilterChoiceDispatch(Discuss ? core::filter_view::discuss : core::filter_view::review_comments, choice);
		}
	}

	auto github_conversation_panel::filter_unread_button() const noexcept -> QToolButton*
	{
		return FilterUnread;
	}

	auto github_conversation_panel::filter_unresolved_button() const noexcept -> QToolButton*
	{
		return FilterUnresolved;
	}

	auto github_conversation_panel::read_tools() const noexcept -> QWidget*
	{
		return ReadTools;
	}

	void github_conversation_panel::present_notice(const QString& aNotice)
	{
		present_notice(aNotice, QString{ }, { });
	}

	void github_conversation_panel::present_notice(const QString& aNotice, const QString& aAction, std::function<void()> aDispatch)
	{
		const auto acting = !aNotice.isEmpty() && !aAction.isEmpty() && static_cast<bool>(aDispatch);
		NoticeDispatch    = acting ? std::move(aDispatch) : std::function<void()>{ };
		Notice->setText(aNotice);
		Notice->setVisible(!aNotice.isEmpty());
		NoticeAction->setText(acting ? aAction : QString{ });
		NoticeAction->setAccessibleName(acting ? aAction : QString{ });
		NoticeAction->setToolTip(acting ? aAction : QString{ });
		NoticeAction->setVisible(acting);
		NoticeRow->setVisible(!aNotice.isEmpty());
	}

	auto github_conversation_panel::notice_label() const noexcept -> QLabel*
	{
		return Notice;
	}

	auto github_conversation_panel::notice_action() const noexcept -> QToolButton*
	{
		return NoticeAction;
	}

	auto github_conversation_panel::discuss_summary() const noexcept -> QLabel*
	{
		return DiscussSummary;
	}

	auto github_conversation_panel::discuss_controls() const noexcept -> QWidget*
	{
		return DiscussControls;
	}

	void github_conversation_panel::set_anchor_file(
		std::optional<core::file_identity> aFile)
	{
		if (AnchorFile == aFile) {
			return;
		}
		// An absent file is the review-wide projection, not an older pair.
		// Changing between files keeps the retained placed forest reusable.
		PlacedStale = PlacedStale || AnchorFile.has_value() != aFile.has_value();
		AnchorFile  = std::move(aFile);
		refresh_projection();
	}

	void github_conversation_panel::set_anchor_line(
		std::optional<core::source_line_ref> aLine)
	{
		if (AnchorLine == aLine) {
			return;
		}
		AnchorLine = std::move(aLine);
		refresh_projection();
	}

	void github_conversation_panel::set_current_endpoint_placement(
		const bool aLeftHasCurrentDiffRevision,
		const bool aRightHasCurrentDiffRevision)
	{
		if (LeftHasCurrentDiffRevision == aLeftHasCurrentDiffRevision
			&& RightHasCurrentDiffRevision == aRightHasCurrentDiffRevision) {
			return;
		}
		LeftHasCurrentDiffRevision  = aLeftHasCurrentDiffRevision;
		RightHasCurrentDiffRevision = aRightHasCurrentDiffRevision;
		PlacedStale                 = true;
		refresh_projection();
	}

	auto github_conversation_panel::anchor_file() const noexcept
		-> const std::optional<core::file_identity>&
	{
		return AnchorFile;
	}

	auto github_conversation_panel::current_head_thread_count(const core::file_identity& aFile) const -> std::size_t
	{
		const auto found = CurrentThreadCounts.find(aFile);
		return found == CurrentThreadCounts.end() ? 0U : found->second;
	}

	auto github_conversation_panel::anchor_line() const noexcept
		-> const std::optional<core::source_line_ref>&
	{
		return AnchorLine;
	}

	void github_conversation_panel::set_reveal_action(QAction* const aAction)
	{
		static_cast<void>(aAction);
	}

	void github_conversation_panel::relayout()
	{
		arrange_filters();
		Cards->relayout();
	}

	auto github_conversation_panel::current_is_default() const noexcept -> bool
	{
		return DefaultCurrent;
	}

	void github_conversation_panel::choose(const QModelIndex& aIndex)
	{
		if (DefaultCurrent && aIndex.isValid() && View->currentIndex() == aIndex) {
			// Setting the same row again would say nothing.
			const QSignalBlocker blocker{ View->selectionModel() };
			View->setCurrentIndex({ });
		}
		View->setCurrentIndex(aIndex);
	}

	auto github_conversation_panel::view() const noexcept -> QTreeView*
	{
		return View;
	}

	auto github_conversation_panel::model() const noexcept
		-> github_conversation_model*
	{
		return Model;
	}

	auto github_conversation_panel::availability_label() const noexcept -> QLabel*
	{
		return AvailabilityLabel;
	}

	auto github_conversation_panel::reveal_button() const noexcept -> QToolButton*
	{
		return RevealButton;
	}

	auto github_conversation_panel::cards() const noexcept -> conversation_cards_view*
	{
		return Cards;
	}

	auto github_conversation_panel::scope_this_file_button() const noexcept -> QToolButton*
	{
		return ScopeThisFile;
	}

	auto github_conversation_panel::scope_whole_pull_request_button() const noexcept -> QToolButton*
	{
		return ScopeWholePr;
	}
} // namespace bpr::qt
