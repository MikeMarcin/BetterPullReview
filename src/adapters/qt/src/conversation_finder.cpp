#include "bpr/qt/conversation_finder.hpp"

#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/thread_pick_gestures.hpp"

#include "bpr/core/conversation_timeline.hpp"
#include "bpr/core/discuss_listing.hpp"
#include "bpr/core/feedback_convention.hpp"
#include "bpr/core/feedback_conversation.hpp"

#include "bpr/qt/anchored_tooltip.hpp"
#include "bpr/qt/keyboard_shortcuts.hpp"
#include "bpr/qt/quiet_tool_button.hpp"

#include "conversation_glyphs.hpp"
#include "conversation_open_card.hpp"
#include "conversation_preview.hpp"
#include "discuss_header.hpp"
#include "discuss_tree_paint.hpp"
#include "markdown_document.hpp"

#include <QAbstractButton>
#include <QAbstractListModel>
#include <QAbstractTextDocumentLayout>
#include <QAccessible>
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QContextMenuEvent>
#include <QDateTime>
#include <QEvent>
#include <QFocusEvent>
#include <QFontDatabase>
#include <QFontMetrics>
#include <QHBoxLayout>
#include <QHideEvent>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QLocale>
#include <QMenu>
#include <QMouseEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QPen>
#include <QPixmap>
#include <QPushButton>
#include <QResizeEvent>
#include <QScreen>
#include <QScrollBar>
#include <QShowEvent>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QTextDocument>
#include <QTextLayout>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <string_view>
#include <unordered_map>
#include <utility>

namespace bpr::qt {
	namespace {
		/// A file's heading row and the room above it.
		constexpr int row_padding = 12;
		constexpr int row_height  = 30;
		/// Owner amendment, 2026-12-09: a file's heading is a band, with
		/// space above it to part it from the file before.
		constexpr int header_height = discuss_page::file_band_gap + discuss_page::file_band_height;
		/// RFC-BPR-0146 ([[BPR-2576]]). Tree's measures, as the accepted
		/// mockup draws them (`docs/design/discuss-tree-rails-v1`): a 28px
		/// line (5 + 18 + 5), 6px either side of a post, the words 8px after
		/// the avatar and 6px between the things on a line.
		constexpr int tree_row       = 28;
		constexpr int tree_pad       = 6;
		constexpr int tree_item_gap  = 6;
		constexpr int tree_lead      = 8;
		constexpr int more_row       = 27;
		constexpr int body_top       = 4;
		constexpr int body_bottom    = 4;
		constexpr int actions_height = 24;
		constexpr int action_gap     = 16;
		constexpr int time_width     = 28;
		constexpr int dot_size       = 8;
		constexpr int tag_height     = 16;
		constexpr int tag_padding    = 5;
		constexpr int tally_height   = 18;
		constexpr int caret_size     = 12;
		constexpr int bead_size      = 12;
		/// The open post's words are at most this many characters wide.
		constexpr int  body_characters = 70;
		constexpr int  search_maximum  = 520;
		constexpr int  chip_height     = discuss_page::control_height;
		constexpr auto draft_identity  = std::string_view{ "draft:unpublished" };

		/// [[BPR-2092]]. A draft row's words; RFC-BPR-0127, a Local one's.
		[[nodiscard]] auto finder_draft_tag_text(const bool aReply, const bool aLocal = false) -> QString
		{
			if (aLocal) {
				return aReply ? QStringLiteral("Local reply") : QStringLiteral("Local");
			}
			return aReply ? QStringLiteral("Draft reply") : QStringLiteral("Draft");
		}

		[[nodiscard]] auto finder_not_in_review_text() -> QString
		{
			return QStringLiteral("Not in review");
		}
		constexpr auto file_key_prefix = std::string_view{ "file:" };
		constexpr auto row_key_prefix  = std::string_view{ "row:" };
		constexpr auto more_key_prefix = std::string_view{ "more:" };

		/// A size in pixels, whatever the font was set in.
		[[nodiscard]] auto pixel_sized(QFont aFont, const int aPixels, const QFont::Weight aWeight) -> QFont
		{
			aFont.setPixelSize(aPixels);
			aFont.setWeight(aWeight);
			return aFont;
		}

		[[nodiscard]] auto blend(const QColor& aFrom, const QColor& aTo, const qreal aAmount) -> QColor
		{
			const auto channel = [aAmount](const int aA, const int aB) {
				return static_cast<int>(std::lround(aA + (aB - aA) * aAmount));
			};
			return QColor{ channel(aFrom.red(), aTo.red()), channel(aFrom.green(), aTo.green()), channel(aFrom.blue(), aTo.blue()) };
		}

		[[nodiscard]] auto alpha(QColor aColour, const qreal aAlpha) -> QColor
		{
			aColour.setAlphaF(static_cast<float>(aAlpha));
			return aColour;
		}

		[[nodiscard]] auto weighted(QFont aFont, const QFont::Weight aWeight) -> QFont
		{
			aFont.setWeight(aWeight);
			return aFont;
		}

		[[nodiscard]] auto sized(QFont aFont, const qreal aFactor) -> QFont
		{
			if (aFont.pointSizeF() > 0.0) {
				aFont.setPointSizeF(aFont.pointSizeF() * aFactor);
			} else if (aFont.pixelSize() > 0) {
				aFont.setPixelSize(std::max(1, static_cast<int>(std::lround(aFont.pixelSize() * aFactor))));
			}
			return aFont;
		}

		/// The code font at a share of the widget's size, for line numbers and
		/// code in a row's words.
		[[nodiscard]] auto code_font_like(const QFont& aCode, const QFont& aBase, const qreal aFactor) -> QFont
		{
			auto font = aCode.family().isEmpty() ? QFontDatabase::systemFont(QFontDatabase::FixedFont) : aCode;
			if (aBase.pointSizeF() > 0.0) {
				font.setPointSizeF(aBase.pointSizeF() * aFactor);
			} else if (aBase.pixelSize() > 0) {
				font.setPixelSize(std::max(1, static_cast<int>(std::lround(aBase.pixelSize() * aFactor))));
			}
			return font;
		}

		/// The signal's soft fill: a checked chip.
		[[nodiscard]] auto signal_soft(const note_colours& aColours) -> QColor
		{
			return blend(aColours.Signal, aColours.Panel, aColours.Dark ? 0.72 : 0.86);
		}

		[[nodiscard]] auto base_name(const QString& aPath) -> QString
		{
			const auto slash = aPath.lastIndexOf(QLatin1Char{ '/' });
			return slash < 0 ? aPath : aPath.mid(slash + 1);
		}

		[[nodiscard]] auto folder_of(const QString& aPath) -> QString
		{
			const auto slash = aPath.lastIndexOf(QLatin1Char{ '/' });
			return slash < 0 ? QString{ } : aPath.left(slash + 1);
		}

		/// The mark a body carries and how much of it its header takes, read
		/// as the drawer reads it ([[BPR-1083]], [[BPR-1086]]).
		struct body_reading
		{
			std::optional<core::feedback_label> Label;
			feedback_mark_emphasis              Emphasis;
			qsizetype                           Header = 0;
		};

		[[nodiscard]] auto read_body(const std::string_view aBody) -> body_reading
		{
			const auto segment    = core::published_feedback_segment(aBody);
			const auto annotation = core::recognize_feedback_body(aBody, segment);
			const auto recognized = annotation.Status == core::feedback_prefix_status::recognized && annotation.Label.has_value()
				&& annotation.Subject.has_value();
			// [[BPR-1086]]. A published tour stop's words start at its
			// narrative, after its pinned source and generated heading.
			const auto narrative = segment.Managed && segment.UserBody.has_value() ? feedback_text_index(aBody, segment.UserBody->Begin) : 0;
			if (!recognized) {
				return { .Header = narrative };
			}
			return {
				.Label    = annotation.Label,
				.Emphasis = feedback_mark_emphasis_of(annotation),
				.Header   = annotation.Header.has_value() ? feedback_text_index(aBody, annotation.Header->End) : narrative,
			};
		}

		[[nodiscard]] auto make_post(std::string aId, const QString& aAuthor, const std::string_view aBody, const QString& aViewer) -> finder_post
		{
			const auto reading = read_body(aBody);
			auto       post    = finder_post{ };
			post.Id            = std::move(aId);
			post.Author        = aAuthor;
			post.Body          = QString::fromUtf8(aBody.data(), static_cast<qsizetype>(aBody.size()));
			// [[BPR-2300]]. As written: the row reads it as Markdown.
			post.Words = post.Body.mid(std::clamp<qsizetype>(reading.Header, 0, post.Body.size())).trimmed();
			if (post.Words.isEmpty()) {
				post.Words = post.Body.trimmed();
			}
			post.Label    = reading.Label;
			post.Emphasis = reading.Emphasis;
			post.Mine     = !aViewer.isEmpty() && aAuthor == aViewer;
			return post;
		}

		[[nodiscard]] auto who(const finder_post& aPost) -> QString
		{
			return shown_author(aPost.Author);
		}

		[[nodiscard]] auto first_words(const QString& aWords, const int aCharacters) -> QString
		{
			return aWords.size() <= aCharacters ? aWords : aWords.left(aCharacters - 1).trimmed() + QChar{ 0x2026 };
		}

		/// [[BPR-2300]]. A row's excerpt as runs, the search's first match
		/// marked across them.
		[[nodiscard]] auto runs_of(const detail::note_preview& aExcerpt, const QString& aSearch) -> std::vector<detail::preview_run>
		{
			auto runs = detail::preview_runs(aExcerpt);
			if (aSearch.isEmpty()) {
				return runs;
			}
			const auto at = aExcerpt.Text.indexOf(aSearch, 0, Qt::CaseInsensitive);
			if (at < 0) {
				return runs;
			}
			const auto end    = at + aSearch.size();
			auto       marked = std::vector<detail::preview_run>{ };
			auto       offset = qsizetype{ 0 };
			for (const auto& run : runs) {
				const auto from = offset;
				const auto to   = offset + run.Text.size();
				offset          = to;
				if (to <= at || from >= end) {
					marked.push_back(run);
					continue;
				}
				const auto left  = std::max(at, from) - from;
				const auto right = std::min(end, to) - from;
				auto       part  = run;
				if (left > 0) {
					part.Text = run.Text.left(left);
					marked.push_back(part);
				}
				part.Text  = run.Text.mid(left, right - left);
				part.Match = true;
				marked.push_back(part);
				if (right < run.Text.size()) {
					part.Text  = run.Text.mid(right);
					part.Match = false;
					marked.push_back(part);
				}
			}
			return marked;
		}

		/// [[BPR-2300]]. What a row's one line shows \p aWidth wide: the
		/// excerpt's words, giving way to its tokens, which are never cut.
		struct row_line
		{
			std::vector<detail::preview_run> Runs;
			QStringList                      Tokens;
		};

		[[nodiscard]] auto row_line_of(const detail::note_preview& aExcerpt, const QString& aSearch, const QFont& aFont, const QFont& aCodeFont, const int aWidth) -> row_line
		{
			const auto tokens = detail::preview_tokens_width(aExcerpt.Tokens, aFont);
			const auto room   = aExcerpt.Text.isEmpty() ? 0 : std::max(0, aWidth - (tokens > 0 ? tokens + detail::preview_token_lead : 0));
			auto       line   = row_line{ .Tokens = aExcerpt.Tokens };
			if (!aExcerpt.Text.isEmpty()) {
				line.Runs = detail::fit_preview_line(runs_of(aExcerpt, aSearch), aExcerpt.Omitted, aFont, aCodeFont, room);
			}
			return line;
		}
	} // namespace

	auto finder_tree_posts(const std::vector<finder_post>& aPosts) -> std::vector<core::discuss_tree_post>
	{
		auto posts = std::vector<core::discuss_tree_post>{ };
		posts.reserve(aPosts.size());
		for (const auto& post : aPosts) {
			posts.push_back(core::discuss_tree_post{ .Parent = post.Parent, .Unread = post.Unread });
		}
		return posts;
	}

	auto finder_age_text(const QString& aAt, const std::int64_t aNow) -> QString
	{
		const auto time = QDateTime::fromString(aAt, Qt::ISODate);
		if (!time.isValid()) {
			return { };
		}
		const auto seconds = std::max<std::int64_t>(0, aNow - time.toSecsSinceEpoch());
		const auto minutes = seconds / 60;
		if (minutes < 60) {
			return QStringLiteral("%1m").arg(std::max<std::int64_t>(1, minutes));
		}
		if (minutes < 24 * 60) {
			return QStringLiteral("%1h").arg(minutes / 60);
		}
		const auto days = minutes / (24 * 60);
		if (days < 14) {
			return QStringLiteral("%1d").arg(days);
		}
		if (days < 9 * 7) {
			return QStringLiteral("%1w").arg(days / 7);
		}
		const auto local = time.toLocalTime();
		return QLocale{ }.toString(local, QStringLiteral("d MMM"));
	}

	auto finder_conversations_of(const std::vector<application::github_conversation_projection>& aForest,
								 const std::vector<thread_read_state>& aReadState, const bool aReadStateKnown,
								 const QString& aViewer) -> std::vector<finder_conversation>
	{
		// A root is the topmost node present: a parent that is absent makes
		// its child a root, and the walk is bounded so no cycle can spin.
		auto byId = std::unordered_map<std::string_view, std::size_t>{ };
		byId.reserve(aForest.size());
		for (std::size_t index = 0U; index < aForest.size(); ++index) {
			byId.emplace(aForest[index].Id, index);
		}
		auto members = std::vector<std::vector<std::size_t>>(aForest.size());
		for (std::size_t index = 0U; index < aForest.size(); ++index) {
			auto current = index;
			for (std::size_t steps = 0U; aForest[current].ParentId.has_value() && steps < aForest.size(); ++steps) {
				const auto parent = byId.find(*aForest[current].ParentId);
				if (parent == byId.end() || parent->second == current) {
					break;
				}
				current = parent->second;
			}
			members[current].push_back(index);
		}
		auto unread = std::unordered_map<std::string_view, const thread_read_state*>{ };
		for (const auto& state : aReadState) {
			unread.emplace(state.Thread, &state);
		}
		auto result = std::vector<finder_conversation>{ };
		for (std::size_t root = 0U; root < aForest.size(); ++root) {
			const auto& node = aForest[root];
			if (members[root].empty() || node.Deleted) {
				continue;
			}
			auto conversation     = finder_conversation{ };
			conversation.Id       = node.Id;
			conversation.Path     = QString::fromStdString(node.Path);
			conversation.Line     = node.Line.value_or(node.OriginalLine.value_or(0U));
			conversation.Resolved = node.Resolved;
			const auto* state     = aReadStateKnown && unread.contains(node.Id) ? unread.at(node.Id) : nullptr;
			auto        indexOf   = std::unordered_map<std::string_view, std::size_t>{ };
			for (const auto member : members[root]) {
				const auto& post = aForest[member];
				// A native thread's root holds the thread, not a post.
				if (post.Kind == application::github_conversation_kind::review_thread || post.Deleted) {
					continue;
				}
				const auto& body  = post.ReviewerProse.has_value() ? *post.ReviewerProse : post.Body;
				auto        shown = make_post(post.Id, QString::fromStdString(post.AuthorLogin), body, aViewer);
				if (post.ParentId.has_value()) {
					if (const auto parent = indexOf.find(*post.ParentId); parent != indexOf.end()) {
						shown.Parent = parent->second;
					}
				}
				shown.Unread = state != nullptr && std::ranges::find(state->UnreadPosts, post.Id) != state->UnreadPosts.end();
				shown.At     = QString::fromStdString(post.CreatedAt);
				indexOf.emplace(post.Id, conversation.Posts.size());
				conversation.Posts.push_back(std::move(shown));
			}
			if (conversation.Posts.empty()) {
				continue;
			}
			// The first post has no parent; every other post answers one.
			conversation.Posts.front().Parent.reset();
			conversation.Unread = static_cast<std::size_t>(std::ranges::count_if(conversation.Posts, &finder_post::Unread));
			result.push_back(std::move(conversation));
		}
		// [[BPR-1779]]. What is not on a file reads as the conversation does:
		// the core decides which reviews take a row (a body, or a verdict that
		// matters for merging) and their time order.
		auto items = std::vector<core::timeline_item>{ };
		for (const auto& conversation : result) {
			if (!conversation.Path.isEmpty()) {
				continue;
			}
			const auto& node = aForest[byId.at(conversation.Id)];
			auto        item = core::timeline_item{ .Id = node.Id, .Author = node.AuthorLogin, .CreatedAt = node.CreatedAt };
			if (node.Kind == application::github_conversation_kind::review) {
				using state      = application::github_review_state_projection;
				const auto& body = node.ReviewerProse.has_value() ? *node.ReviewerProse : node.Body;
				item.Kind        = core::timeline_item_kind::review;
				item.Review      = node.Id;
				item.HasBody     = body.find_first_not_of(" \t\r\n") != std::string::npos;
				item.Verdict     = node.ReviewState == state::approved ? core::timeline_verdict::approved
					: node.ReviewState == state::changes_requested     ? core::timeline_verdict::changes_requested
																	   : core::timeline_verdict::commented;
			}
			items.push_back(std::move(item));
		}
		const auto arranged = core::arrange_conversation_timeline(items);
		auto       order    = std::unordered_map<std::string_view, std::size_t>{ };
		for (const auto& row : arranged.Rows) {
			if (row.Kind == core::timeline_row_kind::comment || row.Kind == core::timeline_row_kind::verdict) {
				order.emplace(row.Id, order.size());
			}
		}
		std::erase_if(result, [&order](const finder_conversation& aConversation) { return aConversation.Path.isEmpty() && !order.contains(aConversation.Id); });
		for (const auto& row : arranged.Rows) {
			if (row.Kind != core::timeline_row_kind::verdict) {
				continue;
			}
			if (const auto found = std::ranges::find(result, row.Id, &finder_conversation::Id); found != result.end()) {
				found->Verdict             = row.Verdict == core::timeline_verdict::approved ? QStringLiteral("Approved") : QStringLiteral("Changes requested");
				found->Posts.front().Words = found->Verdict;
			}
		}
		std::ranges::stable_sort(result, [&order](const finder_conversation& aLeft, const finder_conversation& aRight) {
			const auto left  = aLeft.Path.toStdString();
			const auto right = aRight.Path.toStdString();
			if (left.empty() && right.empty()) {
				return order.at(aLeft.Id) < order.at(aRight.Id);
			}
			return left.empty() != right.empty() ? !left.empty() : (left != right ? left < right : aLeft.Line < aRight.Line);
		});
		return result;
	}

	auto finder_state_text(const finder_state aState) -> QString
	{
		switch (aState) {
		case finder_state::all:       return QStringLiteral("All");
		case finder_state::published: return QStringLiteral("Published");
		case finder_state::draft:     return QStringLiteral("Draft");
		case finder_state::local:     return QStringLiteral("Local");
		}
		return QStringLiteral("All");
	}

	auto finder_post_found(const finder_post& aPost, const QString& aSearch) -> bool
	{
		if (aSearch.isEmpty()) {
			return false;
		}
		return aPost.Body.contains(aSearch, Qt::CaseInsensitive) || aPost.Author.contains(aSearch, Qt::CaseInsensitive);
	}

	/// \brief One item the list can show: a file's header, a post's line, or a
	/// folded post's "N replies".
	struct conversation_finder::item
	{
		bool                Header = false;
		QString             Path;
		core::file_identity File{ };
		std::size_t         Conversation = 0U;
		std::size_t         Post         = 0U;
		bool                More         = false;
		std::string         Key;
	};

	/// \brief Where a line's parts are, in the list's viewport.
	struct conversation_finder::row_geometry
	{
		/// The post's box: its hover fill and keyboard ring.
		QRect Box;
		/// Where column 0's avatar starts.
		int   Left = 0;
		QRect Avatar;
		QRect Tag;
		QRect Name;
		QRect Label;
		QRect Words;
		/// "N posts · N new" and its caret.
		QRect Disclosure;
		QRect Dot;
		QRect Time;
		/// [[BPR-2092]]. A draft's "Draft" pill, and "Not in review" beside it.
		QRect DraftTag;
		QRect NotInReview;
		/// The open post's words and its actions.
		QRect                Body;
		std::array<QRect, 4> Actions{ };
		/// A folded post's "N replies": the button and its bead.
		QRect More;
		QRect Bead;
	};

	/// \brief The shown subsequence of the finder's items, applied by
	/// identity: a filter removes and inserts rows, never resets the list.
	class finder_model final : public QAbstractListModel
	{
	public:
		explicit finder_model(conversation_finder& aOwner)
			: QAbstractListModel{ &aOwner }
			, Owner{ aOwner }
		{
		}

		[[nodiscard]] auto rowCount(const QModelIndex& aParent = { }) const -> int override
		{
			return aParent.isValid() ? 0 : static_cast<int>(Shown.size());
		}

