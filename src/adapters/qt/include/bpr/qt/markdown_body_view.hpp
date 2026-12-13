#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_MARKDOWN_BODY_VIEW_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_MARKDOWN_BODY_VIEW_HPP

#include "bpr/application/markdown_blob_snippet_host.hpp"
#include "bpr/application/markdown_code_syntax.hpp"
#include "bpr/core/appearance_model.hpp"
#include "bpr/core/markdown_code.hpp"
#include "bpr/core/markdown_image.hpp"
#include "bpr/qt/code_sample_painter.hpp"
#include "bpr/qt/feedback_label_marks.hpp"

#include <QFont>
#include <QWidget>

#include <functional>
#include <optional>
#include <string>
#include <utility>

class QLabel;
class QMenu;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;
class QTextEdit;
class QTextCursor;
class QTextDocument;
class QTimer;

namespace bpr::application {
	struct markdown_image_projection;
}

#include <cstdint>
#include <memory>
#include <optional>
#include <utility>
#include <vector>

namespace bpr::qt {
	class markdown_text_view;
	namespace detail {
		class markdown_image_store;
		class markdown_code_store;
		class markdown_code_block_objects;
	}

	/// \brief [[BPR-1562]]. The theme fenced code is drawn in: the review
	/// panes' role colours and the variant that decides how far an ink moves
	/// to stay readable.
	struct markdown_code_theme
	{
		code_role_colors         Colors{ };
		core::appearance_variant Variant = core::appearance_variant::light;
	};

	/// \brief [[BPR-1564]]. A body that is a comment on lines of a file: its
	/// `suggestion` blocks show as GitHub's Suggested change, coloured by the
	/// file's language, against the commented lines when they are on hand.
	struct markdown_suggestion_presentation
	{
		/// The commented file's path, which chooses the rows' language.
		std::string Path;
		/// The commented lines; none shows the added rows alone.
		std::optional<core::markdown_suggestion_context> Lines;

		auto operator<=>(const markdown_suggestion_presentation&) const = default;
	};

	/// \brief [[BPR-2227]], RFC-BPR-0129. One action a code box's header
	/// offers beside Wrap and Copy: a Feature block's Draft comment, or its
	/// Apply shown disabled with why.
	struct markdown_code_block_action
	{
		QString Text;
		/// Its tooltip and accessible description: what it does, or why it
		/// is disabled.
		QString Tip;
		QString ObjectName;
		bool    Enabled = true;
		/// Give a disabled action a focusable explanation beside it.
		bool Explain = false;
		/// The press; nothing for a disabled action.
		std::function<void()> Press;
	};
	/// \brief [[BPR-2227]]. What a code box says it is, in place of its
	/// language: a Feature's label and the block's place, and its actions.
	struct markdown_code_block_dress
	{
		QString                                 Title;
		QString                                 Place;
		std::vector<markdown_code_block_action> Actions;
		/// File name for syntax colouring only. Never opened.
		std::string SyntaxPath;
	};
	/// \brief Answers, for one fenced block of a body, how its box is
	/// dressed; none leaves it the plain box of its language.
	using markdown_code_block_dresser = std::function<std::optional<markdown_code_block_dress>(const core::markdown_fenced_code& aFence)>;

	/// \brief A native, resource-free Markdown reader with original source and copy.
	/// \details Call only on the GUI lane with an already admitted provider body.
	/// Identity is supplied by the owning surface; replace it on authority/body
	/// identity changes. An identical identity and body retains both documents.
	/// Link dispatch reports untrusted destination text from an explicit gesture;
	/// the application must validate it against current context before any effect.
	class markdown_body_view final : public QWidget
	{
	public:
		explicit markdown_body_view(QWidget* aParent = nullptr);