		[[nodiscard]] auto data(const QModelIndex& aIndex, const int aRole) const -> QVariant override
		{
			if (!aIndex.isValid() || static_cast<std::size_t>(aIndex.row()) >= Shown.size()) {
				return { };
			}
			const auto item = Shown[static_cast<std::size_t>(aIndex.row())];
			switch (aRole) {
			case Qt::DisplayRole:
			case Qt::AccessibleTextRole:
				return Owner.accessible_text(item);
			case Qt::ToolTipRole:
				return Owner.Items[item]->Header ? QVariant{ Owner.Items[item]->Path } : QVariant{ };
			default:
				return { };
			}
		}

		/// \brief Shows exactly these items, which are in order.
		void apply(const std::vector<std::size_t>& aShown, const bool aReset)
		{
			if (aReset) {
				beginResetModel();
				Shown = aShown;
				endResetModel();
				return;
			}
			auto at   = std::size_t{ 0U };
			auto next = std::size_t{ 0U };
			while (at < Shown.size() || next < aShown.size()) {
				if (next == aShown.size() || (at < Shown.size() && Shown[at] < aShown[next])) {
					auto last = at;
					while (last + 1U < Shown.size() && (next == aShown.size() || Shown[last + 1U] < aShown[next])) {
						++last;
					}
					beginRemoveRows({ }, static_cast<int>(at), static_cast<int>(last));
					Shown.erase(Shown.begin() + static_cast<std::ptrdiff_t>(at), Shown.begin() + static_cast<std::ptrdiff_t>(last) + 1);
					endRemoveRows();
				} else if (at == Shown.size() || Shown[at] > aShown[next]) {
					auto last = next;
					while (last + 1U < aShown.size() && (at == Shown.size() || aShown[last + 1U] < Shown[at])) {
						++last;
					}
					beginInsertRows({ }, static_cast<int>(at), static_cast<int>(at + (last - next)));
					Shown.insert(Shown.begin() + static_cast<std::ptrdiff_t>(at), aShown.begin() + static_cast<std::ptrdiff_t>(next), aShown.begin() + static_cast<std::ptrdiff_t>(last) + 1);
					endInsertRows();
					at += last - next + 1U;
					next = last + 1U;
				} else {
					++at;
					++next;
				}
			}
			if (!Shown.empty()) {
				Q_EMIT dataChanged(index(0), index(static_cast<int>(Shown.size()) - 1));
			}
		}

		std::vector<std::size_t> Shown;

	private:
		conversation_finder& Owner;
	};

	/// \brief Draws one item as the prototype does.
	class finder_delegate final : public QStyledItemDelegate
	{
	public:
		finder_delegate(conversation_finder& aOwner, finder_model& aModel, QObject* aParent)
			: QStyledItemDelegate{ aParent }
			, Owner{ aOwner }
			, Model{ aModel }
		{
		}

		void paint(QPainter* aPainter, const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const override
		{
			const auto row = static_cast<std::size_t>(aIndex.row());
			if (row >= Model.Shown.size()) {
				return;
			}
			const auto* const view    = qobject_cast<const QAbstractItemView*>(aOption.widget);
			const auto        focused = view != nullptr && view->hasFocus() && view->currentIndex() == aIndex;
			const auto        item    = Model.Shown[row];
			Owner.paint_item(*aPainter, item, aOption.rect, Owner.HoveredItem == item, focused);
		}

		[[nodiscard]] auto sizeHint(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const -> QSize override
		{
			const auto row = static_cast<std::size_t>(aIndex.row());
			if (row >= Model.Shown.size()) {
				return QSize{ aOption.rect.width(), row_height };
			}
			const auto item = Model.Shown[row];
			if (Owner.Items[item]->Header) {
				// Owner amendment, 2026-12-09: the band, and space above it
				// to part it from the file before.
				return QSize{ aOption.rect.width(), row > 0U ? header_height : discuss_page::file_band_height + 4 };
			}
			// RFC-BPR-0146. A post open under its line holds its words.
			return QSize{ aOption.rect.width(), Owner.item_height(item, Owner.viewport_width(aOption.rect.width())) };
		}

	private:
		conversation_finder& Owner;
		finder_model&        Model;
	};

	/// \brief The list: lines, a header that stays at the top while its file's
	/// lines scroll under it, pointer gestures and the finder's keys.
	class finder_list final : public QListView
	{
	public:
		finder_list(conversation_finder& aOwner, QWidget* aParent)
			: QListView{ aParent }
			, Owner{ aOwner }
		{
			setObjectName(QStringLiteral("threadFinderList"));
			setAccessibleName(QStringLiteral("Threads in the pull request, as trees, by file"));
			setFrameShape(QFrame::NoFrame);
			setSelectionMode(QAbstractItemView::SingleSelection);
			setVerticalScrollMode(QAbstractItemView::ScrollPerPixel);
			setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
			setUniformItemSizes(false);
			setMouseTracking(true);
			viewport()->setMouseTracking(true);
			setFocusPolicy(Qt::StrongFocus);
			setEditTriggers(QAbstractItemView::NoEditTriggers);
		}

		/// The header drawn over the top of the list, while one is.
		QString StickyPath;
		QRect   StickyRect;

	protected:
		void paintEvent(QPaintEvent* aEvent) override
		{
			QListView::paintEvent(aEvent);
			{
				// RFC-BPR-0146. The bead on the hovered rail stands over the
				// lines it joins.
				auto painter = QPainter{ viewport() };
				Owner.paint_overlay(painter);
			}
			StickyPath.clear();
			StickyRect     = { };
			const auto top = indexAt(QPoint{ 1, 1 });
			if (!top.isValid()) {
				return;
			}
			const auto& shown  = Owner.Model->Shown;
			auto        header = top.row();
			while (header >= 0 && !Owner.Items[shown[static_cast<std::size_t>(header)]]->Header) {
				--header;
			}
			if (header < 0) {
				return;
			}
			constexpr auto band = discuss_page::file_band_height;
			const auto     own  = visualRect(model()->index(header, 0));
			if (own.bottom() - band + 1 >= 0) {
				return;
			}
			auto y = 0;
			for (auto next = top.row() + 1; next < static_cast<int>(shown.size()); ++next) {
				if (Owner.Items[shown[static_cast<std::size_t>(next)]]->Header) {
					const auto box = visualRect(model()->index(next, 0)).bottom() - band + 1;
					if (box < band) {
						y = box - band;
					}
					break;
				}
			}
			const auto& path    = Owner.Items[shown[static_cast<std::size_t>(header)]]->Path;
			auto        painter = QPainter{ viewport() };
			StickyRect          = QRect{ 0, y, viewport()->width(), band };
			StickyPath          = path;
			painter.fillRect(StickyRect, palette().color(QPalette::Active, QPalette::Base));
			Owner.paint_header(painter, path, StickyRect, false, false);
		}

		void mousePressEvent(QMouseEvent* aEvent) override
		{
			if (aEvent->button() != Qt::LeftButton) {
				QListView::mousePressEvent(aEvent);
				return;
			}
			const auto point = aEvent->position().toPoint();
			if (!StickyRect.isEmpty() && StickyRect.contains(point)) {
				Owner.toggle_fold(StickyPath);
				return;
			}
			const auto index = indexAt(point);
			if (!index.isValid()) {
				QListView::mousePressEvent(aEvent);
				return;
			}
			const auto item = Owner.Model->Shown[static_cast<std::size_t>(index.row())];
			const auto key  = Owner.Items[item]->Key;
			// RFC-BPR-0146 AC12. A press never scrolls the list.
			setAutoScroll(false);
			setCurrentIndex(index);
			setAutoScroll(true);
			Owner.KeyboardRing = false;
			if (Owner.Items[item]->Header) {
				Owner.toggle_fold(Owner.Items[item]->Path);
				return;
			}
			// A rail folds the post it comes from, before anything on the
			// line it runs beside.
			if (const auto rail = Owner.rail_at(point); rail.has_value()) {
				Owner.toggle_rail(rail->first, rail->second, Owner.post_key(rail->first, rail->second));
				return;
			}
			const auto geometry = Owner.geometry_of(item, visualRect(index));
			if (Owner.Items[item]->More) {
				if (geometry.More.contains(point)) {
					Owner.toggle_rail(Owner.Items[item]->Conversation, Owner.Items[item]->Post, Owner.post_key(Owner.Items[item]->Conversation, Owner.Items[item]->Post));
				}
				return;
			}
			if (geometry.Disclosure.contains(point)) {
				Owner.toggle_thread_at(Owner.Items[item]->Conversation, key);
				return;
			}
			for (std::size_t at = 0U; at < geometry.Actions.size(); ++at) {
				if (geometry.Actions[at].contains(point)) {
					Owner.act(item, static_cast<finder_post_action>(at));
					return;
				}
			}
			if (geometry.Body.contains(point)) {
				// The open words are for reading; a press in them changes nothing.
				return;
			}
			// RFC-BPR-0146 (owner, 2026-12-08). One click opens or closes the
			// post under its line.
			Owner.toggle_post_at(item);
		}

		/// [[BPR-1582]]. A double click opens the post in Review; a comment
		/// not on a file has no place there.
		void mouseDoubleClickEvent(QMouseEvent* aEvent) override
		{
			if (aEvent->button() != Qt::LeftButton) {
				QListView::mouseDoubleClickEvent(aEvent);
				return;
			}
			const auto point = aEvent->position().toPoint();
			const auto index = indexAt(point);
			if (!index.isValid() || (!StickyPath.isEmpty() && StickyRect.contains(point)) || Owner.rail_at(point).has_value()) {
				return;
			}
			const auto item = Owner.Model->Shown[static_cast<std::size_t>(index.row())];
			if (Owner.Items[item]->Header || Owner.Items[item]->More) {
				return;
			}
			const auto geometry = Owner.geometry_of(item, visualRect(index));
			if (geometry.Disclosure.contains(point) || geometry.Body.contains(point)
				|| std::ranges::any_of(geometry.Actions, [point](const QRect& aAction) { return aAction.contains(point); })) {
				return;
			}
			if (!Owner.Conversations[Owner.Items[item]->Conversation].Path.isEmpty()) {
				Owner.pick(item, core::workbench_thread_destination::review);
			}
		}

		void mouseMoveEvent(QMouseEvent* aEvent) override
		{
			QListView::mouseMoveEvent(aEvent);
			const auto point = aEvent->position().toPoint();
			const auto index = indexAt(point);
			auto       item  = std::optional<std::size_t>{ };
			auto       rail  = std::optional<std::pair<std::size_t, std::size_t>>{ };
			auto       over  = false;
			auto       more  = false;
			auto       act   = std::optional<finder_post_action>{ };
			if (index.isValid() && !(StickyRect.contains(point) && !StickyPath.isEmpty())) {
				rail = Owner.rail_at(point);
				if (!rail.has_value()) {
					item = Owner.Model->Shown[static_cast<std::size_t>(index.row())];
					if (!Owner.Items[*item]->Header) {
						const auto geometry = Owner.geometry_of(*item, visualRect(index));
						over                = geometry.Disclosure.contains(point);
						more                = geometry.More.contains(point);
						for (std::size_t at = 0U; at < geometry.Actions.size(); ++at) {
							if (geometry.Actions[at].contains(point)) {
								act = static_cast<finder_post_action>(at);
							}
						}
					}
				}
			}
			if (over != Owner.HoveredDisclosure || more != Owner.HoveredMore || act != Owner.HoveredAction) {
				Owner.HoveredDisclosure = over;
				Owner.HoveredMore       = more;
				Owner.HoveredAction     = act;
				viewport()->update();
			}
			Owner.set_hover(item, rail);
			viewport()->setCursor(rail.has_value() || (item.has_value() && !Owner.Items[*item]->Header && (!Owner.Items[*item]->More || more)) ? Qt::PointingHandCursor
																																			   : Qt::ArrowCursor);
		}

		void leaveEvent(QEvent* aEvent) override
		{
			QListView::leaveEvent(aEvent);
			Owner.HoveredDisclosure = false;
			Owner.HoveredMore       = false;
			Owner.HoveredAction.reset();
			Owner.set_hover(std::nullopt, std::nullopt);
			viewport()->update();
		}

		/// [[BPR-1356]]. The row menu: a right click opens it on the line
		/// under the pointer, the menu key on the cursor's line.
		void contextMenuEvent(QContextMenuEvent* aEvent) override
		{
			if (aEvent->reason() != QContextMenuEvent::Mouse) {
				if (const auto at = Owner.item_index(Owner.Cursor); at.has_value()) {
					const auto rect = visualRect(model()->index(static_cast<int>(*at), 0));
					Owner.popup_menu(Owner.Model->Shown[*at], viewport()->mapToGlobal(QPoint{ rect.left() + 48, rect.bottom() }));
				}
				aEvent->accept();
				return;
			}
			const auto point = aEvent->pos();
			const auto index = indexAt(point);
			if (!index.isValid() || (!StickyPath.isEmpty() && StickyRect.contains(point))) {
				aEvent->ignore();
				return;
			}
			const auto item = Owner.Model->Shown[static_cast<std::size_t>(index.row())];
			if (Owner.Items[item]->Header || Owner.Items[item]->More) {
				aEvent->ignore();
				return;
			}
			setCurrentIndex(index);
			Owner.popup_menu(item, aEvent->globalPos());
			aEvent->accept();
		}

		void keyPressEvent(QKeyEvent* aEvent) override
		{
			if (Owner.handle_key(*aEvent, false)) {
				aEvent->accept();
				return;
			}
			QListView::keyPressEvent(aEvent);
		}

		void focusInEvent(QFocusEvent* aEvent) override
		{
			QListView::focusInEvent(aEvent);
			viewport()->update();
		}

		void focusOutEvent(QFocusEvent* aEvent) override
		{
			QListView::focusOutEvent(aEvent);
			viewport()->update();
		}

		void scrollContentsBy(const int aDx, const int aDy) override
		{
			QListView::scrollContentsBy(aDx, aDy);
		}

		void resizeEvent(QResizeEvent* aEvent) override
		{
			QListView::resizeEvent(aEvent);
			// An open post wraps its words to the new width.
			if (aEvent->size().width() != aEvent->oldSize().width() && !Owner.OpenPost.empty()) {
				scheduleDelayedItemsLayout();
			}
		}

	public:
		/// RFC-BPR-0146. The rows' height, without the space under them.
		[[nodiscard]] auto content_height() const -> int
		{
			return contentsSize().height();
		}

		/// RFC-BPR-0146. Where a row starts in the content.
		[[nodiscard]] auto content_top(const QModelIndex& aIndex) const -> int
		{
			return rectForIndex(aIndex).top();
		}

		/// RFC-BPR-0146. The scroll range with the space under the last row
		/// that keeps the row acted on in place.
		void apply_space()
		{
			const auto [low, high] = core::discuss_list_range(Owner.Space, content_height(), viewport()->height());
			verticalScrollBar()->setRange(low, high);
		}

		/// RFC-BPR-0146 AC12, as amended 2026-12-08. Lays the rows out again
		/// after a post opened or closed, scrolling by what moved above
		/// \p aKey's row so it keeps its place on screen where the list can
		/// scroll; where it cannot, the row moves up and no space is made
		/// above the first row. \p aChange, when given, runs between the two
		/// measurements, so rows it shows or hides are counted.
		void relayout_keeping(const std::string& aKey, const std::function<void()>& aChange = { })
		{
			const auto before = Owner.item_index(aKey);
			const auto top    = before.has_value() ? content_top(model()->index(static_cast<int>(*before), 0)) : 0;
			const auto value  = verticalScrollBar()->value();
			Anchoring         = true;
			if (aChange) {
				aChange();
			}
			doItemsLayout();
			Anchoring        = false;
			const auto after = Owner.item_index(aKey);
			const auto shift = before.has_value() && after.has_value() ? content_top(model()->index(static_cast<int>(*after), 0)) - top : 0;
			const auto kept  = core::keep_list_row(value, shift, content_height(), viewport()->height());
			Owner.Space      = kept.Space;
			const QSignalBlocker blocker{ verticalScrollBar() };
			apply_space();
			verticalScrollBar()->setValue(kept.Value);
			QListView::scrollContentsBy(0, 0);
			viewport()->update();
		}

		bool Anchoring = false;

	protected:
		void updateGeometries() override
		{
			// The base clamps the value into its own range, which has no
			// room under the last row: the value is kept across it, and only
			// the space's range bounds it.
			const auto value = verticalScrollBar()->value();
			{
				const QSignalBlocker blocker{ verticalScrollBar() };
				QListView::updateGeometries();
				if (Anchoring) {
					// The value holds while the rows move; the range is set after.
					verticalScrollBar()->setRange(0, std::max(value, verticalScrollBar()->maximum()) + content_height());
					verticalScrollBar()->setValue(value);
					return;
				}
				apply_space();
				verticalScrollBar()->setValue(value);
			}
			if (verticalScrollBar()->value() != value) {
				viewport()->update();
			}
		}

	private:
		conversation_finder& Owner;
	};

	/// \brief A filter chip: its glyph or mark, its count, and a chevron when
	/// it opens a menu.
	class finder_chip final : public QAbstractButton
	{
	public:
		finder_chip(const conversation_glyph aGlyph, const bool aMenu, QWidget* aParent)
			: QAbstractButton{ aParent }
			, Glyph{ aGlyph }
			, Menu{ aMenu }
		{
			setCheckable(!aMenu);
			setFocusPolicy(Qt::StrongFocus);
			setCursor(Qt::PointingHandCursor);
			setAttribute(Qt::WA_Hover, true);
		}

		void set_colours(const note_colours& aColours, const feedback_mark_theme& aTheme)
		{
			Colours = aColours;
			Theme   = aTheme;
			update();
		}

		void set_count(const QString& aCount)
		{
			if (Count != aCount) {
				Count = aCount;
				updateGeometry();
				update();
			}
		}

		/// RFC-BPR-0127. Words the chip may show, so it keeps the widest's
		/// width and nothing beside it moves when a choice changes it.
		void set_reserve(QStringList aReserve)
		{
			if (Reserve != aReserve) {
				Reserve = std::move(aReserve);
				updateGeometry();
			}
		}

		void set_glyph(const conversation_glyph aGlyph)
		{
			if (Glyph != aGlyph) {
				Glyph = aGlyph;
				update();
			}
		}

		void set_mark(const std::optional<core::feedback_label> aLabel)
		{
			if (Label != aLabel) {
				Label = aLabel;
				update();
			}
		}

		void set_on(const bool aOn)
		{
			On = aOn;
			update();
		}

		[[nodiscard]] auto on() const noexcept -> bool
		{
			return isCheckable() ? isChecked() : On;
		}

		[[nodiscard]] auto sizeHint() const -> QSize override
		{
			auto       width   = 9 + 16 + 9;
			const auto metrics = QFontMetrics{ weighted(font(), QFont::DemiBold) };
			auto       words   = Count.isEmpty() ? 0 : metrics.horizontalAdvance(Count);
			for (const auto& reserve : Reserve) {
				words = std::max(words, metrics.horizontalAdvance(reserve));
			}
			if (words != 0) {
				width += 5 + words;
			}
			if (Menu) {
				width += 5 + 12;
			}
			return QSize{ width, chip_height };
		}

		[[nodiscard]] auto minimumSizeHint() const -> QSize override
		{
			return sizeHint();
		}

	protected:
		void paintEvent(QPaintEvent* /*aEvent*/) override
		{
			auto painter = QPainter{ this };
			painter.setRenderHint(QPainter::Antialiasing, true);
			const auto hovered = underMouse() && isEnabled();
			const auto box     = QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5);
			auto       fill    = on() ? signal_soft(Colours) : hovered ? Colours.Hover
																	   : QColor{ Qt::transparent };
			auto       edge    = on() ? blend(Colours.Signal, Colours.Rule, 0.45) : hovered ? Colours.Rule2
																							: Colours.Rule;
			painter.setPen(QPen{ edge, 1.0 });
			painter.setBrush(fill);
			painter.drawRoundedRect(box, 7.0, 7.0);
			if (hasFocus()) {
				painter.setPen(QPen{ Colours.Signal, 2.0 });
				painter.setBrush(Qt::NoBrush);
				painter.drawRoundedRect(box.adjusted(-1.0, -1.0, 1.0, 1.0), 8.0, 8.0);
			}
			const auto ink = !isEnabled() ? Colours.Faint : on() || hovered ? Colours.Ink
																			: Colours.Ink2;
			auto       x   = 9;
			const auto top = (height() - 16) / 2;
			if (Label.has_value()) {
				paint_feedback_mark(painter, QRectF{ static_cast<qreal>(x), static_cast<qreal>(top), 16.0, 16.0 }, *Label, { },
									feedback_mark_colours_for(Theme, *Label, palette()));
			} else {
				paint_conversation_glyph(painter, QRectF{ static_cast<qreal>(x), static_cast<qreal>(top), 16.0, 16.0 }, Glyph, ink);
			}
			x += 16;
			if (!Count.isEmpty()) {
				x += 5;
				const auto bold = weighted(font(), QFont::DemiBold);
				painter.setFont(bold);
				painter.setPen(Glyph == conversation_glyph::only_new && isEnabled() ? Colours.New : ink);
				const auto width = QFontMetrics{ bold }.horizontalAdvance(Count);
				painter.drawText(QRect{ x, 0, width + 1, height() }, Qt::AlignLeft | Qt::AlignVCenter, Count);
				x += width;
			}
			if (Menu) {
				// The arrow keeps the chip's right edge, whatever its words.
				x = std::max(x + 5, width() - 9 - 12);
				painter.setOpacity(0.7);
				paint_conversation_glyph(painter, QRectF{ static_cast<qreal>(x), (height() - 12) / 2.0, 12.0, 12.0 }, conversation_glyph::down, ink);
			}
		}

		auto event(QEvent* aEvent) -> bool override
		{
			if (aEvent->type() == QEvent::HoverEnter || aEvent->type() == QEvent::HoverLeave) {
				update();
			}
			return QAbstractButton::event(aEvent);
		}

	private:
		conversation_glyph                  Glyph;
		bool                                Menu = false;
		bool                                On   = false;
		QString                             Count;
		QStringList                         Reserve;
		std::optional<core::feedback_label> Label;
		note_colours                        Colours;
		feedback_mark_theme                 Theme;
	};