		/// \brief Replaces one admitted body; identical identity and bytes are a no-op.
		void set_body(std::string aBody, std::string aIdentity);
		/// \brief [[BPR-1806]]. Renders only the half-open byte range
		/// `aShown` of the body (a published tour stop's narrative), while View
		/// source, Copy source and `original_body` keep every byte. A range that
		/// does not fit the body renders the whole body. Call before `set_body`.
		void set_rendered_range(std::optional<std::pair<std::size_t, std::size_t>> aShown);
		/// \brief Names the owning surface's empty-body state; empty text restores the default.
		void set_empty_body_text(QString aText);
		/// \brief Discards both documents and all local reading/link state.
		void clear();
		/// \brief Binds untrusted link gestures to the application admission lane.
		void set_link_dispatch(std::function<void(const std::string&)> aDispatch);
		/// \brief RFC-BPR-0084. Shows this body's images inline, asking the
		/// application for each one's pixels through `aDispatch`.
		/// \details Without a dispatch every image stays the accessible text
		/// placeholder and nothing is asked for. The references are untrusted
		/// source text in document order; answers come back by `apply_image`.
		void set_image_dispatch(std::function<void(std::vector<core::markdown_image_reference>)> aDispatch);
		/// \brief RFC-BPR-0084 Q3. Whether images load at all: the profile's
		/// "Images in descriptions and comments" preference, on by default.
		/// \details Off, every image is the accessible placeholder and nothing
		/// is asked for; turned on again, the body renders its images and asks.
		void               set_images_shown(bool aShown);
		[[nodiscard]] auto images_shown() const noexcept -> bool;
		/// \brief Asks again for every image still loading, after the holder's
		/// accepted context changed.
		void request_images();
		/// \brief Shows one image's answer; ignored unless it names an image of
		/// the current body by ordinal and the source this body sent.
		void apply_image(const application::markdown_image_projection& aImage);
		/// \brief The current body's images, for tests and accessibility.
		[[nodiscard]] auto image_store() const noexcept -> const detail::markdown_image_store*;
		/// \brief [[BPR-1802]]. The pull request's repository: a blob permalink
		/// in it reads without its owner, and one alone on a line becomes
		/// GitHub's snippet box once its lines arrive.
		void set_permalink_repository(std::optional<core::markdown_repository> aRepository);
		/// \brief [[BPR-1802]]. Asks for the lines of the body's standing
		/// permalinks in the repository through `aDispatch`, which answers by
		/// `apply_permalink_snippet`. Without one every permalink keeps the
		/// compact link and nothing is asked for.
		void set_permalink_dispatch(std::function<void(std::vector<application::markdown_blob_snippet_request>)> aDispatch);
		/// \brief Asks again for the lines not yet shown.
		void request_permalink_snippets();
		/// \brief Shows a permalink's lines as its box; ignored unless the body
		/// holds that permalink, standing, in the repository.
		void apply_permalink_snippet(const application::markdown_blob_snippet_publication& aSnippet);
		/// \brief [[BPR-1802]]. A line before the rendered range (a published
		/// tour stop's pinned source) that is shown only as its snippet box,
		/// above the range, once its lines arrive; never as a link. Call
		/// before `set_body`.
		void set_rendered_lead(std::optional<std::pair<std::size_t, std::size_t>> aLead);
		/// \brief How many snippet boxes the rendered body shows.
		[[nodiscard]] auto permalink_snippets_shown() const -> std::size_t;
		/// \brief Uses the composed code typography without overriding the native palette.
		void set_code_font(const QFont& aFont, qreal aTabStopDistance);
		/// \brief [[BPR-1562]]. Draws fenced code in the review panes' colours.
		/// \details Without one, diff and suggestion blocks use the built-in
		/// light or dark theme the palette suggests.
		void set_code_theme(const markdown_code_theme& aTheme);
		/// \brief [[BPR-1562]]. Asks for the spans of this body's fenced code
		/// through `aDispatch`, which answers by `apply_code_syntax`. Without
		/// one, code stays plain and nothing is asked for.
		void set_code_syntax_dispatch(std::function<void(std::vector<application::markdown_code_syntax_request>)> aDispatch);
		/// \brief Colours every block showing the answer's text, without
		/// moving the reading position; ignored when no block shows it.
		void apply_code_syntax(const application::markdown_code_syntax_publication& aSpans);
		/// \brief Asks again for the current body's code, after the holder's
		/// dispatch became able to answer.
		void request_code_syntax();
		/// \brief Owner look v004 ([[BPR-1753]]): colours the body's
		/// inline code as a file named `aSelector` (`code.cpp`) is coloured,
		/// through the same dispatch as fenced code. Empty, the default for
		/// every body that does not ask, leaves inline code plain.
		void set_inline_code_selector(std::string aSelector);
		/// \brief [[BPR-2351]]. The repository path of the reviewed file
		/// this body's code is anchored to (a finding's place, a thread's
		/// file), asked with every code request so it may borrow that file's
		/// names. Empty, the default, anchors to none.
		void set_code_context(std::string aAnchor);
		/// \brief [[BPR-2266]]. Colours the inline code (fixed-pitch runs) of
		/// another document that shows this body's text, as this body colours
		/// its own: a report's page drawn from the same Markdown.
		void style_inline_code_of(QTextDocument& aDocument) const;
		/// \brief [[BPR-1564]]. Shows `suggestion` blocks as a Suggested change,
		/// or as plain code without a presentation (descriptions, issue
		/// comments, review summaries), as GitHub does.
		void set_suggestions(std::optional<markdown_suggestion_presentation> aSuggestions);
		/// \brief [[BPR-1944]]. Shows each fenced block (not a suggestion or
		/// a permalink's box) as its own box: a header with its language,
		/// Wrap and Copy, over its code, as wide as the reader, a long line
		/// scrolling sideways inside the box rather than widening the reader.
		/// Off by default; an agent's answer turns it on.
		/// \details Copy writes the clipboard, which is presentation. Wrap is
		/// kept by block while the identity stays.
		void               set_code_block_tools(bool aShown);
		[[nodiscard]] auto code_block_tools() const noexcept -> bool;
		/// \brief RFC-BPR-0128 (look report-templates-v003). The code boxes
		/// number their lines from `aFirst` in a gutter; none, the default,
		/// shows no numbers. Applies to the boxes the next body makes.
		void set_code_first_line(std::optional<std::uint32_t> aFirst);
		/// \brief [[BPR-2227]]. Asks `aDresser` how each code box the next
		/// body makes is dressed (a Feature block's label, place and
		/// actions); none, the default, dresses none.
		void set_code_block_dresser(markdown_code_block_dresser aDresser);
		/// \brief Asks the dresser again for every box the body shows, after
		/// what it answers changed (an action pressed, a draft made).
		void redress_code_blocks();
		/// \brief The current body's fenced code, for tests and accessibility.
		[[nodiscard]] auto code_store() const noexcept -> const detail::markdown_code_store*;
		/// \brief Switches modes, retaining independent positions and selections.
		void show_source(bool aSource);
		/// \brief Moves source switching into the native reader context menu and hides action rows.
		/// \details Keeps scrolling and both documents; selection copy supplies Markdown text only.
		void set_context_controls(bool aContextControls);
		/// \brief Lets the owning surface append semantic gestures to either reader menu.
		void set_context_menu_builder(std::function<void(QMenu&)> aBuilder);
		/// \brief [[BPR-1581]]. The body's own menu, with the builder's
		/// actions, while its controls stay as they are: a post read beside
		/// the code keeps its name-row tools and gains Show in Discuss.
		void set_extended_menu(bool aExtended);
		/// \brief Copies original bytes, without reconstructing rendered text.
		void copy_source() const;
		/// \brief [[BPR-1083]]. Shows a recognized Conventional Comments prefix's
		/// mark, named "issue (non-blocking, if-minor)", leading the controls.
		/// The rendered body still reads as written, its header and
		/// decorations included (owner, `decorations-v003`). Off by default,
		/// so a description or a tour preview shows no mark.
		void               set_feedback_marks(const feedback_mark_theme& aTheme);
		[[nodiscard]] auto feedback_mark_label() const noexcept -> QLabel*;
		/// \brief [[BPR-1290]]. Reads one post in place, in an open thread of
		/// the conversations drawer: as tall as its content at a width
		/// (`heightForWidth`), with no vertical scrolling of its own, so a
		/// vertical wheel goes to what holds it; wide code and tables still
		/// scroll sideways. Its own source controls and destination line are
		/// hidden: the holder offers View source and Copy source through
		/// `show_source` and `copy_source`, and a link's destination is its
		/// tooltip. Headings keep to the body's scale, and a recognized
		/// Conventional Comments header is set in semibold, as the notes set it
		/// ([[BPR-1083]]). Call before `set_body`.
		void               set_in_place(bool aInPlace);
		[[nodiscard]] auto in_place() const noexcept -> bool;
		/// \brief Called when the height for a width changes in place: a new
		/// body, a source switch, a font or palette change.
		void set_height_observer(std::function<void()> aObserver);
		/// \brief In place, how many characters at the start of the rendered
		/// text are the recognized header set in semibold; zero otherwise.
		[[nodiscard]] auto header_length() const noexcept -> qsizetype;
		[[nodiscard]] auto hasHeightForWidth() const -> bool override;
		[[nodiscard]] auto heightForWidth(int aWidth) const -> int override;

		[[nodiscard]] auto original_body() const noexcept -> const std::string&;
		[[nodiscard]] auto source_visible() const noexcept -> bool;
		[[nodiscard]] auto rendered_available() const noexcept -> bool;
		[[nodiscard]] auto fallback_reason() const -> QString;
		[[nodiscard]] auto rendered_view() const noexcept -> QTextEdit*;
		/// \brief The words of the rendered link the keyboard is on (an
		/// image's alternative text); empty when it is on none.
		/// \details Tab and Shift+Tab move it and Return follows it. The link
		/// wears the window's focus ring while the reader holds the keyboard
		/// and none of its words are selected; an arrow key or a press of the
		/// pointer ends it.
		[[nodiscard]] auto keyboard_link() const -> QString;
		[[nodiscard]] auto source_view() const noexcept -> QPlainTextEdit*;
		/// Exact raw UTF-8 byte span for the native source selection; refuses a changed display.
		[[nodiscard]] auto selected_source_bytes() const -> std::optional<std::pair<std::size_t, std::size_t>>;
		[[nodiscard]] auto minimumSizeHint() const -> QSize override;

	protected:
		void changeEvent(QEvent* aEvent) override;
		void showEvent(QShowEvent* aEvent) override;
		void hideEvent(QHideEvent* aEvent) override;