	/// \brief The search field's frame: its lens, the field, Clear and ⌘J.
	class finder_search_box final : public QWidget
	{
	public:
		explicit finder_search_box(QWidget* aParent)
			: QWidget{ aParent }
		{
			setObjectName(QStringLiteral("threadFinderSearchBox"));
			Field = new QLineEdit{ this };
			Field->setObjectName(QStringLiteral("threadFinderSearch"));
			Field->setFrame(false);
			Field->setPlaceholderText(QStringLiteral("Find a thread"));
			Field->setAccessibleName(QStringLiteral("Find a thread: words, a person, a file or a line"));
			Field->setAttribute(Qt::WA_MacShowFocusRect, false);
			auto* const clear = new quiet_tool_button{ this };
			clear->set_surface(QPalette::Base);
			Clear = clear;
			Clear->setObjectName(QStringLiteral("threadFinderClear"));
			Clear->setAutoRaise(true);
			Clear->setIconSize(QSize{ 14, 14 });
			Clear->setFocusPolicy(Qt::NoFocus);
			Clear->setToolTip(QStringLiteral("Clear (Esc)"));
			Clear->setAccessibleName(QStringLiteral("Clear the search"));
			Clear->hide();
			auto* const row = new QHBoxLayout{ this };
			row->setContentsMargins(30, 0, 8, 0);
			row->setSpacing(4);
			row->addWidget(Field, 1);
			row->addWidget(Clear);
			Key = new QLabel{ this };
			Key->setObjectName(QStringLiteral("threadFinderKey"));
			Key->setToolTip(QStringLiteral("Find a thread (%1)").arg(QKeySequence{ QKeySequence::Find }.toString(QKeySequence::NativeText)));
			row->addWidget(Key);
			// As tall as the chips beside it, so List's bar is as tall as Cards'.
			setFixedHeight(discuss_page::control_height);
			setMaximumWidth(search_maximum);
			// Owner amendment, 2026-12-09: on Discuss's one bar it narrows
			// for Only this file's picker before anything wraps.
			setMinimumWidth(120);
			QObject::connect(Field, &QLineEdit::textChanged, Clear, [this](const QString& aText) { Clear->setVisible(!aText.isEmpty()); });
			QObject::connect(Clear, &QToolButton::clicked, Field, [this] {
				Field->clear();
				Field->setFocus(Qt::OtherFocusReason);
			});
		}

		void set_colours(const note_colours& aColours, const QString& aKey)
		{
			Colours = aColours;
			Clear->setIcon(conversation_icon(conversation_glyph::unresolve, aColours.Faint));
			auto palette = Field->palette();
			palette.setColor(QPalette::Base, Qt::transparent);
			palette.setColor(QPalette::Text, aColours.Ink);
			palette.setColor(QPalette::PlaceholderText, aColours.Faint);
			Field->setPalette(palette);
			Key->setText(aKey);
			auto keyPalette = Key->palette();
			keyPalette.setColor(QPalette::WindowText, aColours.Faint);
			Key->setPalette(keyPalette);
			Key->setFont(weighted(sized(font(), 0.85), QFont::DemiBold));
			Key->setContentsMargins(5, 1, 5, 1);
			update();
		}

		QLineEdit*   Field = nullptr;
		QToolButton* Clear = nullptr;
		QLabel*      Key   = nullptr;

	protected:
		void paintEvent(QPaintEvent* /*aEvent*/) override
		{
			auto painter = QPainter{ this };
			painter.setRenderHint(QPainter::Antialiasing, true);
			const auto focused = Field->hasFocus();
			const auto box     = QRectF{ rect() }.adjusted(0.5, 0.5, -0.5, -0.5);
			if (focused) {
				painter.setPen(QPen{ alpha(Colours.Signal, 0.2), 3.0 });
				painter.setBrush(Qt::NoBrush);
				painter.drawRoundedRect(box.adjusted(-1.0, -1.0, 1.0, 1.0), 9.0, 9.0);
			}
			painter.setPen(QPen{ focused ? Colours.Signal : Colours.Rule2, 1.0 });
			painter.setBrush(Colours.CodeBackground.isValid() ? Colours.CodeBackground : Colours.Panel);
			painter.drawRoundedRect(box, 8.0, 8.0);
			paint_conversation_glyph(painter, QRectF{ 10.0, (height() - 16) / 2.0, 16.0, 16.0 }, conversation_glyph::search, Colours.Faint);
			// The key, as a keycap.
			const auto key = Key->geometry();
			painter.setPen(QPen{ Colours.Rule2, 1.0 });
			painter.setBrush(Qt::NoBrush);
			painter.drawRoundedRect(QRectF{ key }.adjusted(0.5, 3.5, -0.5, -3.5), 4.0, 4.0);
		}

	private:
		note_colours Colours;
	};

	conversation_finder::conversation_finder(QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("threadFinder"));
		setAccessibleName(QStringLiteral("Tree"));
		setAccessibleDescription(QStringLiteral("Every thread in the pull request as a tree, one line per post, grouped by file. A click opens a post "
												"under its line; a double click or Return reads it in Review."));
		setAutoFillBackground(true);
		setBackgroundRole(discuss_page::ground);
		MarkTheme = default_feedback_mark_theme(palette());

		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(0, 0, 0, 0);
		column->setSpacing(0);
		// RFC-BPR-0146 ([[BPR-2576]]). The page's bar: Cards' band, on the
		// frame both layouts share (`discuss_page`).
		Bar = new discuss_band{ this };
		Bar->setObjectName(QStringLiteral("threadFinderBar"));
		auto* const bar = new QHBoxLayout{ Bar };
		bar->setContentsMargins(discuss_page::bar_side, discuss_page::bar_edge, discuss_page::bar_side, discuss_page::bar_edge);
		bar->setSpacing(discuss_page::bar_spacing);
		auto* const searchBox = new finder_search_box{ Bar };
		Search                = searchBox->Field;
		bar->addWidget(searchBox, 1);
		OnlyNew = new finder_chip{ conversation_glyph::only_new, false, Bar };
		OnlyNew->setObjectName(QStringLiteral("threadFinderOnlyNew"));
		HideResolved = new finder_chip{ conversation_glyph::hide_resolved, false, Bar };
		HideResolved->setObjectName(QStringLiteral("threadFinderHideResolved"));
		HideResolved->setToolTip(QStringLiteral("Hide resolved threads"));
		HideResolved->setAccessibleName(HideResolved->toolTip());
		// [[BPR-2504]]. The owner, 2026-12-04: "hide bot threads with no
		// human comments as a filter option". Beside Hide resolved, off until
		// chosen; a bot is who Discuss folds as one.
		HideBots = new finder_chip{ conversation_glyph::bot, false, Bar };
		HideBots->setObjectName(QStringLiteral("threadFinderHideBots"));
		HideBots->setAccessibleDescription(QStringLiteral("A bot is a GitHub App, or an author you marked as one in this repository."));
		LabelChip = new finder_chip{ conversation_glyph::tag, true, Bar };
		LabelChip->setObjectName(QStringLiteral("threadFinderLabel"));
		bar->addWidget(OnlyNew);
		bar->addWidget(HideResolved);
		bar->addWidget(HideBots);
		bar->addWidget(LabelChip);
		// [[BPR-2092]]. My drafts: only my drafts, with how many.
		// RFC-BPR-0127 ([[BPR-2159]]). It became the state filter: All,
		// Published, Draft or Local, each with its count.
		DraftsChip = new finder_chip{ conversation_glyph::comment, true, Bar };
		DraftsChip->setObjectName(QStringLiteral("threadFinderMyDrafts"));
		bar->addWidget(DraftsChip);
		bar->addStretch(0);
		column->addWidget(Bar);

		Pages = new QStackedWidget{ this };
		Pages->setObjectName(QStringLiteral("threadFinderPages"));
		List  = new finder_list{ *this, Pages };
		Model = new finder_model{ *this };
		List->setModel(Model);
		List->setItemDelegate(new finder_delegate{ *this, *Model, List });
		List->viewport()->setAutoFillBackground(true);
		List->viewport()->setBackgroundRole(discuss_page::ground);
		Pages->addWidget(List);
		List->setAccessibleDescription(QStringLiteral("Up and Down move between posts, Left goes to the post answered and Right to the first reply; "
													  "Space opens a post under its line; Return or a double click opens it in Review"));
		// RFC-BPR-0146 AC12. The space under the last row goes once it is
		// out of sight.
		connect(List->verticalScrollBar(), &QScrollBar::valueChanged, this, [this](const int aValue) {
			if (List->Anchoring) {
				return;
			}
			const auto spent = core::spend_list_space(aValue, Space, List->content_height(), List->viewport()->height());
			if (spent != Space) {
				Space = spent;
				List->apply_space();
			}
		});
		// The button's name, directly below it; a file's header names its path.
		anchor_tooltips(*List->viewport(), [this](const QPoint aPosition) -> std::optional<anchored_tooltip_target> {
			const auto index = List->indexAt(aPosition);
			if (!index.isValid()) {
				return std::nullopt;
			}
			const auto item = Model->Shown[static_cast<std::size_t>(index.row())];
			const auto rect = List->visualRect(index);
			if (Items[item]->Header) {
				return anchored_tooltip_target{ .Anchor = rect, .Text = Items[item]->Path };
			}
			if (const auto rail = rail_at(aPosition); rail.has_value()) {
				const auto& conversation = Conversations[rail->first];
				const auto  who          = shown_author(conversation.Posts[rail->second].Author);
				// The rail to a stub unfolds what it holds.
				const auto stub = rail->second == 0U ? !core::discuss_thread_open(Expansion, conversation.Id) : FoldedPosts.contains(post_key(rail->first, rail->second));
				return anchored_tooltip_target{
					.Anchor = QRect{ aPosition.x() - 8, aPosition.y() - 8, 16, 16 },
					.Text   = rail->second == 0U ? (stub ? QStringLiteral("Open this thread") : QStringLiteral("Close this thread"))
												 : (stub ? QStringLiteral("Show %1's replies").arg(who) : QStringLiteral("Fold %1's replies").arg(who)),
				};
			}
			const auto geometry = geometry_of(item, rect);
			if (!Items[item]->More && Conversations[Items[item]->Conversation].Posts[Items[item]->Post].Label.has_value() && geometry.Label.contains(aPosition)) {
				// The label's mark says its word.
				return anchored_tooltip_target{ .Anchor = geometry.Label, .Text = feedback_label_text(*Conversations[Items[item]->Conversation].Posts[Items[item]->Post].Label) };
			}
			if (!geometry.Disclosure.contains(aPosition)) {
				return std::nullopt;
			}
			const auto open = core::discuss_thread_open(Expansion, Conversations[Items[item]->Conversation].Id);
			return anchored_tooltip_target{
				.Anchor = geometry.Disclosure,
				.Text   = open ? QStringLiteral("Close this thread") : QStringLiteral("Open this thread: every post on its line"),
			};
		});
		const auto makeEmpty = [this](const QString& aName, const QString& aText, const QString& aButton) {
			auto* const page = new QWidget{ Pages };
			page->setObjectName(aName);
			auto* const layout = new QVBoxLayout{ page };
			layout->setContentsMargins(22, 40, 22, 22);
			layout->setSpacing(10);
			auto* const text = new QLabel{ aText, page };
			text->setObjectName(aName + QStringLiteral("Text"));
			text->setWordWrap(true);
			text->setForegroundRole(QPalette::PlaceholderText);
			layout->addWidget(text);
			if (!aButton.isEmpty()) {
				auto* const button = new quiet_push_button{ aButton, page };
				button->setObjectName(aName + QStringLiteral("Reset"));
				QObject::connect(button, &QPushButton::clicked, this, [this] {
					set_filters({ });
					tell_filter_choice();
					Search->setFocus(Qt::OtherFocusReason);
				});
				layout->addWidget(button, 0, Qt::AlignLeft);
			}
			layout->addStretch(1);
			Pages->addWidget(page);
			return page;
		};
		Empty      = makeEmpty(QStringLiteral("threadFinderEmpty"), QStringLiteral("No thread matches."), QStringLiteral("Show all threads"));
		NoneOnFile = makeEmpty(QStringLiteral("threadFinderNoneOnFile"),
							   QStringLiteral("No thread in this pull request is on a file. Discuss reads its comments and review summaries."), { });
		column->addWidget(Pages, 1);

		Search->installEventFilter(this);
		QObject::connect(Search, &QLineEdit::textChanged, this, [this](const QString& aText) {
			if (Filters.Search != aText) {
				Filters.Search = aText;
				apply_filters();
			}
		});
		QObject::connect(OnlyNew, &QAbstractButton::toggled, this, [this](const bool aOn) {
			if (Filters.OnlyNew != aOn) {
				Filters.OnlyNew = aOn;
				apply_filters();
			}
		});
		QObject::connect(HideResolved, &QAbstractButton::toggled, this, [this](const bool aOn) {
			if (Filters.HideResolved != aOn) {
				Filters.HideResolved = aOn;
				apply_filters();
			}
		});
		QObject::connect(HideBots, &QAbstractButton::toggled, this, [this](const bool aOn) {
			if (Filters.HideBots != aOn) {
				Filters.HideBots = aOn;
				apply_filters();
			}
		});
		// [[BPR-1844]]. A press or a key, never `set_filters`: only the
		// reviewer's own change is told, and so remembered.
		QObject::connect(OnlyNew, &QAbstractButton::clicked, this, [this] { tell_filter_choice(); });
		QObject::connect(HideResolved, &QAbstractButton::clicked, this, [this] { tell_filter_choice(); });
		QObject::connect(HideBots, &QAbstractButton::clicked, this, [this] { tell_filter_choice(); });
		QObject::connect(LabelChip, &QAbstractButton::clicked, this, [this] { open_label_menu(); });
		QObject::connect(DraftsChip, &QAbstractButton::clicked, this, [this] { open_state_menu(); });
		QObject::connect(List->selectionModel(), &QItemSelectionModel::currentChanged, this, [this](const QModelIndex& aCurrent) {
			const auto key = aCurrent.isValid() ? item_key(Model->Shown[static_cast<std::size_t>(aCurrent.row())]) : std::string{ };
			if (key != Cursor) {
				Cursor = key;
				if (KeyboardRing) {
					reshape_all();
				}
			}
		});
		refresh_colours();
		refresh_bar();
	}

	conversation_finder::~conversation_finder() = default;

	void conversation_finder::adopt(const std::vector<application::github_conversation_projection>& aForest)
	{
		if (Forest == aForest) {
			return;
		}
		Forest = aForest;
		Dirty  = true;
		if (shown_anywhere()) {
			refresh();
		}
	}

	void conversation_finder::clear()
	{
		Forest.clear();
		ReadState.clear();
		ProjectedResolutions.clear();
		ReadStateKnown = false;
		Labels.reset();
		LabelMembers.clear();
		Draft.reset();
		SavedDrafts.clear();
		LocalComments.clear();
		Reading = { };
		Filters = { };
		Folded.clear();
		Expansion = { };
		FoldedPosts.clear();
		OpenPost.clear();
		Cursor.clear();
		{
			const QSignalBlocker blocker{ Search };
			Search->clear();
		}
		Dirty = true;
		refresh();
	}

	void conversation_finder::set_read_state(std::vector<thread_read_state> aState)
	{
		if (ReadStateKnown && ReadState == aState) {
			return;
		}
		ReadState      = std::move(aState);
		ReadStateKnown = true;
		Dirty          = true;
		if (shown_anywhere()) {
			refresh();
		}
	}

	void conversation_finder::set_thread_read_state(const std::string& aThread, std::vector<std::string> aUnreadPosts)
	{
		auto found = std::ranges::find(ReadState, aThread, &thread_read_state::Thread);
		if (aUnreadPosts.empty()) {
			if (found == ReadState.end()) {
				return;
			}
			ReadState.erase(found);
		} else if (found == ReadState.end()) {
			ReadState.push_back({ .Thread = aThread, .UnreadPosts = std::move(aUnreadPosts) });
		} else if (found->UnreadPosts == aUnreadPosts) {
			return;
		} else {
			found->UnreadPosts = std::move(aUnreadPosts);
		}
		Dirty = true;
		if (shown_anywhere()) {
			refresh();
		}
	}

	void conversation_finder::present_thread_resolutions(std::map<std::string, bool> aResolved)
	{
		if (ProjectedResolutions == aResolved) {
			return;
		}
		ProjectedResolutions = std::move(aResolved);
		if (Dirty) {
			// The next rebuild lays them over the forest.
			return;
		}
		auto changed = false;
		for (auto& conversation : Conversations) {
			const auto projected = ProjectedResolutions.find(conversation.Id);
			if (projected != ProjectedResolutions.end() && conversation.Resolved != projected->second) {
				conversation.Resolved = projected->second;
				changed               = true;
			}
		}
		if (changed) {
			apply_filters();
			List->viewport()->update();
		}
	}

	void conversation_finder::set_viewer_login(const QString& aLogin)
	{
		if (Viewer == aLogin) {
			return;
		}
		Viewer = aLogin;
		Dirty  = true;
		if (shown_anywhere()) {
			refresh();
		}
	}

	void conversation_finder::set_author_bots(core::author_bot_marks aMarks)
	{
		if (BotMarks == aMarks) {
			return;
		}
		BotMarks = std::move(aMarks);
		if (Dirty) {
			// The next rebuild decides with them.
			return;
		}
		decide_bots();
		apply_filters();
	}

	auto conversation_finder::treats_as_bot(const std::string_view aLogin) const -> bool
	{
		return core::author_is_bot(aLogin, BotMarks);
	}

	void conversation_finder::decide_bots()
	{
		auto authors = std::vector<std::string>{ };
		auto views   = std::vector<std::string_view>{ };
		for (auto& conversation : Conversations) {
			authors.clear();
			for (const auto& post : conversation.Posts) {
				authors.push_back(post.Author.toStdString());
			}
			views.assign(authors.begin(), authors.end());
			conversation.BotsAlone = !conversation.Draft && core::bots_alone(views, BotMarks);
		}
	}

	void conversation_finder::set_labels(std::optional<application::conversation_labels_projection> aLabels)
	{
		if (Labels == aLabels) {
			return;
		}
		Labels = std::move(aLabels);
		LabelMembers.clear();
		if (Labels.has_value()) {
			for (const auto& listing : Labels->Labels) {
				LabelMembers[listing.Label] = std::set<std::string>{ listing.Conversations.begin(), listing.Conversations.end() };
			}
		}
		apply_filters();
	}

	void conversation_finder::set_label_marks(const feedback_mark_theme& aTheme)
	{
		MarkTheme = aTheme;
		refresh_colours();
	}

	void conversation_finder::set_colours(const QColor& aNew, const QColor& aRoute)
	{
		New   = aNew;
		Route = aRoute;
		refresh_colours();
	}

	void conversation_finder::set_code_font(const QFont& aFont)
	{
		CodeFont = aFont;
		List->viewport()->update();
	}

	void conversation_finder::set_saved_drafts(std::vector<finder_saved_draft> aDrafts)
	{
		std::erase_if(aDrafts, [](const finder_saved_draft& aDraft) { return aDraft.Path.isEmpty(); });
		if (SavedDrafts == aDrafts) {
			return;
		}
		SavedDrafts = std::move(aDrafts);
		Dirty       = true;
		if (shown_anywhere()) {
			refresh();
		} else {
			refresh_bar();
		}
	}

	auto conversation_finder::saved_drafts() const noexcept -> const std::vector<finder_saved_draft>&
	{
		return SavedDrafts;
	}

	auto conversation_finder::show_drafts(const QString& aPath) -> bool
	{
		return show_state(finder_state::draft, aPath);
	}

	void conversation_finder::set_local_comments(std::vector<finder_local_comment> aComments)
	{
		std::erase_if(aComments, [](const finder_local_comment& aComment) { return aComment.Path.isEmpty(); });
		if (LocalComments == aComments) {
			return;
		}
		LocalComments = std::move(aComments);
		Dirty         = true;
		if (shown_anywhere()) {
			refresh();
		} else {
			refresh_bar();
		}
	}

	auto conversation_finder::local_comments() const noexcept -> const std::vector<finder_local_comment>&
	{
		return LocalComments;
	}

	auto conversation_finder::state_count(const finder_state aState) -> std::size_t
	{
		refresh();
		return count_of(aState);
	}

	auto conversation_finder::count_of(const finder_state aState) const -> std::size_t
	{
		// The rows each choice shows, counted from the rows themselves.
		return static_cast<std::size_t>(std::ranges::count_if(Conversations, [aState](const finder_conversation& aConversation) {
			switch (aState) {
			case finder_state::all:       return true;
			case finder_state::published: return !aConversation.Draft;
			case finder_state::draft:     return aConversation.Draft && !aConversation.Local;
			case finder_state::local:     return aConversation.Local;
			}
			return false;
		}));
	}

	auto conversation_finder::show_state(const finder_state aState, const QString& aPath) -> bool
	{
		refresh();
		set_filters({ .State = aState });
		const auto inPath = [&aPath](const QString& aFile) {
			return aPath.isEmpty() || aFile == aPath || aFile.startsWith(aPath + QLatin1Char{ '/' });
		};
		const auto found = std::ranges::find_if(Conversations, [this, &inPath](const finder_conversation& aConversation) {
			return matches(aConversation) && inPath(aConversation.Path);
		});
		if (found == Conversations.end()) {
			return false;
		}
		Folded.erase(found->Path);
		apply_filters();
		return reveal(found->Id, std::string{ });
	}

	void conversation_finder::set_attention_colour(const QColor& aColour)
	{
		if (Attention == aColour) {
			return;
		}
		Attention = aColour;
		List->viewport()->update();
	}

	auto conversation_finder::drafts_button() const noexcept -> QAbstractButton*
	{
		return DraftsChip;
	}

	void conversation_finder::set_draft(std::optional<finder_draft> aDraft)
	{
		if (Draft == aDraft) {
			return;
		}
		Draft = std::move(aDraft);
		Dirty = true;
		if (shown_anywhere()) {
			refresh();
		}
	}

	void conversation_finder::set_reading(finder_reading aReading)
	{
		if (Reading == aReading) {
			return;
		}
		Reading = std::move(aReading);
		List->viewport()->update();
	}

	void conversation_finder::enter(const bool aFocusSearch)
	{
		refresh();
		// Start on the conversation being read, so Return goes back to it.
		if (const auto open = open_conversation(); open.has_value()) {
			const auto key = std::string{ row_key_prefix } + Conversations[*open].Id + "/" + Conversations[*open].Posts.front().Id;
			if (item_index(key).has_value()) {
				Cursor = key;
			}
		}
		// Owner amendment, 2026-12-09: Find sits on Discuss's one bar in
		// Cards, so the list is rebuilt while hidden and can come back on a
		// file's heading; Tree is entered on the first line under it.
		auto from = std::size_t{ 0U };
		if (const auto at = item_index(Cursor); at.has_value() && Items[Model->Shown[*at]]->Header) {
			from = *at;
			Cursor.clear();
		}
		if (!item_index(Cursor).has_value()) {
			Cursor.clear();
			for (auto row = from; row < Model->Shown.size(); ++row) {
				if (!Items[Model->Shown[row]]->Header) {
					Cursor = Items[Model->Shown[row]]->Key;
					break;
				}
			}
		}
		if (const auto at = item_index(Cursor); at.has_value()) {
			const auto index = Model->index(static_cast<int>(*at));
			List->setCurrentIndex(index);
			List->scrollTo(index, QAbstractItemView::PositionAtCenter);
		}
		if (!aFocusSearch) {
			List->setFocus(Qt::OtherFocusReason);
			return;
		}
		Search->setFocus(Qt::OtherFocusReason);
		Search->selectAll();
	}

	auto conversation_finder::reveal(const std::string& aThread, const std::string& aPost, bool* const aCleared) -> bool
	{
		refresh();
		const auto found = std::ranges::find(Conversations, aThread, &finder_conversation::Id);
		if (found == Conversations.end()) {
			return false;
		}
		const auto conversation = static_cast<std::size_t>(found - Conversations.begin());
		const auto named        = std::ranges::find(found->Posts, aPost, &finder_post::Id);
		const auto post         = aPost.empty() || named == found->Posts.end() ? std::size_t{ 0U } : static_cast<std::size_t>(named - found->Posts.begin());
		// RFC-BPR-0146. A reply shows in its open thread, every fold above it
		// undone.
		if (post != 0U) {
			Expansion = core::turn_discuss_thread(std::move(Expansion), aThread, true);
			for (const auto above : core::discuss_tree_branch(finder_tree_posts(found->Posts), post)) {
				if (above != post) {
					FoldedPosts.erase(post_key(conversation, above));
				}
			}
		}
		reshape(conversation);
		const auto target = item_of(conversation, post, false);
		if (!target.has_value()) {
			return false;
		}
		auto cleared = false;
		show_items(shown_items());
		if (std::ranges::find(Model->Shown, *target) == Model->Shown.end()) {
			// The line is hidden: the search, a filter or its folded file.
			cleared = true;
			Folded.erase(Items[*target]->Path);
			set_filters({ });
		}
		if (aCleared != nullptr) {
			*aCleared = cleared;
		}
		Cursor        = Items[*target]->Key;
		const auto at = item_index(Cursor);
		if (!at.has_value()) {
			return false;
		}
		const auto index = Model->index(static_cast<int>(*at));
		List->setCurrentIndex(index);
		List->scrollTo(index, QAbstractItemView::PositionAtCenter);
		List->setFocus(Qt::OtherFocusReason);
		List->viewport()->update();
		return true;
	}

	void conversation_finder::set_pick_dispatch(finder_pick_dispatch aDispatch)
	{
		PickDispatch = std::move(aDispatch);
	}

	void conversation_finder::set_leave_dispatch(std::function<void()> aDispatch)
	{
		LeaveDispatch = std::move(aDispatch);
	}

	auto conversation_finder::filters() const noexcept -> const finder_filters&
	{
		return Filters;
	}

	void conversation_finder::set_filters(finder_filters aFilters)
	{
		Filters = std::move(aFilters);
		{
			const QSignalBlocker search{ Search };
			const QSignalBlocker onlyNew{ OnlyNew };
			const QSignalBlocker hideResolved{ HideResolved };
			const QSignalBlocker hideBots{ HideBots };
			Search->setText(Filters.Search);
			OnlyNew->setChecked(Filters.OnlyNew);
			HideResolved->setChecked(Filters.HideResolved);
			HideBots->setChecked(Filters.HideBots);
		}
		apply_filters();
	}

	void conversation_finder::set_filter_choice_dispatch(std::function<void(core::view_filter_choice)> aDispatch)
	{
		FilterChoiceDispatch = std::move(aDispatch);
	}

	void conversation_finder::tell_filter_choice() const
	{
		if (FilterChoiceDispatch) {
			FilterChoiceDispatch(core::view_filter_choice{ .OnlyNew = Filters.OnlyNew, .HideResolved = Filters.HideResolved, .HideBots = Filters.HideBots });
		}
	}

	auto conversation_finder::conversations() const -> const std::vector<finder_conversation>&
	{
		return Conversations;
	}

	auto conversation_finder::shown_keys() const -> std::vector<std::string>
	{
		auto keys = std::vector<std::string>{ };
		keys.reserve(Model->Shown.size());
		for (const auto shown : Model->Shown) {
			keys.push_back(Items[shown]->Key);
		}
		return keys;
	}

	auto conversation_finder::cursor_key() const -> std::string
	{
		return Cursor;
	}

	auto conversation_finder::cursor_post() const -> std::string
	{
		const auto at = item_index(Cursor);
		if (!at.has_value()) {
			return { };
		}
		const auto& entry = *Items[Model->Shown[*at]];
		return entry.Header ? std::string{ } : Conversations[entry.Conversation].Posts[entry.Post].Id;
	}

	auto conversation_finder::row_rect(const std::string& aRowKey) const -> QRect
	{
		const auto at = item_index(aRowKey);
		return at.has_value() ? List->visualRect(Model->index(static_cast<int>(*at))) : QRect{ };
	}

	auto conversation_finder::label_counts() const -> std::map<core::feedback_label, std::size_t>
	{
		auto counts = std::map<core::feedback_label, std::size_t>{ };
		for (const auto& [label, members] : LabelMembers) {
			const auto count = static_cast<std::size_t>(std::ranges::count_if(Conversations, [&members](const finder_conversation& aConversation) {
				return members.contains(aConversation.Id);
			}));
			if (count > 0U) {
				counts[label] = count;
			}
		}
		return counts;
	}

	auto conversation_finder::excerpt_of(const finder_post& aPost) const -> const detail::note_preview&
	{
		if (const auto found = Excerpts.find(aPost.Words); found != Excerpts.end()) {
			return *found->second;
		}
		// Kept per words, not per post or width; a long session's are let go
		// together rather than one by one.
		if (Excerpts.size() >= 4096U) {
			Excerpts.clear();
		}
		const auto made = Excerpts.emplace(aPost.Words, std::make_shared<const detail::note_preview>(detail::preview_of(aPost.Words, 0))).first;
		return *made->second;
	}

	auto conversation_finder::row_words(const std::string& aRowKey) const -> finder_row_words
	{
		const auto at = item_index(aRowKey);
		if (!at.has_value() || Items[Model->Shown[*at]]->Header) {
			return { };
		}
		const auto  item     = Model->Shown[*at];
		const auto  geometry = geometry_of(item, List->visualRect(Model->index(static_cast<int>(*at))));
		const auto& entry    = *Items[item];
		if (entry.More) {
			return { };
		}
		const auto line  = row_line_of(excerpt_of(Conversations[entry.Conversation].Posts[entry.Post]), Filters.Search.trimmed(), font(), code_font_like(CodeFont, font(), 0.9), geometry.Words.width());
		auto       words = finder_row_words{ .Tokens = line.Tokens };
		for (const auto& run : line.Runs) {
			words.Text += run.Text;
			if (run.Code) {
				words.Code.push_back(run.Text);
			}
		}
		return words;
	}

	auto conversation_finder::row_text(const std::string& aRowKey) const -> QString
	{
		const auto at = item_index(aRowKey);
		return at.has_value() ? accessible_text(Model->Shown[*at]) : QString{ };
	}

	auto conversation_finder::search_field() const noexcept -> QLineEdit*
	{
		return Search;
	}

	auto conversation_finder::only_new_button() const noexcept -> QAbstractButton*
	{
		return OnlyNew;
	}

	auto conversation_finder::hide_resolved_button() const noexcept -> QAbstractButton*
	{
		return HideResolved;
	}

	auto conversation_finder::hide_bots_button() const noexcept -> QAbstractButton*
	{
		return HideBots;
	}

	auto conversation_finder::label_button() const noexcept -> QAbstractButton*
	{
		return LabelChip;
	}

	auto conversation_finder::list() const noexcept -> QListView*
	{
		return List;
	}

	auto conversation_finder::locate(const std::string& aIdentity) -> std::optional<finder_location>
	{
		refresh();
		for (const auto& conversation : Conversations) {
			if (conversation.Draft) {
				continue;
			}
			if (conversation.Id == aIdentity) {
				return finder_location{ .Thread = conversation.Id, .Post = conversation.Posts.front().Id, .Path = conversation.Path };
			}
			for (const auto& post : conversation.Posts) {
				if (post.Id == aIdentity) {
					return finder_location{ .Thread = conversation.Id, .Post = post.Id, .Path = conversation.Path };
				}
			}
		}
		return std::nullopt;
	}

	void conversation_finder::refresh()
	{
		if (!Dirty) {
			return;
		}
		rebuild();
	}

	auto conversation_finder::rebuilds() const noexcept -> std::uint64_t
	{
		return Rebuilds;
	}

	void conversation_finder::changeEvent(QEvent* const aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (aEvent->type() == QEvent::PaletteChange || aEvent->type() == QEvent::StyleChange || aEvent->type() == QEvent::FontChange) {
			refresh_colours();
		}
	}

	void conversation_finder::showEvent(QShowEvent* const aEvent)
	{
		QWidget::showEvent(aEvent);
		refresh();
	}

	void conversation_finder::hideEvent(QHideEvent* const aEvent)
	{
		QWidget::hideEvent(aEvent);
	}

	auto conversation_finder::eventFilter(QObject* const aWatched, QEvent* const aEvent) -> bool
	{
		if (aWatched == Search && aEvent->type() == QEvent::KeyPress) {
			if (handle_key(*static_cast<QKeyEvent*>(aEvent), true)) {
				return true;
			}
		}
		if (aWatched == Search && (aEvent->type() == QEvent::FocusIn || aEvent->type() == QEvent::FocusOut)) {
			if (Search->parentWidget() != nullptr) {
				Search->parentWidget()->update();
			}
			List->viewport()->update();
		}
		return QWidget::eventFilter(aWatched, aEvent);
	}

	void conversation_finder::rebuild()
	{
		Dirty = false;
		++Rebuilds;
		Now           = QDateTime::currentSecsSinceEpoch();
		Conversations = finder_conversations_of(Forest, ReadState, ReadStateKnown, Viewer);
		// [[BPR-1841]]. The core's projected resolution over the read's.
		for (auto& conversation : Conversations) {
			if (const auto projected = ProjectedResolutions.find(conversation.Id); projected != ProjectedResolutions.end()) {
				conversation.Resolved = projected->second;
			}
		}
		decide_bots();
		// [[BPR-2092]]. Every saved draft of mine, in its file's group, which
		// it opens when no thread does. The draft open in the drawer is its
		// saved row when it has one.
		auto savedOpen = false;
		for (const auto& saved : SavedDrafts) {
			auto draft     = finder_conversation{ };
			draft.Id       = std::string{ finder_saved_draft_prefix } + std::to_string(saved.Id);
			draft.Path     = saved.Path;
			draft.Line     = saved.Line;
			draft.Draft    = true;
			draft.DraftId  = saved.Id;
			draft.InReview = saved.InReview;
			draft.Reply    = saved.Reply;
			auto post      = make_post(draft.Id, Viewer, saved.Body.toStdString(), Viewer);
			post.Mine      = true;
			draft.Posts    = { std::move(post) };
			Conversations.push_back(std::move(draft));
			savedOpen = savedOpen || (Draft.has_value() && Draft->Id == saved.Id);
		}
		// RFC-BPR-0127 ([[BPR-2159]]). My Local comments, in their files'
		// groups, marked Local.
		for (const auto& comment : LocalComments) {
			auto local  = finder_conversation{ };
			local.Id    = std::string{ finder_local_prefix } + std::to_string(comment.Id);
			local.Path  = comment.Path;
			local.Line  = comment.Line;
			local.Draft = true;
			local.Local = true;
			local.Reply = comment.Reply;
			auto post   = make_post(local.Id, Viewer, comment.Body.toStdString(), Viewer);
			post.Mine   = true;
			local.Posts = { std::move(post) };
			Conversations.push_back(std::move(local));
		}
		if (!SavedDrafts.empty() || !LocalComments.empty()) {
			std::ranges::stable_sort(Conversations, [](const finder_conversation& aLeft, const finder_conversation& aRight) {
				const auto left  = aLeft.Path.toStdString();
				const auto right = aRight.Path.toStdString();
				return left.empty() != right.empty() ? !left.empty() : (left != right ? left < right : aLeft.Line < aRight.Line);
			});
		}
		if (Draft.has_value() && !savedOpen) {
			// My draft sits in its file's group, which a conversation names.
			const auto file = std::ranges::find_if(Conversations, [this](const finder_conversation& aConversation) {
				return core::file_identity_of(aConversation.Path.toStdString()) == Draft->File;
			});
			if (file != Conversations.end()) {
				auto draft        = finder_conversation{ };
				draft.Id          = std::string{ draft_identity };
				draft.Path        = file->Path;
				draft.Line        = Draft->Line;
				draft.Draft       = true;
				const auto author = Draft->Author.isEmpty() ? Viewer : Draft->Author;
				auto       post   = make_post(std::string{ draft_identity }, author, Draft->Body.toStdString(), author);
				post.Mine         = true;
				draft.Posts       = { std::move(post) };
				Conversations.push_back(std::move(draft));
				std::ranges::stable_sort(Conversations, [](const finder_conversation& aLeft, const finder_conversation& aRight) {
					const auto left  = aLeft.Path.toStdString();
					const auto right = aRight.Path.toStdString();
					return left.empty() != right.empty() ? !left.empty() : (left != right ? left < right : aLeft.Line < aRight.Line);
				});
			}
		}
		Items.clear();
		auto path = QString{ };
		for (std::size_t conversation = 0U; conversation < Conversations.size(); ++conversation) {
			const auto& shown = Conversations[conversation];
			if (Items.empty() || shown.Path != path) {
				path           = shown.Path;
				auto header    = std::make_unique<item>();
				header->Header = true;
				header->Path   = path;
				header->File   = core::file_identity_of(path.toStdString());
				header->Key    = std::string{ file_key_prefix } + path.toStdString();
				Items.push_back(std::move(header));
			}
			// RFC-BPR-0146. Every line the thread could show, in reading
			// order, each post's "N replies" right after it: a fold or a
			// closed thread only leaves some out.
			const auto posts = finder_tree_posts(shown.Posts);
			for (const auto& line : core::shape_discuss_tree(posts, { })) {
				auto entry          = std::make_unique<item>();
				entry->Path         = path;
				entry->Conversation = conversation;
				entry->Post         = line.Post;
				entry->Key          = post_key(conversation, line.Post);
				Items.push_back(std::move(entry));
				if (!core::discuss_tree_replies(posts, line.Post).empty()) {
					auto more          = std::make_unique<item>();
					more->Path         = path;
					more->Conversation = conversation;
					more->Post         = line.Post;
					more->More         = true;
					more->Key          = std::string{ more_key_prefix } + shown.Id + "/" + shown.Posts[line.Post].Id;
					Items.push_back(std::move(more));
				}
			}
		}
		reshape_all();
		{
			// A new forest keeps the cursor by its key.
			const QSignalBlocker blocker{ List->selectionModel() };
			Model->apply({ }, true);
		}
		apply_filters();
	}

	auto conversation_finder::label_members() const -> const std::set<std::string>*
	{
		return label_members(Filters);
	}

	auto conversation_finder::label_members(const finder_filters& aFilters) const -> const std::set<std::string>*
	{
		if (!aFilters.Label.has_value()) {
			return nullptr;
		}
		static const auto none  = std::set<std::string>{ };
		const auto        found = LabelMembers.find(*aFilters.Label);
		return found == LabelMembers.end() ? &none : &found->second;
	}

	auto conversation_finder::matches(const finder_conversation& aConversation) const -> bool
	{
		return matches(aConversation, Filters);
	}

	auto conversation_finder::found_threads() const -> std::optional<std::set<std::string>>
	{
		if (Filters.Search.trimmed().isEmpty() && !Filters.Label.has_value() && Filters.State == finder_state::all) {
			return std::nullopt;
		}
		// Find, Label and Show alone: the bar's other filters are Cards' own.
		auto found = finder_filters{ .Search = Filters.Search, .Label = Filters.Label, .State = Filters.State };
		auto ids   = std::set<std::string>{ };
		for (const auto& conversation : Conversations) {
			if (!matches(conversation, found)) {
				continue;
			}
			if (conversation.Id.starts_with(finder_local_prefix)) {
				ids.insert(conversation_cards_view::local_comment_identity(std::stoull(conversation.Id.substr(finder_local_prefix.size()))));
			} else if (conversation.Id.starts_with(finder_saved_draft_prefix)) {
				ids.insert(conversation_cards_view::kept_reply_identity(core::review_draft_id{ conversation.DraftId }));
				ids.insert(std::string{ conversation_cards_view::draft_identity() });
			} else {
				ids.insert(conversation.Id);
			}
		}
		return ids;
	}

	void conversation_finder::set_filters_observer(std::function<void()> aObserver)
	{
		FiltersObserver = std::move(aObserver);
	}

	auto conversation_finder::shown_anywhere() const -> bool
	{
		// Owner amendment, 2026-12-09: Find, Label and Show sit on Discuss's
		// one bar in Cards too, and say what Tree would list.
		return isVisible() || (search_box() != nullptr && search_box()->isVisible());
	}

	auto conversation_finder::search_box() const -> QWidget*
	{
		return Search != nullptr ? Search->parentWidget() : nullptr;
	}

	auto conversation_finder::matches(const finder_conversation& aConversation, const finder_filters& aFilters) const -> bool
	{
		// RFC-BPR-0146 ([[BPR-2578]]). The core's one rule, which Cards' notes
		// follow too; the words, the label's members and the threads Threads
		// you're in or Replies to you leave are decided here.
		const auto  search  = aFilters.Search.trimmed();
		const auto* members = label_members(aFilters);
		const auto  path    = aConversation.Path.toStdString();
		const auto  file    = aFilters.File.has_value() ? std::optional{ aFilters.File->toStdString() } : std::nullopt;
		const auto  found   = !search.isEmpty()
			&& (aConversation.Path.contains(search, Qt::CaseInsensitive)
				|| std::ranges::any_of(aConversation.Posts, [&search](const finder_post& aPost) { return finder_post_found(aPost, search); })
				|| (aConversation.Line != 0U && QString::number(aConversation.Line) == search));
		return core::discuss_lists(
			core::discuss_listed{
				.Path      = path,
				.Mine      = aConversation.Draft,
				.Local     = aConversation.Local,
				.Unread    = aConversation.Unread > 0U,
				.Resolved  = aConversation.Resolved,
				.BotsAlone = aConversation.BotsAlone,
				.Within    = aFilters.Within.has_value() && aFilters.Within->contains(aConversation.Id),
				.Labelled  = members != nullptr && members->contains(aConversation.Id),
				.Found     = found,
			},
			core::discuss_listing{
				.OnlyNew      = aFilters.OnlyNew,
				.HideResolved = aFilters.HideResolved,
				.HideBots     = aFilters.HideBots,
				.Within       = aFilters.Within.has_value(),
				.Label        = members != nullptr,
				.Finding      = !search.isEmpty(),
				.Show         = aFilters.State == finder_state::published ? core::discuss_show::published
					: aFilters.State == finder_state::draft               ? core::discuss_show::draft
					: aFilters.State == finder_state::local               ? core::discuss_show::local
																		  : core::discuss_show::all,
				.File         = file,
			});
	}