	private:
		void               prepare_rendered();
		void               refresh_mark();
		void               refresh_formats();
		void               height_changed();
		void               refresh_controls();
		void               refresh_control_row();
		void               show_context_menu(bool aSource, const QPoint& aPosition);
		void               dispatch_images();
		[[nodiscard]] auto has_images() const -> bool;
		void               dispatch_code();
		void               dispatch_permalinks();
		void               style_code();
		[[nodiscard]] auto code_theme() const -> markdown_code_theme;
		[[nodiscard]] auto selected_markdown(const QTextCursor& aCursor) const -> QString;
		void               schedule_animation();
		[[nodiscard]] auto dark_palette() const -> bool;

		std::string                                                                 Body;
		std::string                                                                 Identity;
		std::optional<std::pair<std::size_t, std::size_t>>                          RenderedRange;
		QString                                                                     EmptyBodyText = QStringLiteral("No body provided.");
		std::function<void(const std::string&)>                                     LinkDispatch;
		std::function<void(QMenu&)>                                                 ContextMenuBuilder;
		std::function<void(std::vector<core::markdown_image_reference>)>            ImageDispatch;
		bool                                                                        ImagesShown = true;
		detail::markdown_image_store*                                               Images      = nullptr;
		std::shared_ptr<detail::markdown_code_store>                                Code;
		std::optional<markdown_code_theme>                                          CodeTheme;
		std::optional<markdown_suggestion_presentation>                             Suggestions;
		std::function<void(std::vector<application::markdown_code_syntax_request>)> CodeDispatch;
		QTimer*                                                                     Animation        = nullptr;
		std::int64_t                                                                AnimationStarted = 0;
		markdown_text_view*                                                         Rendered         = nullptr;
		QPlainTextEdit*                                                             Source           = nullptr;
		QStackedWidget*                                                             Pages            = nullptr;
		QWidget*                                                                    Controls         = nullptr;
		QPushButton*                                                                Toggle           = nullptr;
		QPushButton*                                                                Copy             = nullptr;
		QLabel*                                                                     Notice           = nullptr;
		QLabel*                                                                     Destination      = nullptr;
		QLabel*                                                                     Mark             = nullptr;
		std::optional<feedback_mark_theme>                                          MarkTheme;
		feedback_body_mark                                                          BodyMark;
		QFont                                                                       CodeFont;
		qreal                                                                       TabStopDistance   = 0;
		bool                                                                        RenderedAvailable = false;
		bool                                                                        VisitedSource     = false;
		bool                                                                        VisitedRendered   = false;
		QString                                                                     Fallback;
		bool                                                                        InPlace         = false;
		bool                                                                        ContextControls = false;
		bool                                                                        ExtendedMenu    = false;
		std::function<void()>                                                       HeightObserver;
		qsizetype                                                                   HeaderChars   = 0;
		qsizetype                                                                   HeaderStart   = 0;
		qsizetype                                                                   SourceColumns = 0;
		mutable int                                                                 CachedWidth   = -1;
		mutable int                                                                 CachedHeight  = 0;
		/// [[BPR-1802]]. The repository permalinks are judged by, the
		/// permalinks this body could show as boxes, and the lines held.
		struct held_snippet
		{
			core::markdown_blob_permalink                   Permalink;
			std::shared_ptr<const std::vector<std::string>> Lines;
		};
		std::optional<core::markdown_repository>                                     PermalinkRepository;
		std::function<void(std::vector<application::markdown_blob_snippet_request>)> PermalinkDispatch;
		std::vector<core::markdown_blob_permalink>                                   Standing;
		std::vector<held_snippet>                                                    Snippets;
		std::optional<std::pair<std::size_t, std::size_t>>                           RenderedLead;
		/// [[BPR-1944]]. Framed code: whether it is on, each box's place's
		/// sizes, and the blocks the reader wrapped.
		bool                                 CodeTools     = false;
		detail::markdown_code_block_objects* Frames        = nullptr;
		std::size_t                          SnippetsShown = 0U;
	};
} // namespace bpr::qt

#endif