	auto conversation_finder::listed_notes() const -> std::vector<conversation_cards_view::discuss_note>
	{
		auto notes = std::vector<conversation_cards_view::discuss_note>{ };
		for (const auto& conversation : Conversations) {
			if (!conversation.Draft || conversation.Posts.empty() || !matches(conversation)) {
				continue;
			}
			notes.push_back(conversation_cards_view::discuss_note{
				.Id          = conversation.Id,
				.Path        = conversation.Path,
				.Line        = conversation.Line,
				.Tag         = finder_draft_tag_text(conversation.Reply, conversation.Local),
				.Words       = conversation.Posts.front().Body,
				.NotInReview = conversation.DraftId != 0U && !conversation.InReview && !conversation.Reply,
			});
		}
		return notes;
	}

	auto conversation_finder::open_mine(const std::string& aId) -> bool
	{
		const auto found = std::ranges::find(Conversations, aId, &finder_conversation::Id);
		if (found == Conversations.end() || found->Posts.empty() || found->Path.isEmpty() || !PickDispatch) {
			return false;
		}
		// A copy: the dispatch leaves this page, which may rebuild it.
		const auto location = finder_location{ .Thread = found->Id, .Post = found->Posts.front().Id, .Path = found->Path };
		PickDispatch(location, core::workbench_thread_destination::review);
		return true;
	}

	auto conversation_finder::shown_items() const -> std::vector<std::size_t>
	{
		auto       shown     = std::vector<std::size_t>{ };
		const auto searching = !Filters.Search.trimmed().isEmpty();
		auto       matched   = std::vector<char>(Conversations.size(), 0);
		for (std::size_t conversation = 0U; conversation < Conversations.size(); ++conversation) {
			matched[conversation] = matches(Conversations[conversation]) ? 1 : 0;
		}
		std::optional<std::size_t> header;
		auto                       groupShown = false;
		for (std::size_t at = 0U; at < Items.size(); ++at) {
			const auto& entry = *Items[at];
			if (entry.Header) {
				header     = at;
				groupShown = false;
				continue;
			}
			if (matched[entry.Conversation] == 0) {
				continue;
			}
			if (!groupShown && header.has_value()) {
				shown.push_back(*header);
				groupShown = true;
			}
			// RFC-BPR-0146. A closed thread is its first line; a folded post's
			// replies are its "N replies".
			const auto& lines = entry.More ? MoreLines[entry.Conversation] : PostLines[entry.Conversation];
			if (!lines.contains(entry.Post)) {
				continue;
			}
			if (searching || !Folded.contains(entry.Path)) {
				shown.push_back(at);
			}
		}
		return shown;
	}

	void conversation_finder::show_items(const std::vector<std::size_t>& aShown)
	{
		// Removing rows moves the list's current row to a neighbour; the
		// cursor is only ever where the reviewer put it, so it stays on
		// its row or, when its row is filtered out, is on none (as the
		// prototype's is).
		const QSignalBlocker blocker{ List->selectionModel() };
		Model->apply(aShown, false);
		if (const auto at = item_index(Cursor); at.has_value()) {
			List->selectionModel()->setCurrentIndex(Model->index(static_cast<int>(*at)), QItemSelectionModel::ClearAndSelect);
		} else {
			Cursor.clear();
			List->selectionModel()->clear();
		}
	}

	void conversation_finder::apply_filters(const bool /*aKeepCursor*/)
	{
		reset_space();
		const auto shown = shown_items();
		show_items(shown);
		Pages->setCurrentWidget(Conversations.empty() ? NoneOnFile : shown.empty() ? Empty
																				   : static_cast<QWidget*>(List));
		refresh_bar();
		List->viewport()->update();
		if (FiltersObserver) {
			FiltersObserver();
		}
	}

	void conversation_finder::refresh_bar()
	{
		const auto fresh = static_cast<std::size_t>(std::ranges::count_if(Conversations, [](const finder_conversation& aConversation) { return aConversation.Unread > 0U; }));
		OnlyNew->set_count(QString::number(fresh));
		const auto onlyNew = QStringLiteral("Only threads with new replies (%1)").arg(fresh);
		OnlyNew->setToolTip(onlyNew);
		OnlyNew->setAccessibleName(onlyNew);
		// [[BPR-2504]]. How many threads it hides, as Only new says how many
		// it shows.
		const auto bots     = static_cast<std::size_t>(std::ranges::count_if(Conversations, &finder_conversation::BotsAlone));
		const auto hideBots = QStringLiteral("Hide bot threads with no human comment (%1)").arg(bots);
		HideBots->setToolTip(hideBots);
		HideBots->setAccessibleName(hideBots);
		LabelChip->set_mark(Filters.Label);
		LabelChip->set_on(Filters.Label.has_value());
		const auto label = Filters.Label.has_value() ? QStringLiteral("Only threads with a %1").arg(feedback_label_text(*Filters.Label))
													 : QStringLiteral("Only threads with a label");
		LabelChip->setToolTip(label);
		LabelChip->setAccessibleName(label);
		// RFC-BPR-0127 ([[BPR-2159]]). The state filter names its choice and
		// how many rows it shows.
		const auto count = [this](const finder_state aState) { return count_of(aState); };
		const auto state = Filters.State;
		DraftsChip->set_glyph(state == finder_state::local ? conversation_glyph::computer : state == finder_state::draft ? conversation_glyph::edit
																														 : conversation_glyph::comment);
		auto reserve = QStringList{ };
		for (const auto choice : { finder_state::all, finder_state::published, finder_state::draft, finder_state::local }) {
			reserve.push_back(QStringLiteral("%1 %2").arg(finder_state_text(choice)).arg(count(choice)));
		}
		DraftsChip->set_reserve(std::move(reserve));
		DraftsChip->set_count(QStringLiteral("%1 %2").arg(finder_state_text(state)).arg(count(state)));
		DraftsChip->set_on(state != finder_state::all);
		const auto mine = QStringLiteral("Show: %1 (%2)").arg(finder_state_text(state)).arg(count(state));
		DraftsChip->setToolTip(QStringLiteral("Show All, Published, Draft or Local"));
		DraftsChip->setAccessibleName(mine);
	}

	void conversation_finder::refresh_colours()
	{
		const auto colours = note_colours_of(palette(), New, Route);
		for (auto* const chip : { OnlyNew, HideResolved, HideBots, LabelChip, DraftsChip }) {
			if (chip != nullptr) {
				chip->set_colours(colours, MarkTheme);
			}
		}
		if (auto* const box = Search != nullptr ? dynamic_cast<finder_search_box*>(Search->parentWidget()) : nullptr; box != nullptr) {
			// Owner, 2026-12-09: "cmd+j shows up as the hotkey for find here,
			// but its the toggle. Looks like cmd+f is free here".
			box->set_colours(colours, QKeySequence{ QKeySequence::Find }.toString(QKeySequence::NativeText));
		}
		if (List != nullptr) {
			List->viewport()->update();
		}
	}

	void conversation_finder::open_state_menu()
	{
		auto* const menu = new QMenu{ this };
		menu->setObjectName(QStringLiteral("threadFinderStateMenu"));
		menu->setAttribute(Qt::WA_DeleteOnClose, true);
		StateMenu = menu;
		fill_state_menu(*menu);
		menu->popup(DraftsChip->mapToGlobal(QPoint{ 0, DraftsChip->height() + 6 }));
	}

	void conversation_finder::fill_state_menu(QMenu& aMenu)
	{
		refresh();
		auto* const menu  = &aMenu;
		auto* const group = new QActionGroup{ menu };
		group->setExclusive(true);
		// [[BPR-2092]]'s amber: Draft carries it while a draft of mine is
		// not in the review.
		const auto outside = std::ranges::any_of(SavedDrafts, [](const finder_saved_draft& aDraft) { return !aDraft.InReview && !aDraft.Reply; });
		const auto amber   = [this] {
			const auto dpr    = devicePixelRatioF();
			auto       pixmap = QPixmap{ static_cast<int>(16.0 * dpr), static_cast<int>(16.0 * dpr) };
			pixmap.setDevicePixelRatio(dpr);
			pixmap.fill(Qt::transparent);
			auto painter = QPainter{ &pixmap };
			painter.setRenderHint(QPainter::Antialiasing, true);
			painter.setPen(Qt::NoPen);
			painter.setBrush(Attention.value_or(QColor{ 0xC0, 0x7A, 0x12 }));
			painter.drawEllipse(QRectF{ 5.0, 5.0, 6.0, 6.0 });
			return QIcon{ pixmap };
		};
		for (const auto state : { finder_state::all, finder_state::published, finder_state::draft, finder_state::local }) {
			const auto  glyph  = state == finder_state::local ? conversation_glyph::computer : state == finder_state::draft ? conversation_glyph::edit
																															: conversation_glyph::comment;
			auto* const action = menu->addAction(state == finder_state::draft && outside ? amber() : conversation_icon(glyph, palette()),
												 QStringLiteral("%1\t%2").arg(finder_state_text(state)).arg(state_count(state)));
			action->setObjectName(QStringLiteral("threadFinderState%1").arg(finder_state_text(state)));
			action->setCheckable(true);
			action->setChecked(Filters.State == state);
			if (state == finder_state::draft && outside) {
				action->setToolTip(QStringLiteral("Some of your drafts are not in your review"));
			}
			group->addAction(action);
			QObject::connect(action, &QAction::triggered, this, [this, state] {
				auto next  = Filters;
				next.State = state;
				set_filters(std::move(next));
			});
		}
	}

	auto conversation_finder::state_menu() const noexcept -> QMenu*
	{
		return StateMenu;
	}

	void conversation_finder::open_label_menu()
	{
		auto* const menu = new QMenu{ this };
		menu->setObjectName(QStringLiteral("threadFinderLabelMenu"));
		menu->setAttribute(Qt::WA_DeleteOnClose, true);
		fill_label_menu(*menu);
		menu->popup(LabelChip->mapToGlobal(QPoint{ 0, LabelChip->height() + 6 }));
	}

	void conversation_finder::fill_label_menu(QMenu& aMenu)
	{
		auto* const menu  = &aMenu;
		auto* const group = new QActionGroup{ menu };
		group->setExclusive(true);
		const auto  dpr = devicePixelRatioF();
		auto* const any = menu->addAction(conversation_icon(conversation_glyph::tag, palette()),
										  QStringLiteral("Any label\t%1").arg(Conversations.size()));
		any->setObjectName(QStringLiteral("threadFinderAnyLabel"));
		any->setCheckable(true);
		any->setChecked(!Filters.Label.has_value());
		group->addAction(any);
		QObject::connect(any, &QAction::triggered, this, [this] {
			auto next  = Filters;
			next.Label = std::nullopt;
			set_filters(std::move(next));
		});
		menu->addSeparator();
		const auto counts = label_counts();
		if (!Labels.has_value()) {
			auto* const waiting = menu->addAction(QStringLiteral("Labels are counted once the pull request is read"));
			waiting->setEnabled(false);
		}
		for (const auto& [label, count] : counts) {
			auto* const action = menu->addAction(
				QIcon{ feedback_mark_pixmap(label, { }, feedback_mark_colours_for(MarkTheme, label, palette()), dpr) },
				QStringLiteral("%1\t%2").arg(feedback_label_text(label)).arg(count));
			action->setObjectName(QStringLiteral("threadFinderLabel_%1").arg(QString::fromLatin1(core::definition_of(label).Id.data(), static_cast<qsizetype>(core::definition_of(label).Id.size()))));
			action->setCheckable(true);
			action->setChecked(Filters.Label == label);
			group->addAction(action);
			QObject::connect(action, &QAction::triggered, this, [this, label] {
				auto next  = Filters;
				next.Label = label;
				set_filters(std::move(next));
			});
		}
	}

	void conversation_finder::pick(const std::size_t aItem, const core::workbench_thread_destination aDestination)
	{
		if (aItem >= Items.size() || Items[aItem]->Header) {
			return;
		}
		const auto& conversation = Conversations[Items[aItem]->Conversation];
		if (PickDispatch && (aDestination != core::workbench_thread_destination::review || !conversation.Path.isEmpty())) {
			// A copy: the dispatch leaves this page, which may rebuild it.
			const auto location = finder_location{ .Thread = conversation.Id, .Post = conversation.Posts[Items[aItem]->Post].Id, .Path = conversation.Path };
			PickDispatch(location, aDestination);
		}
	}

	void conversation_finder::popup_menu(const std::size_t aItem, const QPoint aGlobal)
	{
		if (aItem >= Items.size() || Items[aItem]->Header) {
			return;
		}
		hide_anchored_tooltip();
		MenuRow          = Items[aItem]->Key;
		AuthorReadAction = nullptr;
		if (RowMenu != nullptr) {
			RowMenu->close();
		}
		// [[BPR-1356]]. Made for this opening and gone when it closes; the
		// items are the shared row menu's ([[BPR-1590]]).
		const auto  rowMenu = make_thread_row_menu(this, QStringLiteral("threadFinderRowMenu"), QStringLiteral("Post line"), QStringLiteral("Read this post beside its code"),
												   QStringLiteral("Show every post of this thread on its line"));
		auto* const menu    = rowMenu.Menu;
		OpenReview          = rowMenu.OpenReview;
		ReadHere            = rowMenu.OpenDiscuss;
		OpenReview->setObjectName(QStringLiteral("threadFinderOpenInReviewAction"));
		// RFC-BPR-0146 ([[BPR-2576]]). Open Thread shows every post of the
		// thread on its line; nothing on a line changes the layout.
		ReadHere->setObjectName(QStringLiteral("threadFinderReadHereAction"));
		// Shift+Return opens a post, not the thread: the item has no key.
		ReadHere->setShortcut({ });
		ReadHere->setText(core::discuss_thread_open(Expansion, Conversations[Items[aItem]->Conversation].Id) ? QStringLiteral("Close Thread") : QStringLiteral("Open Thread"));
		ReadHere->setStatusTip(QStringLiteral("Show or hide every post of this thread, each on its line"));
		const auto onFile = !Conversations[Items[aItem]->Conversation].Path.isEmpty();
		OpenReview->setEnabled(onFile);
		if (!onFile) {
			OpenReview->setToolTip(QStringLiteral("This comment is not on a file; read it here"));
		}
		menu->setDefaultAction(onFile ? OpenReview : ReadHere);
		// A thread of one post has no other post to show: the item opens the
		// post under its line.
		const auto single = Conversations[Items[aItem]->Conversation].Posts.size() < 2U;
		if (single) {
			ReadHere->setText(OpenPost == MenuRow ? QStringLiteral("Close Post") : QStringLiteral("Open Post"));
			ReadHere->setStatusTip(QStringLiteral("Show or hide this post's words under its line"));
		}
		const auto menuPick = [this](const core::workbench_thread_destination aDestination) {
			const auto row = std::ranges::find(Items, MenuRow, [](const std::unique_ptr<item>& aEntry) { return aEntry->Key; });
			if (!MenuRow.empty() && row != Items.end()) {
				pick(static_cast<std::size_t>(row - Items.begin()), aDestination);
			}
		};
		QObject::connect(OpenReview, &QAction::triggered, this, [menuPick] { menuPick(core::workbench_thread_destination::review); });
		QObject::connect(ReadHere, &QAction::triggered, this, [this] {
			const auto row = std::ranges::find(Items, MenuRow, [](const std::unique_ptr<item>& aEntry) { return aEntry->Key; });
			if (!MenuRow.empty() && row != Items.end()) {
				if (Conversations[(*row)->Conversation].Posts.size() < 2U) {
					toggle_post_at(static_cast<std::size_t>(row - Items.begin()));
				} else {
					toggle_thread_at((*row)->Conversation, MenuRow);
				}
			}
		});
		// RFC-BPR-0127 ([[BPR-2159]]). On my own rows, the move to the
		// other unsent state: Make Draft on a Local comment, Keep Local on a
		// saved draft. A published thread offers neither.
		MoveAction = nullptr;
		if (const auto& mine = Conversations[Items[aItem]->Conversation]; mine.Local || (mine.Draft && mine.DraftId != 0U)) {
			menu->addSeparator();
			const auto local = mine.Local;
			const auto id    = local ? std::stoull(mine.Id.substr(finder_local_prefix.size())) : mine.DraftId;
			// Owner look v005: the state control's own glyphs, the pencil
			// for Draft and the computer for Local.
			MoveAction = menu->addAction(conversation_icon(local ? conversation_glyph::edit : conversation_glyph::computer, palette()), local ? QStringLiteral("Make Draft") : QStringLiteral("Keep Local"));
			MoveAction->setObjectName(local ? QStringLiteral("threadFinderMakeDraftAction") : QStringLiteral("threadFinderKeepLocalAction"));
			MoveAction->setEnabled(static_cast<bool>(MoveDispatch));
			MoveAction->setToolTip(local ? QStringLiteral("Make it a draft, not in your review") : QStringLiteral("Only on this computer"));
			QObject::connect(MoveAction, &QAction::triggered, this, [this, id, local] {
				if (MoveDispatch) {
					MoveDispatch(id, !local);
				}
			});
		}
		// [[BPR-1582]]. Mark as read or Mark as unread, as the core decides
		// from the thread's read state; never on my draft.
		const auto& conversation = Conversations[Items[aItem]->Conversation];
		if (!conversation.Draft) {
			menu->addSeparator();
			const auto others = std::ranges::any_of(conversation.Posts, [](const finder_post& aPost) { return !aPost.Mine; });
			const auto action = core::conversation_read_action_for(conversation.Unread > 0U, others);
			ReadAction        = menu->addAction(action == core::conversation_read_action::mark_read ? QStringLiteral("Mark as Read") : QStringLiteral("Mark as Unread"));
			ReadAction->setObjectName(QStringLiteral("threadFinderReadAction"));
			ReadAction->setEnabled(action != core::conversation_read_action::none && static_cast<bool>(ReadDispatch));
			ReadAction->setStatusTip(action == core::conversation_read_action::mark_read ? QStringLiteral("Mark every post in this thread as read")
										 : action == core::conversation_read_action::mark_unread
										 ? QStringLiteral("Show the latest post by someone else as new again")
										 : QStringLiteral("Every post in this thread is yours"));
			ReadAction->setToolTip(ReadAction->statusTip());
			QObject::connect(ReadAction, &QAction::triggered, this, [this, thread = conversation.Id, read = action == core::conversation_read_action::mark_read] {
				if (ReadDispatch) {
					ReadDispatch(thread, read);
				}
			});
			// [[BPR-1699]]. Mark All from the author of the post the menu was
			// opened on as read.
			const auto        posted = Items[aItem]->Post;
			const auto* const author = posted < conversation.Posts.size() ? &conversation.Posts[posted] : nullptr;
			if (author != nullptr && !author->Mine && !author->Author.isEmpty()) {
				const auto login  = author->Author;
				auto       unread = std::size_t{ 0U };
				if (AuthorUnreadCount) {
					// Threads lists file threads only; the window counts the
					// author's pull-request comments and summaries too.
					unread = AuthorUnreadCount(login);
				} else {
					for (const auto& each : Conversations) {
						unread += static_cast<std::size_t>(std::ranges::count_if(each.Posts, [&login](const finder_post& aPost) {
							return aPost.Unread && !aPost.Mine && aPost.Author.compare(login, Qt::CaseInsensitive) == 0;
						}));
					}
				}
				AuthorReadAction = add_author_read_action(*menu, login, unread, true, true);
				AuthorReadAction->setObjectName(QStringLiteral("threadFinderAuthorReadAction"));
				AuthorReadAction->setEnabled(AuthorReadAction->isEnabled() && static_cast<bool>(AuthorReadDispatch));
				QObject::connect(AuthorReadAction, &QAction::triggered, this, [this, chosen = login.toStdString()] {
					if (AuthorReadDispatch) {
						AuthorReadDispatch(chosen);
					}
				});
			}
		}
		RowMenu = menu;
		menu->popup(aGlobal, OpenReview);
	}

	void conversation_finder::popup_row_menu(const std::string& aRowKey, const QPoint aPosition)
	{
		const auto at = item_index(aRowKey);
		if (!at.has_value()) {
			return;
		}
		List->setCurrentIndex(Model->index(static_cast<int>(*at)));
		popup_menu(Model->Shown[*at], List->viewport()->mapToGlobal(aPosition));
	}

	auto conversation_finder::row_menu() const noexcept -> QMenu*
	{
		return RowMenu;
	}

	auto conversation_finder::open_in_review_action() const noexcept -> QAction*
	{
		return OpenReview;
	}

	auto conversation_finder::read_here_action() const noexcept -> QAction*
	{
		return ReadHere;
	}

	auto conversation_finder::read_action() const noexcept -> QAction*
	{
		return ReadAction;
	}

	void conversation_finder::set_read_dispatch(finder_read_dispatch aDispatch)
	{
		ReadDispatch = std::move(aDispatch);
	}

	void conversation_finder::set_move_dispatch(std::function<void(std::uint64_t, bool)> aDispatch)
	{
		MoveDispatch = std::move(aDispatch);
	}

	auto conversation_finder::move_action() const noexcept -> QAction*
	{
		return MoveAction;
	}

	auto conversation_finder::author_read_action() const noexcept -> QAction*
	{
		return AuthorReadAction;
	}

	void conversation_finder::set_author_read_dispatch(std::function<void(const std::string&)> aDispatch, std::function<std::size_t(const QString&)> aUnreadCount)
	{
		AuthorReadDispatch = std::move(aDispatch);
		AuthorUnreadCount  = std::move(aUnreadCount);
	}

	void conversation_finder::set_reading_limit(const std::optional<std::uint32_t> aLimit)
	{
		if (ReadingLimit == aLimit) {
			return;
		}
		ReadingLimit = aLimit;
		List->doItemsLayout();
		List->viewport()->update();
	}

	auto conversation_finder::reading_limit() const noexcept -> std::optional<std::uint32_t>
	{
		return ReadingLimit;
	}

	auto conversation_finder::disclosure_rect(const std::string& aRowKey) const -> QRect
	{
		const auto at = item_index(aRowKey);
		return at.has_value() ? geometry_of(Model->Shown[*at], List->visualRect(Model->index(static_cast<int>(*at)))).Disclosure : QRect{ };
	}

	auto conversation_finder::trailing_rect(const std::string& aRowKey) const -> QRect
	{
		// The thread's counts, the new post's dot and the time, at the line's
		// right end.
		const auto at = item_index(aRowKey);
		if (!at.has_value()) {
			return { };
		}
		const auto geometry = geometry_of(Model->Shown[*at], List->visualRect(Model->index(static_cast<int>(*at))));
		return geometry.Disclosure.united(geometry.Dot).united(geometry.Time);
	}

	auto conversation_finder::avatar_rect(const std::string& aRowKey) const -> QRect
	{
		const auto at = item_index(aRowKey);
		return at.has_value() ? geometry_of(Model->Shown[*at], List->visualRect(Model->index(static_cast<int>(*at)))).Avatar : QRect{ };
	}

	auto conversation_finder::rail_rect(const std::string& aRowKey) const -> QRect
	{
		// The rail of the post on this line runs beside the line under it.
		const auto at = item_index(aRowKey);
		if (!at.has_value() || at.value() + 1U >= Model->Shown.size()) {
			return { };
		}
		const auto  item = Model->Shown[*at];
		const auto* line = line_of(item);
		if (line == nullptr || Items[item]->More || !line->Folds) {
			return { };
		}
		const auto next     = Model->Shown[*at + 1U];
		const auto rect     = List->visualRect(Model->index(static_cast<int>(*at + 1U)));
		const auto geometry = geometry_of(next, rect);
		return discuss_tree_rail_hit(discuss_tree_centre(geometry.Left, line->Column, discuss_tree_dense), rect.top(), rect.bottom() + 1);
	}

	auto conversation_finder::folded_replies_rect(const std::string& aMoreKey) const -> QRect
	{
		const auto at = item_index(aMoreKey);
		return at.has_value() ? geometry_of(Model->Shown[*at], List->visualRect(Model->index(static_cast<int>(*at)))).More : QRect{ };
	}

	auto conversation_finder::action_rect(const std::string& aRowKey, const finder_post_action aAction) const -> QRect
	{
		const auto at = item_index(aRowKey);
		return at.has_value() ? geometry_of(Model->Shown[*at], List->visualRect(Model->index(static_cast<int>(*at)))).Actions[static_cast<std::size_t>(aAction)] : QRect{ };
	}

	auto conversation_finder::lit_rows() const -> std::vector<std::string>
	{
		auto rows = std::vector<std::string>{ };
		for (std::size_t conversation = 0U; conversation < Shapes.size(); ++conversation) {
			for (const auto& line : Shapes[conversation]) {
				if (line.Ring && line.Kind == core::discuss_tree_line_kind::post) {
					rows.push_back(post_key(conversation, line.Post));
				}
			}
		}
		return rows;
	}

	auto conversation_finder::hovered_rail() const -> std::string
	{
		return HoveredRail.has_value() ? post_key(HoveredRail->first, HoveredRail->second) : std::string{ };
	}

	auto conversation_finder::column() const -> std::pair<int, int>
	{
		return column_of(List->viewport()->rect());
	}

	auto conversation_finder::bar() const noexcept -> QWidget*
	{
		return Bar;
	}

	auto conversation_finder::line_number_rect(const std::string& aRowKey) const -> QRect
	{
		const auto at = item_index(aRowKey);
		return at.has_value() ? geometry_of(Model->Shown[*at], List->visualRect(Model->index(static_cast<int>(*at)))).Tag : QRect{ };
	}

	void conversation_finder::set_post_action_dispatch(finder_post_action_dispatch aDispatch)
	{
		PostActionDispatch = std::move(aDispatch);
	}

	void conversation_finder::add_bar_widget(QWidget* const aWidget)
	{
		// After the stretch: the bar's right end, where Cards' bar has it.
		aWidget->setParent(Bar);
		static_cast<QBoxLayout*>(Bar->layout())->addWidget(aWidget);
	}

	void conversation_finder::toggle_thread(const std::string& aThread)
	{
		refresh();
		const auto found = std::ranges::find(Conversations, aThread, &finder_conversation::Id);
		if (found != Conversations.end()) {
			const auto conversation = static_cast<std::size_t>(found - Conversations.begin());
			toggle_thread_at(conversation, post_key(conversation, 0U));
		}
	}

	auto conversation_finder::thread_open(const std::string& aThread) const -> bool
	{
		return core::discuss_thread_open(Expansion, aThread);
	}

	void conversation_finder::toggle_post(const std::string& aRowKey)
	{
		if (const auto at = item_index(aRowKey); at.has_value()) {
			toggle_post_at(Model->Shown[*at]);
		}
	}

	auto conversation_finder::opened_post() const -> std::string
	{
		return OpenPost;
	}

	void conversation_finder::toggle_fold_post(const std::string& aRowKey)
	{
		if (const auto at = item_index(aRowKey); at.has_value() && !Items[Model->Shown[*at]]->Header) {
			const auto& entry = *Items[Model->Shown[*at]];
			toggle_rail(entry.Conversation, entry.Post, post_key(entry.Conversation, entry.Post));
		}
	}

	auto conversation_finder::post_folded(const std::string& aRowKey) const -> bool
	{
		return FoldedPosts.contains(aRowKey);
	}

	auto conversation_finder::list_space() const noexcept -> core::discuss_list_space
	{
		return Space;
	}

	auto conversation_finder::post_key(const std::size_t aConversation, const std::size_t aPost) const -> std::string
	{
		const auto& conversation = Conversations[aConversation];
		return std::string{ row_key_prefix } + conversation.Id + "/" + conversation.Posts[aPost].Id;
	}

	auto conversation_finder::item_of(const std::size_t aConversation, const std::size_t aPost, const bool aMore) const -> std::optional<std::size_t>
	{
		for (std::size_t at = 0U; at < Items.size(); ++at) {
			const auto& entry = *Items[at];
			if (!entry.Header && entry.Conversation == aConversation && entry.Post == aPost && entry.More == aMore) {
				return at;
			}
		}
		return std::nullopt;
	}

	void conversation_finder::reshape(const std::size_t aConversation)
	{
		if (aConversation >= Conversations.size()) {
			return;
		}
		Shapes.resize(Conversations.size());
		PostLines.resize(Conversations.size());
		MoreLines.resize(Conversations.size());
		const auto& conversation = Conversations[aConversation];
		// RFC-BPR-0146. In Tree the first comment never folds: its rail
		// closes the thread.
		auto options = core::discuss_tree_options{ .Open = core::discuss_thread_open(Expansion, conversation.Id), .RootFolds = false };
		for (std::size_t post = 1U; post < conversation.Posts.size(); ++post) {
			if (FoldedPosts.contains(post_key(aConversation, post))) {
				options.Folded.insert(post);
			}
		}
		if (const auto lit = lit_post(); lit.has_value() && lit->first == aConversation) {
			options.Lit = lit->second;
		}
		Shapes[aConversation] = core::shape_discuss_tree(finder_tree_posts(conversation.Posts), options);
		auto& posts           = PostLines[aConversation];
		auto& more            = MoreLines[aConversation];
		posts.clear();
		more.clear();
		for (std::size_t at = 0U; at < Shapes[aConversation].size(); ++at) {
			const auto& line                                                            = Shapes[aConversation][at];
			(line.Kind == core::discuss_tree_line_kind::post ? posts : more)[line.Post] = at;
		}
	}

	void conversation_finder::reshape_all()
	{
		Shapes.assign(Conversations.size(), { });
		PostLines.assign(Conversations.size(), { });
		MoreLines.assign(Conversations.size(), { });
		for (std::size_t conversation = 0U; conversation < Conversations.size(); ++conversation) {
			reshape(conversation);
		}
	}

	auto conversation_finder::line_of(const std::size_t aItem) const -> const core::discuss_tree_line*
	{
		if (aItem >= Items.size() || Items[aItem]->Header || Items[aItem]->Conversation >= Shapes.size()) {
			return nullptr;
		}
		const auto& entry = *Items[aItem];
		const auto& lines = entry.More ? MoreLines[entry.Conversation] : PostLines[entry.Conversation];
		const auto  found = lines.find(entry.Post);
		return found == lines.end() ? nullptr : &Shapes[entry.Conversation][found->second];
	}

	auto conversation_finder::lit_post() const -> std::optional<std::pair<std::size_t, std::size_t>>
	{
		// The branch under the pointer; while the keys move, the cursor's.
		if (HoveredItem.has_value() && !HoveredRail.has_value() && *HoveredItem < Items.size()) {
			const auto& entry = *Items[*HoveredItem];
			if (!entry.Header && !entry.More) {
				return std::pair{ entry.Conversation, entry.Post };
			}
		}
		if (KeyboardRing) {
			for (const auto& entry : Items) {
				if (entry->Key == Cursor && !entry->Header && !entry->More) {
					return std::pair{ entry->Conversation, entry->Post };
				}
			}
		}
		return std::nullopt;
	}

	void conversation_finder::set_hover(const std::optional<std::size_t> aItem, const std::optional<std::pair<std::size_t, std::size_t>> aRail)
	{
		if (aItem == HoveredItem && aRail == HoveredRail) {
			return;
		}
		const auto before = lit_post();
		HoveredItem       = aItem;
		HoveredRail       = aRail;
		const auto after  = lit_post();
		if (before != after) {
			if (before.has_value()) {
				reshape(before->first);
			}
			if (after.has_value() && (!before.has_value() || after->first != before->first)) {
				reshape(after->first);
			}
		}
		List->viewport()->update();
	}

	void conversation_finder::toggle_thread_at(const std::size_t aConversation, const std::string& aKeep)
	{
		if (aConversation >= Conversations.size() || Conversations[aConversation].Posts.size() < 2U) {
			return;
		}
		const auto id = Conversations[aConversation].Id;
		List->relayout_keeping(aKeep, [this, aConversation, &id] {
			const auto open = !core::discuss_thread_open(Expansion, id);
			Expansion       = core::turn_discuss_thread(std::move(Expansion), id, open);
			reshape(aConversation);
			show_items(shown_items());
		});
		if (!item_index(Cursor).has_value() && item_index(aKeep).has_value()) {
			Cursor = aKeep;
			const QSignalBlocker blocker{ List->selectionModel() };
			List->selectionModel()->setCurrentIndex(Model->index(static_cast<int>(*item_index(aKeep))), QItemSelectionModel::ClearAndSelect);
		}
		QAccessibleAnnouncementEvent event{ List, core::discuss_thread_open(Expansion, id) ? QStringLiteral("Thread open.") : QStringLiteral("Thread closed.") };
		event.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
		QAccessible::updateAccessibility(&event);
		if (ExpansionObserver) {
			ExpansionObserver();
		}
	}

	void conversation_finder::expand_all(const bool aOpen)
	{
		refresh();
		// The line kept in place: the keys' line, or the first in view; a
		// reply that closes keeps its thread's first line instead.
		auto keep = Cursor;
		if (keep.empty()) {
			if (const auto first = List->indexAt(QPoint{ 1, 1 }); first.isValid()) {
				keep = Items[Model->Shown[static_cast<std::size_t>(first.row())]]->Key;
			}
		}
		if (const auto at = item_index(keep); at.has_value() && !aOpen) {
			const auto& entry = *Items[Model->Shown[*at]];
			if (!entry.Header && (entry.Post != 0U || entry.More)) {
				keep = post_key(entry.Conversation, 0U);
				if (Cursor.starts_with(row_key_prefix) || Cursor.starts_with(more_key_prefix)) {
					Cursor = keep;
				}
			}
		}
		List->relayout_keeping(keep, [this, aOpen] {
			Expansion = core::expand_all_discuss(aOpen);
			reshape_all();
			show_items(shown_items());
		});
		QAccessibleAnnouncementEvent event{ List, aOpen ? QStringLiteral("Every thread open.") : QStringLiteral("Every thread closed.") };
		event.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
		QAccessible::updateAccessibility(&event);
		if (ExpansionObserver) {
			ExpansionObserver();
		}
	}

	auto conversation_finder::expansion_offer() const -> core::discuss_expansion_offer
	{
		auto threads = std::set<std::string>{ };
		auto last    = std::optional<std::size_t>{ };
		for (const auto item : Model->Shown) {
			const auto& entry = *Items[item];
			if (entry.Header || entry.Conversation == last) {
				continue;
			}
			last = entry.Conversation;
			if (Conversations[entry.Conversation].Posts.size() > 1U) {
				threads.insert(Conversations[entry.Conversation].Id);
			}
		}
		return core::offer_discuss_expansion(Expansion, threads);
	}

	void conversation_finder::set_expansion_observer(std::function<void()> aObserver)
	{
		ExpansionObserver = std::move(aObserver);
	}

	auto conversation_finder::expansion() const noexcept -> const core::discuss_expansion&
	{
		return Expansion;
	}

	void conversation_finder::set_expansion(core::discuss_expansion aExpansion)
	{
		if (Expansion == aExpansion) {
			return;
		}
		refresh();
		auto keep = Cursor;
		if (keep.empty()) {
			if (const auto first = List->indexAt(QPoint{ 1, 1 }); first.isValid()) {
				keep = Items[Model->Shown[static_cast<std::size_t>(first.row())]]->Key;
			}
		}
		List->relayout_keeping(keep, [this, &aExpansion] {
			Expansion = std::move(aExpansion);
			reshape_all();
			show_items(shown_items());
		});
		if (!item_index(Cursor).has_value()) {
			Cursor.clear();
		}
	}

	void conversation_finder::host_bar(QWidget* const aBar)
	{
		auto* const column = static_cast<QBoxLayout*>(layout());
		if (aBar != nullptr && aBar->parentWidget() != this) {
			column->insertWidget(0, aBar);
			aBar->show();
		}
		Bar->setVisible(aBar == nullptr);
	}

	auto conversation_finder::name_rect(const std::string& aRowKey) const -> QRect
	{
		const auto at = item_index(aRowKey);
		if (!at.has_value()) {
			return { };
		}
		return geometry_of(Model->Shown[*at], List->visualRect(Model->index(static_cast<int>(*at)))).Name;
	}

	auto conversation_finder::label_rect(const std::string& aRowKey) const -> QRect
	{
		const auto at = item_index(aRowKey);
		if (!at.has_value()) {
			return { };
		}
		return geometry_of(Model->Shown[*at], List->visualRect(Model->index(static_cast<int>(*at)))).Label;
	}

	auto conversation_finder::shown_name(const std::string& aRowKey) const -> QString
	{
		const auto at = item_index(aRowKey);
		if (!at.has_value() || Items[Model->Shown[*at]]->Header || Items[Model->Shown[*at]]->More) {
			return { };
		}
		const auto& entry    = *Items[Model->Shown[*at]];
		const auto  geometry = geometry_of(Model->Shown[*at], List->visualRect(Model->index(static_cast<int>(*at))));
		return QFontMetrics{ weighted(font(), QFont::DemiBold) }.elidedText(who(Conversations[entry.Conversation].Posts[entry.Post]), Qt::ElideRight, geometry.Name.width());
	}

	auto conversation_finder::listed_files() const -> std::vector<QString>
	{
		auto files = std::vector<QString>{ };
		for (const auto item : Model->Shown) {
			if (Items[item]->Header) {
				files.push_back(Items[item]->Path);
			}
		}
		return files;
	}

	auto conversation_finder::show_file(const QString& aPath) -> bool
	{
		const auto key = std::string{ file_key_prefix } + aPath.toStdString();
		const auto at  = item_index(key);
		if (!at.has_value()) {
			return false;
		}
		Cursor           = key;
		const auto index = Model->index(static_cast<int>(*at));
		{
			const QSignalBlocker blocker{ List->selectionModel() };
			List->selectionModel()->setCurrentIndex(index, QItemSelectionModel::ClearAndSelect);
		}
		List->scrollTo(index, QAbstractItemView::PositionAtTop);
		KeyboardRing = true;
		List->viewport()->update();
		return true;
	}

	auto conversation_finder::current_file() const -> std::optional<QString>
	{
		auto at = item_index(Cursor);
		if (!at.has_value()) {
			if (const auto first = List->indexAt(QPoint{ 1, 1 }); first.isValid()) {
				at = static_cast<std::size_t>(first.row());
			}
		}
		if (!at.has_value() || *at >= Model->Shown.size()) {
			return std::nullopt;
		}
		return Items[Model->Shown[*at]]->Path;
	}

	void conversation_finder::toggle_rail(const std::size_t aConversation, const std::size_t aPost, const std::string& aKeep)
	{
		if (aConversation >= Conversations.size() || aPost >= Conversations[aConversation].Posts.size()) {
			return;
		}
		if (aPost == 0U) {
			// The first comment never folds in Tree: its rail closes the thread.
			toggle_thread_at(aConversation, aKeep);
			return;
		}
		const auto key = post_key(aConversation, aPost);
		List->relayout_keeping(aKeep, [this, aConversation, &key] {
			if (!FoldedPosts.erase(key)) {
				FoldedPosts.insert(key);
			}
			reshape(aConversation);
			show_items(shown_items());
		});
		if (!item_index(Cursor).has_value() && item_index(key).has_value()) {
			Cursor = key;
			const QSignalBlocker blocker{ List->selectionModel() };
			List->selectionModel()->setCurrentIndex(Model->index(static_cast<int>(*item_index(key))), QItemSelectionModel::ClearAndSelect);
		}
		const auto                   hidden = core::discuss_tree_descendants(finder_tree_posts(Conversations[aConversation].Posts), aPost).first;
		QAccessibleAnnouncementEvent event{ List, FoldedPosts.contains(key) ? QStringLiteral("Folded, %1 replies.").arg(hidden) : QStringLiteral("Unfolded.") };
		event.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
		QAccessible::updateAccessibility(&event);
	}

	void conversation_finder::toggle_post_at(const std::size_t aItem)
	{
		if (aItem >= Items.size() || Items[aItem]->Header) {
			return;
		}
		const auto& entry = *Items[aItem];
		if (entry.More) {
			toggle_rail(entry.Conversation, entry.Post, post_key(entry.Conversation, entry.Post));
			return;
		}
		const auto key = entry.Key;
		Cursor         = key;
		// RFC-BPR-0146. One post open at a time; the row clicked keeps its
		// place where the list can scroll (`core::keep_list_row`).
		List->relayout_keeping(key, [this, &key] {
			OpenPost = OpenPost == key ? std::string{ } : key;
			Body.reset();
		});
		QAccessibleAnnouncementEvent event{ List, OpenPost == key ? QStringLiteral("Open.") : QStringLiteral("Closed.") };
		event.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
		QAccessible::updateAccessibility(&event);
	}

	void conversation_finder::act(const std::size_t aItem, const finder_post_action aAction)
	{
		if (aItem >= Items.size() || Items[aItem]->Header || Items[aItem]->More) {
			return;
		}
		if (aAction == finder_post_action::open_in_review) {
			pick(aItem, core::workbench_thread_destination::review);
			return;
		}
		const auto& conversation = Conversations[Items[aItem]->Conversation];
		if (PostActionDispatch) {
			// A copy: the dispatch may change the page.
			const auto location = finder_location{ .Thread = conversation.Id, .Post = conversation.Posts[Items[aItem]->Post].Id, .Path = conversation.Path };
			PostActionDispatch(location, aAction);
		}
	}

	void conversation_finder::move_cursor(const std::size_t aShown)
	{
		if (aShown >= Model->Shown.size()) {
			return;
		}
		KeyboardRing     = true;
		const auto index = Model->index(static_cast<int>(aShown));
		List->setFocus(Qt::OtherFocusReason);
		List->setCurrentIndex(index);
		List->scrollTo(index, QAbstractItemView::EnsureVisible);
		reshape_all();
		List->viewport()->update();
	}

	auto conversation_finder::rail_at(const QPoint aPoint) const -> std::optional<std::pair<std::size_t, std::size_t>>
	{
		const auto index = List->indexAt(aPoint);
		if (!index.isValid()) {
			return std::nullopt;
		}
		const auto  item = Model->Shown[static_cast<std::size_t>(index.row())];
		const auto* line = line_of(item);
		if (line == nullptr) {
			return std::nullopt;
		}
		const auto left = column_of(List->visualRect(index)).first;
		for (const auto& cell : line->Cells) {
			// Owner, 2026-12-09: "I think clicking rail to replies should
			// also expand them." The rail to a stub unfolds it.
			const auto hit = discuss_tree_rail_hit(discuss_tree_centre(left, cell.Column, discuss_tree_dense), 0, 1);
			if (aPoint.x() >= hit.left() && aPoint.x() <= hit.right()) {
				return std::pair{ Items[item]->Conversation, cell.Rail };
			}
		}
		return std::nullopt;
	}

	auto conversation_finder::viewport_width(const int aFallback) const -> int
	{
		return List != nullptr ? List->viewport()->width() : aFallback;
	}

	auto conversation_finder::column_of(const QRect& aRect) const -> std::pair<int, int>
	{
		// RFC-BPR-0146 ([[BPR-2576]]). The column Cards reads its threads in:
		// the page up to the reading width, centred.
		const auto limit         = ReadingLimit.has_value() ? std::optional{ static_cast<int>(*ReadingLimit) } : std::nullopt;
		const auto [left, width] = discuss_page::column(List->width() - 2 * List->frameWidth(), aRect.width(), limit);
		return { aRect.left() + left, std::max(0, width) };
	}

	auto conversation_finder::body_of(const std::size_t aItem, const int aWidth) const -> QTextDocument*
	{
		if (aItem >= Items.size() || Items[aItem]->Header || Items[aItem]->More || Items[aItem]->Key != OpenPost) {
			return nullptr;
		}
		if (Body == nullptr || BodyKey != OpenPost || BodyWidth != aWidth) {
			const auto& post = Conversations[Items[aItem]->Conversation].Posts[Items[aItem]->Post];
			// The post's words are GitHub's: read over a document that loads
			// nothing they name.
			Body = std::make_unique<detail::markdown_document>();
			Body->setDefaultFont(font());
			Body->setDocumentMargin(0.0);
			Body->setMarkdown(post.Words, QTextDocument::MarkdownDialectGitHub);
			Body->setTextWidth(std::max(1, aWidth));
			BodyKey   = OpenPost;
			BodyWidth = aWidth;
		}
		return Body.get();
	}

	auto conversation_finder::item_height(const std::size_t aItem, const int aWidth) const -> int
	{
		if (aItem >= Items.size()) {
			return tree_row;
		}
		const auto& entry = *Items[aItem];
		if (entry.Header) {
			return header_height;
		}
		if (entry.More) {
			return more_row;
		}
		auto height = (entry.Post == 0U ? tree_lead : 0) + tree_row;
		if (entry.Key == OpenPost) {
			const auto geometry = geometry_of(aItem, QRect{ 0, 0, aWidth, height });
			if (auto* const body = body_of(aItem, geometry.Body.width()); body != nullptr) {
				height += body_top + static_cast<int>(std::ceil(body->size().height())) + body_bottom + actions_height;
			}
		}
		return height;
	}

	void conversation_finder::reset_space()
	{
		// RFC-BPR-0146. Whatever rebuilds the list for another reason drops
		// the space under the last row.
		if (Space == core::discuss_list_space{ }) {
			return;
		}
		Space = { };
		List->apply_space();
	}

	void conversation_finder::toggle_fold(const QString& aPath)
	{
		if (!Folded.erase(aPath)) {
			Folded.insert(aPath);
		}
		Cursor = std::string{ file_key_prefix } + aPath.toStdString();
		apply_filters();
		if (const auto at = item_index(Cursor); at.has_value()) {
			List->setCurrentIndex(Model->index(static_cast<int>(*at)));
		}
	}

	auto conversation_finder::handle_key(QKeyEvent& aEvent, const bool aInSearch) -> bool
	{
		const auto plain = !(aEvent.modifiers() & (Qt::ControlModifier | Qt::MetaModifier | Qt::AltModifier));
		const auto at    = item_index(Cursor);
		switch (aEvent.key()) {
		case Qt::Key_Escape:
			if (!Search->text().isEmpty()) {
				Search->clear();
				Search->setFocus(Qt::OtherFocusReason);
			} else if (LeaveDispatch) {
				LeaveDispatch();
			}
			return true;
		case Qt::Key_Down:
		case Qt::Key_Up:   {
			if (!plain) {
				return false;
			}
			const auto down = aEvent.key() == Qt::Key_Down;
			auto       next = aInSearch ? (down ? 0 : -1) : (at.has_value() ? static_cast<int>(*at) : -1) + (down ? 1 : -1);
			if (next < 0) {
				Cursor.clear();
				KeyboardRing = false;
				reshape_all();
				List->selectionModel()->clearCurrentIndex();
				Search->setFocus(Qt::OtherFocusReason);
				return true;
			}
			if (Model->Shown.empty()) {
				return true;
			}
			move_cursor(static_cast<std::size_t>(std::min(next, static_cast<int>(Model->Shown.size()) - 1)));
			return true;
		}
		case Qt::Key_Left:
		case Qt::Key_Right: {
			if (aInSearch || !at.has_value() || !plain) {
				return false;
			}
			const auto  item  = Model->Shown[*at];
			const auto& entry = *Items[item];
			const auto  right = aEvent.key() == Qt::Key_Right;
			if (entry.Header) {
				if (right == Folded.contains(entry.Path)) {
					toggle_fold(entry.Path);
				}
				return true;
			}
			const auto& conversation = Conversations[entry.Conversation];
			const auto  posts        = finder_tree_posts(conversation.Posts);
			if (entry.More) {
				// A folded post's "N replies": Right unfolds, Left goes to it.
				if (right) {
					toggle_rail(entry.Conversation, entry.Post, post_key(entry.Conversation, entry.Post));
				} else if (const auto owner = item_index(post_key(entry.Conversation, entry.Post)); owner.has_value()) {
					move_cursor(*owner);
				}
				return true;
			}
			if (!right) {
				// The post it answers; on the first comment, close the thread.
				if (const auto parent = core::discuss_tree_parent(posts, entry.Post); parent.has_value()) {
					if (const auto target = item_index(post_key(entry.Conversation, *parent)); target.has_value()) {
						move_cursor(*target);
					}
				} else if (core::discuss_thread_open(Expansion, conversation.Id)) {
					toggle_thread_at(entry.Conversation, entry.Key);
				}
				return true;
			}
			const auto replies = core::discuss_tree_replies(posts, entry.Post);
			if (replies.empty()) {
				return true;
			}
			if (entry.Post == 0U && !core::discuss_thread_open(Expansion, conversation.Id)) {
				toggle_thread_at(entry.Conversation, entry.Key);
				return true;
			}
			if (FoldedPosts.contains(entry.Key)) {
				toggle_rail(entry.Conversation, entry.Post, entry.Key);
				return true;
			}
			if (const auto target = item_index(post_key(entry.Conversation, replies.front())); target.has_value()) {
				move_cursor(*target);
			}
			return true;
		}
		case Qt::Key_Return:
		case Qt::Key_Enter:  {
			auto target = at;
			if (aInSearch && !target.has_value()) {
				for (std::size_t shown = 0U; shown < Model->Shown.size(); ++shown) {
					if (!Items[Model->Shown[shown]]->Header) {
						target = shown;
						break;
					}
				}
			}
			if (!target.has_value()) {
				return true;
			}
			const auto item = Model->Shown[*target];
			if (Items[item]->Header) {
				toggle_fold(Items[item]->Path);
				return true;
			}
			// RFC-BPR-0146 ([[BPR-2576]]). Shift+Return, and Return on a
			// comment on no file, open the post under its line; Return opens
			// it beside its line in Review.
			if (Items[item]->More || aEvent.modifiers().testFlag(Qt::ShiftModifier) || Conversations[Items[item]->Conversation].Path.isEmpty()) {
				toggle_post_at(item);
				return true;
			}
			pick(item, core::workbench_thread_destination::review);
			return true;
		}
		case Qt::Key_Space: {
			// RFC-BPR-0146. Space opens or closes the cursor's post under its
			// line; in the search it is a space.
			if (aInSearch || !plain || aEvent.modifiers().testFlag(Qt::ShiftModifier) || !at.has_value()) {
				return false;
			}
			const auto item = Model->Shown[*at];
			if (Items[item]->Header) {
				toggle_fold(Items[item]->Path);
				return true;
			}
			KeyboardRing = true;
			toggle_post_at(item);
			return true;
		}
		case Qt::Key_Menu:
		case Qt::Key_F10:  {
			// [[BPR-1356]]. The menu key and Shift+F10 open the cursor's row
			// menu from the list; the search keeps its own.
			if (aInSearch || (aEvent.key() == Qt::Key_F10 && aEvent.modifiers() != Qt::ShiftModifier)) {
				return false;
			}
			if (!at.has_value() || Items[Model->Shown[*at]]->Header || Items[Model->Shown[*at]]->More) {
				return true;
			}
			const auto item = Model->Shown[*at];
			const auto rect = List->visualRect(Model->index(static_cast<int>(*at)));
			popup_menu(item, List->viewport()->mapToGlobal(QPoint{ geometry_of(item, rect).Avatar.right(), rect.bottom() }));
			return true;
		}
		default:
			break;
		}
		// Typing anywhere in the finder goes to the search.
		if (!aInSearch && plain && !aEvent.text().isEmpty() && aEvent.text().front().isPrint()) {
			Search->setFocus(Qt::OtherFocusReason);
			Search->end(false);
			Search->insert(aEvent.text());
			return true;
		}
		return false;
	}

	auto conversation_finder::item_index(const std::string& aKey) const -> std::optional<std::size_t>
	{
		if (aKey.empty()) {
			return std::nullopt;
		}
		for (std::size_t shown = 0U; shown < Model->Shown.size(); ++shown) {
			if (Items[Model->Shown[shown]]->Key == aKey) {
				return shown;
			}
		}
		return std::nullopt;
	}

	auto conversation_finder::item_key(const std::size_t aItem) const -> std::string
	{
		return aItem < Items.size() ? Items[aItem]->Key : std::string{ };
	}

	auto conversation_finder::open_conversation() const -> std::optional<std::size_t>
	{
		if (Reading.Thread.empty()) {
			return std::nullopt;
		}
		const auto found = std::ranges::find(Conversations, Reading.Thread, &finder_conversation::Id);
		return found == Conversations.end() ? std::nullopt : std::optional{ static_cast<std::size_t>(found - Conversations.begin()) };
	}

	auto conversation_finder::geometry_of(const std::size_t aItem, const QRect& aRect) const -> row_geometry
	{
		auto geometry            = row_geometry{ };
		const auto [left, width] = column_of(aRect);
		geometry.Left            = left;
		if (aItem >= Items.size() || Items[aItem]->Header) {
			geometry.Box = QRect{ left, aRect.bottom() - discuss_page::file_band_height + 1, width, discuss_page::file_band_height };
			return geometry;
		}
		const auto& entry        = *Items[aItem];
		const auto& conversation = Conversations[entry.Conversation];
		const auto& post         = conversation.Posts[entry.Post];
		const auto* line         = line_of(aItem);
		const auto  column       = line != nullptr ? line->Column : std::size_t{ 0U };
		const auto  small        = sized(font(), 12.0 / 13.0);
		const auto  smallMetrics = QFontMetrics{ small };
		if (entry.More) {
			// "N replies" one elbow down from the folded post's rail, its
			// bead 2px past the elbow's end.
			const auto owner = discuss_tree_centre(left, column == 0U ? 0U : column - 1U, discuss_tree_dense);
			const auto bead  = owner + discuss_tree_dense.Indent - discuss_tree_dense.Avatar / 2;
			const auto top   = aRect.top() + discuss_tree_dense.Top;
			geometry.Bead    = QRect{ bead, top + (discuss_tree_dense.Line - bead_size) / 2, bead_size, bead_size };
			const auto words = line != nullptr ? (line->Hidden == 1U ? QStringLiteral("1 reply") : QStringLiteral("%1 replies").arg(line->Hidden)) : QString{ };
			const auto fresh = line != nullptr && line->HiddenUnread > 0U ? QStringLiteral(", %1 new").arg(line->HiddenUnread) : QString{ };
			geometry.More    = QRect{ bead - 3, top, 3 + bead_size + 5 + smallMetrics.horizontalAdvance(words + fresh) + 7, tally_height };
			geometry.Box     = geometry.More;
			return geometry;
		}
		const auto lead       = entry.Post == 0U ? tree_lead : 0;
		const auto top        = aRect.top() + lead;
		const auto avatarLeft = left + static_cast<int>(column) * discuss_tree_dense.Indent;
		const auto right      = left + width;
		geometry.Box          = QRect{ avatarLeft - tree_pad, top, right + tree_pad - (avatarLeft - tree_pad), aRect.bottom() + 1 - top };
		geometry.Avatar       = QRect{ avatarLeft, top + discuss_tree_dense.Top, discuss_tree_dense.Avatar, discuss_tree_dense.Avatar };
		const auto lineTop    = geometry.Avatar.top();
		const auto lineHeight = discuss_tree_dense.Line;
		// From the right: the time, the new post's dot, the thread's counts.
		auto       end  = right;
		const auto when = finder_age_text(post.At, Now);
		if (!when.isEmpty()) {
			const auto timeWidth = std::max(time_width, smallMetrics.horizontalAdvance(when));
			geometry.Time        = QRect{ end - timeWidth, lineTop, timeWidth, lineHeight };
			end                  = geometry.Time.left() - tree_item_gap;
		}
		if (post.Unread) {
			geometry.Dot = QRect{ end - dot_size, lineTop + (lineHeight - dot_size) / 2, dot_size, dot_size };
			end          = geometry.Dot.left() - tree_item_gap;
		}
		if (entry.Post == 0U && conversation.Posts.size() > 1U) {
			const auto counts     = conversation.Unread > 0U ? QStringLiteral("%1 posts · %2 new").arg(conversation.Posts.size()).arg(conversation.Unread)
															 : QStringLiteral("%1 posts").arg(conversation.Posts.size());
			const auto tallyWidth = 6 + smallMetrics.horizontalAdvance(counts) + 2 + caret_size + 2;
			geometry.Disclosure   = QRect{ end - tallyWidth, lineTop, tallyWidth, tally_height };
			end                   = geometry.Disclosure.left() - tree_item_gap;
		}
		if (entry.Post == 0U && conversation.Draft) {
			// [[BPR-2092]]. My draft says so in words, and, amber, when the
			// review does not carry it.
			const auto tagMetrics = QFontMetrics{ weighted(small, QFont::DemiBold) };
			if (conversation.DraftId != 0U && !conversation.InReview && !conversation.Reply) {
				const auto amberWidth = tagMetrics.horizontalAdvance(finder_not_in_review_text()) + 18;
				geometry.NotInReview  = QRect{ end - amberWidth, lineTop, amberWidth, lineHeight };
				end                   = geometry.NotInReview.left() - tree_item_gap;
			}
			const auto tagWidth = tagMetrics.horizontalAdvance(finder_draft_tag_text(conversation.Reply, conversation.Local)) + 18;
			geometry.DraftTag   = QRect{ end - tagWidth, lineTop, tagWidth, lineHeight };
			end                 = geometry.DraftTag.left() - tree_item_gap;
		}
		// From the left: the line number, the name, the label, the words.
		auto x = geometry.Avatar.right() + 1 + discuss_tree_dense.Gap;
		if (entry.Post == 0U && conversation.Line != 0U) {
			auto tag = code_font_like(CodeFont, font(), 11.0 / 13.0);
			tag.setWeight(QFont::DemiBold);
			const auto tagWidth = QFontMetrics{ tag }.horizontalAdvance(QString::number(conversation.Line)) + 2 * tag_padding;
			geometry.Tag        = QRect{ x, lineTop + (lineHeight - tag_height) / 2, tagWidth, tag_height };
			x                   = geometry.Tag.right() + 1 + tree_item_gap;
		}
		// Owner amendment, 2026-12-09 ("everything is cut short"): the name
		// keeps its whole width, measured to the pixel above, and the label
		// is its Conventional Comments mark ("we can use the conventional
		// comment icons instead to shorten that part"). Only the words give
		// way; the name is cut last, when nothing else fits.
		const auto markSide  = static_cast<int>(feedback_mark_size);
		const auto markRoom  = post.Label.has_value() ? markSide + tree_item_gap : 0;
		const auto nameWidth = static_cast<int>(std::ceil(QFontMetricsF{ weighted(font(), QFont::DemiBold) }.horizontalAdvance(who(post)))) + 1;
		geometry.Name        = QRect{ x, lineTop, std::max(0, std::min(nameWidth, end - x - markRoom)), lineHeight };
		x                    = geometry.Name.right() + 1 + tree_item_gap;
		if (post.Label.has_value() && x + markSide <= end) {
			geometry.Label = QRect{ x, lineTop + (lineHeight - markSide) / 2, markSide, markSide };
			x              = geometry.Label.right() + 1 + tree_item_gap;
		}
		geometry.Words = QRect{ x, lineTop, std::max(0, end - x), lineHeight };
		if (entry.Key == OpenPost) {
			// RFC-BPR-0146. The open post's words under its line, at most 70
			// characters wide, then what can be done with it.
			const auto  bodyLeft  = geometry.Avatar.right() + 1 + discuss_tree_dense.Gap;
			const auto  measure   = QFontMetrics{ font() }.averageCharWidth() * body_characters;
			const auto  bodyWidth = std::max(1, std::min(right - bodyLeft, measure));
			const auto* body      = body_of(aItem, bodyWidth);
			const auto  height    = body != nullptr ? static_cast<int>(std::ceil(body->size().height())) : 0;
			geometry.Words        = QRect{ };
			geometry.Body         = QRect{ bodyLeft, lineTop + lineHeight + body_top, bodyWidth, height };
			auto       actionX    = bodyLeft;
			const auto actionTop  = geometry.Body.bottom() + 1 + body_bottom + 2;
			const auto offer      = [&](const finder_post_action aAction, const QString& aWords) {
				geometry.Actions[static_cast<std::size_t>(aAction)] = QRect{ actionX, actionTop, smallMetrics.horizontalAdvance(aWords), lineHeight };
				actionX += smallMetrics.horizontalAdvance(aWords) + action_gap;
			};
			if (!conversation.Draft) {
				offer(finder_post_action::reply, QStringLiteral("Reply"));
				offer(finder_post_action::quote, QStringLiteral("Quote"));
				if (entry.Post == 0U && !conversation.Path.isEmpty()) {
					offer(finder_post_action::resolve, conversation.Resolved ? QStringLiteral("Unresolve") : QStringLiteral("Resolve"));
					offer(finder_post_action::open_in_review, QStringLiteral("Open in Review"));
				}
			}
		}
		return geometry;
	}

	auto conversation_finder::accessible_text(const std::size_t aItem) const -> QString
	{
		if (aItem >= Items.size()) {
			return { };
		}
		const auto& entry = *Items[aItem];
		if (entry.Header) {
			auto count = 0;
			auto fresh = 0;
			for (const auto& conversation : Conversations) {
				if (conversation.Path == entry.Path) {
					++count;
					fresh += conversation.Unread > 0U ? 1 : 0;
				}
			}
			auto text = entry.Path.isEmpty()
				? QStringLiteral("Not on a file, %1, %2 new").arg(count == 1 ? QStringLiteral("one comment") : QStringLiteral("%1 comments").arg(count)).arg(fresh)
				: QStringLiteral("%1, %2, %3").arg(base_name(entry.Path), folder_of(entry.Path), count == 1 ? QStringLiteral("one thread") : QStringLiteral("%1 threads").arg(count));
			if (fresh > 0 && !entry.Path.isEmpty()) {
				text += fresh == 1 ? QStringLiteral(", one with new replies") : QStringLiteral(", %1 with new replies").arg(fresh);
			}
			if (!entry.Path.isEmpty() && Reading.File == entry.File) {
				text += QStringLiteral(", open in Review");
			}
			text += Folded.contains(entry.Path) && Filters.Search.trimmed().isEmpty() ? QStringLiteral(", collapsed") : QStringLiteral(", expanded");
			return text;
		}
		const auto& conversation = Conversations[entry.Conversation];
		const auto& post         = conversation.Posts[entry.Post];
		const auto* line         = line_of(aItem);
		const auto  posts        = finder_tree_posts(conversation.Posts);
		if (entry.More) {
			const auto [hidden, fresh] = core::discuss_tree_descendants(posts, entry.Post);
			const auto count           = hidden == 1U ? QStringLiteral("one reply") : QStringLiteral("%1 replies").arg(hidden);
			auto       text            = entry.Post == 0U ? QStringLiteral("Thread closed: %1").arg(count) : QStringLiteral("%1's replies, folded: %2").arg(who(post), count);
			if (fresh > 0U) {
				text += QStringLiteral(", %1 new").arg(fresh);
			}
			return text + (entry.Post == 0U ? QStringLiteral(". Space opens it") : QStringLiteral(". Space unfolds them"));
		}
		auto text = QString{ };
		if (entry.Post == 0U) {
			text = conversation.Line != 0U ? QStringLiteral("Line %1: ").arg(conversation.Line) : QString{ };
		}
		text += who(post);
		if (post.Label.has_value()) {
			text += QStringLiteral(", ") + feedback_label_text(*post.Label);
		}
		text += QStringLiteral(", ") + first_words(excerpt_of(post).Text, 80);
		if (const auto parent = core::discuss_tree_parent(posts, entry.Post); parent.has_value() && *parent != 0U) {
			text += QStringLiteral(", answering %1").arg(who(conversation.Posts[*parent]));
		}
		if (post.Unread) {
			text += QStringLiteral(", new");
		}
		const auto replies = core::discuss_tree_descendants(posts, entry.Post).first;
		if (entry.Post == 0U) {
			text += conversation.Posts.size() == 1U ? QStringLiteral(", one post") : QStringLiteral(", %1 posts").arg(conversation.Posts.size());
			if (conversation.Local) {
				text += conversation.Reply ? QStringLiteral(", your local reply, only on this computer") : QStringLiteral(", your local comment, only on this computer");
			} else if (conversation.Draft && conversation.Reply) {
				text += QStringLiteral(", your draft reply, sent on its own");
			} else if (conversation.Draft && conversation.DraftId != 0U) {
				text += conversation.InReview ? QStringLiteral(", your draft, in your review") : QStringLiteral(", your draft, not in your review");
			} else if (conversation.Draft) {
				text += QStringLiteral(", your draft");
			} else if (conversation.Unread > 0U) {
				text += QStringLiteral(", %1 new").arg(conversation.Unread);
			}
			if (conversation.Resolved) {
				text += QStringLiteral(", resolved");
			}
			if (conversation.Posts.size() > 1U) {
				text += core::discuss_thread_open(Expansion, conversation.Id) ? QStringLiteral(", thread open") : QStringLiteral(", thread closed");
			}
		} else if (replies > 0U) {
			text += replies == 1U ? QStringLiteral(", one reply") : QStringLiteral(", %1 replies").arg(replies);
			text += FoldedPosts.contains(entry.Key) ? QStringLiteral(", folded") : QStringLiteral(", expanded");
		}
		if (line != nullptr) {
			text += QStringLiteral(", level %1").arg(line->Column + 1U);
		}
		if (entry.Key == OpenPost) {
			text += QStringLiteral(", open");
		}
		return text;
	}

	void conversation_finder::paint_header(QPainter& aPainter, const QString& aPath, const QRect& aRect, const bool aHovered, const bool aFocused) const
	{
		const auto colours       = note_colours_of(palette(), New, Route);
		const auto [left, width] = column_of(aRect);
		const auto box           = QRect{ left, aRect.bottom() - discuss_page::file_band_height + 1, width, discuss_page::file_band_height };
		aPainter.save();
		aPainter.setRenderHint(QPainter::Antialiasing, true);
		const auto folded = Folded.contains(aPath) && Filters.Search.trimmed().isEmpty();
		const auto mid    = box.top() + discuss_page::file_band_height / 2;
		const auto here   = !aPath.isEmpty() && Reading.File.has_value() && *Reading.File == core::file_identity_of(aPath.toStdString());
		auto       fresh  = std::size_t{ 0U };
		for (const auto& conversation : Conversations) {
			if (conversation.Path == aPath && conversation.Unread > 0U) {
				fresh += conversation.Unread;
			}
		}
		auto threads = std::size_t{ 0U };
		for (const auto& conversation : Conversations) {
			threads += conversation.Path == aPath ? 1U : 0U;
		}
		const auto dotsRight = box.right() - row_padding;
		// The file's band, as Cards heads a file's threads: its name and
		// folder after the fold's chevron, how many threads at its end.
		const auto count = aPath.isEmpty() ? (threads == 1U ? QStringLiteral("1 comment") : QStringLiteral("%1 comments").arg(threads))
										   : (threads == 1U ? QStringLiteral("1 thread") : QStringLiteral("%1 threads").arg(threads));
		const auto x     = discuss_page::paint_file_band(aPainter, QRect{ box.left(), box.top(), box.width(), box.height() }, aPath.isEmpty() ? QStringLiteral("Not on a file") : base_name(aPath),
														 aPath.isEmpty() ? QString{ } : folder_of(aPath), count, colours, font(), aHovered, fresh ? 7 + 12 + row_padding : 0, 8 + 14 + 7);
		// The fold's chevron, on the band, before the name.
		aPainter.save();
		aPainter.translate(box.left() + 8 + 7.0, mid);
		aPainter.rotate(folded ? -90.0 : 0.0);
		paint_conversation_glyph(aPainter, QRectF{ -7.0, -7.0, 14.0, 14.0 }, conversation_glyph::down, colours.Faint);
		aPainter.restore();
		if (aFocused) {
			aPainter.setPen(QPen{ colours.Signal, 2.0 });
			aPainter.setBrush(Qt::NoBrush);
			aPainter.drawRoundedRect(QRectF{ box }.adjusted(1.0, 1.0, -1.0, -1.0), 6.0, 6.0);
		}
		aPainter.setPen(Qt::NoPen);
		if (here) {
			aPainter.setBrush(colours.Route);
			aPainter.drawEllipse(QRectF{ static_cast<qreal>(x), mid - 3.5, 7.0, 7.0 });
		}
		if (fresh) {
			aPainter.setBrush(colours.New);
			aPainter.drawEllipse(QRectF{ static_cast<qreal>(dotsRight - 12 - 7), mid - 3.5, 7.0, 7.0 });
		}
		aPainter.restore();
	}

	void conversation_finder::paint_item(QPainter& aPainter, const std::size_t aItem, const QRect& aRect, const bool aHovered, const bool aFocused) const
	{
		if (aItem >= Items.size()) {
			return;
		}
		const auto& entry = *Items[aItem];
		if (entry.Header) {
			paint_header(aPainter, entry.Path, aRect, aHovered, aFocused);
			return;
		}
		const auto* line = line_of(aItem);
		if (line == nullptr) {
			return;
		}
		const auto  colours      = note_colours_of(palette(), New, Route);
		const auto  tree         = discuss_tree_colours_of(colours);
		const auto& conversation = Conversations[entry.Conversation];
		const auto& post         = conversation.Posts[entry.Post];
		const auto  geometry     = geometry_of(aItem, aRect);
		const auto  small        = sized(font(), 12.0 / 13.0);
		const auto  railHovered  = HoveredRail.has_value() && HoveredRail->first == entry.Conversation ? std::optional{ HoveredRail->second } : std::nullopt;
		aPainter.save();
		aPainter.setRenderHint(QPainter::Antialiasing, true);
		if (entry.More) {
			// RFC-BPR-0146. A folded post's "N replies", where its replies
			// were, behind a bead with a plus.
			paint_discuss_tree_line(aPainter, *line, geometry.Left, aRect.top(), aRect.bottom() + 1, discuss_tree_dense, tree, railHovered);
			if (aHovered && HoveredMore) {
				aPainter.setPen(Qt::NoPen);
				aPainter.setBrush(tree.PillHover);
				aPainter.drawRoundedRect(QRectF{ geometry.More }, geometry.More.height() / 2.0, geometry.More.height() / 2.0);
			}
			paint_discuss_tree_bead(aPainter, geometry.Bead, true, tree.New, colours.Panel);
			const auto words = line->Hidden == 1U ? QStringLiteral("1 reply") : QStringLiteral("%1 replies").arg(line->Hidden);
			const auto fresh = line->HiddenUnread > 0U ? QStringLiteral(", %1 new").arg(line->HiddenUnread) : QString{ };
			aPainter.setFont(small);
			aPainter.setPen(tree.New);
			aPainter.drawText(QRect{ geometry.Bead.right() + 1 + 5, geometry.More.top(), geometry.More.right() - geometry.Bead.right(), geometry.More.height() }, Qt::AlignLeft | Qt::AlignVCenter,
							  words + fresh);
			if (aFocused && KeyboardRing) {
				aPainter.setPen(QPen{ tree.Lit, 2.0 });
				aPainter.setBrush(Qt::NoBrush);
				aPainter.drawRoundedRect(QRectF{ geometry.More }.adjusted(1.0, 1.0, -1.0, -1.0), 8.0, 8.0);
			}
			aPainter.restore();
			return;
		}
		// The ground: the line under the pointer, never the selection
		// (owner, 2026-12-08: the selection fill made reading harder).
		if (aHovered && !HoveredRail.has_value()) {
			aPainter.setPen(Qt::NoPen);
			aPainter.setBrush(tree.Hover);
			aPainter.drawRoundedRect(QRectF{ geometry.Box }, 6.0, 6.0);
		}
		const auto lead = entry.Post == 0U ? tree_lead : 0;
		paint_discuss_tree_line(aPainter, *line, geometry.Left, aRect.top() + lead, aRect.bottom() + 1, discuss_tree_dense, tree, railHovered);
		if (line->Ring) {
			paint_discuss_tree_ring(aPainter, geometry.Avatar, discuss_tree_dense, tree);
		}
		const auto faded = conversation.Resolved && !aHovered ? 0.5 : conversation.Resolved ? 0.85
																							: 1.0;
		aPainter.setOpacity(faded);
		paint_avatar(aPainter, QRectF{ geometry.Avatar }, post.Author, post.Mine, colours, weighted(pixel_sized(font(), 8, QFont::Bold), QFont::Bold));
		if (!geometry.Tag.isEmpty()) {
			auto tag = code_font_like(CodeFont, font(), 11.0 / 13.0);
			tag.setWeight(QFont::DemiBold);
			aPainter.setPen(Qt::NoPen);
			aPainter.setBrush(tree.CodeGround);
			aPainter.drawRoundedRect(QRectF{ geometry.Tag }, 4.0, 4.0);
			aPainter.setFont(tag);
			aPainter.setPen(colours.Ink2);
			aPainter.drawText(geometry.Tag, Qt::AlignCenter, QString::number(conversation.Line));
		}
		const auto strong = weighted(font(), QFont::DemiBold);
		aPainter.setFont(strong);
		aPainter.setPen(colours.Ink);
		aPainter.drawText(geometry.Name, Qt::AlignLeft | Qt::AlignVCenter, QFontMetrics{ strong }.elidedText(who(post), Qt::ElideRight, geometry.Name.width()));
		if (post.Label.has_value() && !geometry.Label.isEmpty()) {
			// The label's own mark, in its tint, as every surface draws it.
			paint_feedback_mark(aPainter, QRectF{ geometry.Label }, *post.Label, post.Emphasis, feedback_mark_colours_for(MarkTheme, *post.Label, palette()));
		}
		// [[BPR-2300]]. The first words, as Discuss reads them, on one line;
		// code in the code font on its own ground, the search's match washed.
		if (!geometry.Words.isEmpty()) {
			auto       x        = geometry.Words.left();
			const auto codeFont = code_font_like(CodeFont, font(), 0.9);
			const auto words    = row_line_of(excerpt_of(post), Filters.Search.trimmed(), font(), codeFont, geometry.Words.width());
			for (const auto& run : words.Runs) {
				const auto& runFont = run.Code ? codeFont : run.Strong ? strong
																	   : font();
				const auto  metrics = QFontMetrics{ runFont };
				const auto  advance = metrics.horizontalAdvance(run.Text);
				const auto  rect    = QRect{ x, geometry.Words.top(), advance + 1, geometry.Words.height() };
				const auto  inner   = QRectF{ rect }.adjusted(0.0, (rect.height() - metrics.height()) / 2.0, 0.0, -(rect.height() - metrics.height()) / 2.0);
				if (run.Code) {
					aPainter.setPen(Qt::NoPen);
					aPainter.setBrush(tree.CodeGround);
					aPainter.drawRoundedRect(inner.adjusted(-1.5, -0.5, 1.5, 0.5), 3.0, 3.0);
				}
				if (run.Match) {
					aPainter.setPen(Qt::NoPen);
					aPainter.setBrush(alpha(colours.Signal, 0.22));
					aPainter.drawRoundedRect(inner, 2.0, 2.0);
				}
				aPainter.setFont(runFont);
				aPainter.setPen(colours.Ink2);
				aPainter.drawText(rect, Qt::AlignLeft | Qt::AlignVCenter, run.Text);
				x += advance;
			}
			if (!words.Tokens.isEmpty()) {
				const auto tokens = words.Runs.empty() ? geometry.Words.left() : x + detail::preview_token_lead;
				aPainter.save();
				aPainter.setClipRect(QRect{ QPoint{ tokens, geometry.Words.top() }, QPoint{ geometry.Words.right(), geometry.Words.bottom() } }, Qt::IntersectClip);
				detail::paint_preview_tokens(aPainter, words.Tokens, font(), tokens, geometry.Words.center().y(), colours.Rule, colours.Faint);
				aPainter.restore();
			}
		}
		aPainter.setOpacity(1.0);
		// The thread's counts and its caret: one button that opens it.
		if (!geometry.Disclosure.isEmpty()) {
			const auto open = core::discuss_thread_open(Expansion, conversation.Id);
			if (aHovered && HoveredDisclosure) {
				aPainter.setPen(Qt::NoPen);
				aPainter.setBrush(tree.CountHover);
				aPainter.drawRoundedRect(QRectF{ geometry.Disclosure }, 5.0, 5.0);
			}
			const auto metrics = QFontMetrics{ small };
			auto       x       = geometry.Disclosure.left() + 6;
			const auto posts   = QStringLiteral("%1 posts").arg(conversation.Posts.size());
			aPainter.setFont(small);
			aPainter.setPen(aHovered && HoveredDisclosure ? colours.Ink2 : colours.Faint);
			aPainter.drawText(QRect{ x, geometry.Disclosure.top(), metrics.horizontalAdvance(posts) + 1, geometry.Disclosure.height() }, Qt::AlignLeft | Qt::AlignVCenter, posts);
			x += metrics.horizontalAdvance(posts);
			if (conversation.Unread > 0U) {
				const auto dot   = QStringLiteral(" · ");
				const auto fresh = QStringLiteral("%1 new").arg(conversation.Unread);
				aPainter.drawText(QRect{ x, geometry.Disclosure.top(), metrics.horizontalAdvance(dot) + 1, geometry.Disclosure.height() }, Qt::AlignLeft | Qt::AlignVCenter, dot);
				x += metrics.horizontalAdvance(dot);
				aPainter.setPen(tree.New);
				aPainter.drawText(QRect{ x, geometry.Disclosure.top(), metrics.horizontalAdvance(fresh) + 1, geometry.Disclosure.height() }, Qt::AlignLeft | Qt::AlignVCenter, fresh);
				x += metrics.horizontalAdvance(fresh);
			}
			// The caret: a filled triangle pointing right, down while open.
			const auto centre = QPointF{ x + 2.0 + caret_size / 2.0, geometry.Disclosure.center().y() + 0.5 };
			auto       caret  = QPainterPath{ };
			if (open) {
				caret.moveTo(centre + QPointF{ -3.0, -1.5 });
				caret.lineTo(centre + QPointF{ 3.0, -1.5 });
				caret.lineTo(centre + QPointF{ 0.0, 2.5 });
			} else {
				caret.moveTo(centre + QPointF{ -1.5, -3.0 });
				caret.lineTo(centre + QPointF{ 2.5, 0.0 });
				caret.lineTo(centre + QPointF{ -1.5, 3.0 });
			}
			caret.closeSubpath();
			aPainter.fillPath(caret, aHovered && HoveredDisclosure ? colours.Ink2 : colours.Faint);
		}
		if (!geometry.Dot.isEmpty()) {
			aPainter.setPen(Qt::NoPen);
			aPainter.setBrush(tree.New);
			aPainter.drawEllipse(QRectF{ geometry.Dot });
		}
		if (!geometry.Time.isEmpty()) {
			aPainter.setFont(small);
			aPainter.setPen(colours.Faint);
			aPainter.drawText(geometry.Time, Qt::AlignRight | Qt::AlignVCenter, finder_age_text(post.At, Now));
		}
		// [[BPR-2092]]. Draft: a dashed outline, as the draft's own mark is
		// drawn; Not in review: the theme's attention amber.
		if (!geometry.DraftTag.isEmpty()) {
			const auto pill = QRectF{ geometry.DraftTag }.adjusted(0.5, 0.5, -0.5, -0.5);
			auto       edge = QPen{ colours.Faint, 1.0 };
			edge.setStyle(Qt::DashLine);
			aPainter.setPen(edge);
			aPainter.setBrush(Qt::NoBrush);
			aPainter.drawRoundedRect(pill, pill.height() / 2.0, pill.height() / 2.0);
			aPainter.setFont(weighted(small, QFont::DemiBold));
			aPainter.setPen(colours.Ink2);
			aPainter.drawText(geometry.DraftTag, Qt::AlignCenter, finder_draft_tag_text(conversation.Reply, conversation.Local));
			if (!geometry.NotInReview.isEmpty()) {
				const auto amber    = Attention.value_or(default_feedback_state_colours(palette()).Open);
				const auto amberBox = QRectF{ geometry.NotInReview }.adjusted(0.5, 0.5, -0.5, -0.5);
				aPainter.setPen(QPen{ amber, 1.0 });
				aPainter.setBrush(blend(colours.Panel, amber, colours.Dark ? 0.22 : 0.12));
				aPainter.drawRoundedRect(amberBox, amberBox.height() / 2.0, amberBox.height() / 2.0);
				aPainter.setPen(colours.Dark ? amber.lighter(125) : amber.darker(135));
				aPainter.drawText(geometry.NotInReview, Qt::AlignCenter, finder_not_in_review_text());
			}
		}
		// The open post's words, then Reply, Quote and the thread's actions.
		if (!geometry.Body.isEmpty()) {
			if (auto* const body = body_of(aItem, geometry.Body.width()); body != nullptr) {
				aPainter.save();
				aPainter.translate(geometry.Body.topLeft());
				auto context = QAbstractTextDocumentLayout::PaintContext{ };
				context.palette.setColor(QPalette::Text, colours.Ink);
				context.clip = QRectF{ 0.0, 0.0, static_cast<qreal>(geometry.Body.width()), static_cast<qreal>(geometry.Body.height()) };
				body->documentLayout()->draw(&aPainter, context);
				aPainter.restore();
			}
			static const auto names = std::array{ QStringLiteral("Reply"), QStringLiteral("Quote"), QString{ }, QStringLiteral("Open in Review") };
			aPainter.setFont(small);
			for (std::size_t at = 0U; at < geometry.Actions.size(); ++at) {
				if (geometry.Actions[at].isEmpty()) {
					continue;
				}
				const auto hovered = aHovered && HoveredAction == static_cast<finder_post_action>(at);
				aPainter.setPen(hovered ? colours.Ink : colours.Faint);
				const auto words = at == static_cast<std::size_t>(finder_post_action::resolve) ? (conversation.Resolved ? QStringLiteral("Unresolve") : QStringLiteral("Resolve")) : names[at];
				aPainter.drawText(geometry.Actions[at], Qt::AlignLeft | Qt::AlignVCenter, words);
			}
		}
		// Where the keys are: a 2px ring inside the post, only while they move.
		if (aFocused && KeyboardRing) {
			aPainter.setPen(QPen{ tree.Lit, 2.0 });
			aPainter.setBrush(Qt::NoBrush);
			aPainter.drawRoundedRect(QRectF{ geometry.Box }.adjusted(1.0, 1.0, -1.0, -1.0), 5.0, 5.0);
		}
		aPainter.restore();
	}

	void conversation_finder::paint_overlay(QPainter& aPainter) const
	{
		// RFC-BPR-0146. The rail under the pointer shows what a click does: a
		// bead with a minus by the foot of the post it comes from.
		if (!HoveredRail.has_value()) {
			return;
		}
		const auto at = item_index(post_key(HoveredRail->first, HoveredRail->second));
		if (!at.has_value()) {
			return;
		}
		const auto* line = line_of(Model->Shown[*at]);
		if (line == nullptr) {
			return;
		}
		const auto rect    = List->visualRect(Model->index(static_cast<int>(*at)));
		const auto colours = discuss_tree_colours_of(note_colours_of(palette(), New, Route));
		const auto centre  = discuss_tree_centre(column_of(rect).first, line->Column, discuss_tree_dense);
		paint_discuss_tree_bead(aPainter, discuss_tree_bead_rect(centre, rect.bottom() + 1, discuss_tree_dense), false, colours.Bead, colours.BeadMark);
	}
} // namespace bpr::qt
