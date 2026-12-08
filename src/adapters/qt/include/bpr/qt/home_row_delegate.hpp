#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_HOME_ROW_DELEGATE_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_HOME_ROW_DELEGATE_HPP

#include "bpr/qt/identity_avatar.hpp"
#include "bpr/qt/review_landing_model.hpp"

#include <QColor>
#include <QFont>
#include <QPalette>
#include <QRect>
#include <QSize>
#include <QString>
#include <QStringList>
#include <QStyledItemDelegate>
#include <QtTypes>

#include <cstdint>
#include <vector>

class QAbstractItemView;
class QHelpEvent;
class QPainter;

namespace bpr::qt {
	class appearance_profile;

	/// \brief [[BPR-0776]]. The roles every Home row answers, whichever model it
	/// comes from.
	///
	/// \details The queue model and the recently viewed items both answer these,
	/// so one delegate draws both. An empty string is a fact that was not
	/// projected, and nothing is painted for it.
	namespace home_row_role {
		enum : int {
			/// "owner/name#123", literal.
			identity = Qt::UserRole + 64,
			/// The literal remote title; may be empty.
			title,
			/// The sentence that says why, without the reason word.
			why,
			/// One word in the state colour; empty for a row without a state.
			reason_word,
			/// `int(home_group)`, or -1 for a row without a state.
			state,
			/// When the row was last viewed; empty where nothing was projected.
			time,
			/// My reading progress; empty where nothing was projected.
			progress,
			/// The account chip ([[BPR-0783]]); empty until then.
			account_chip,
			/// The row action's label ("Resume"), or empty for none.
			row_action,
			/// [[BPR-1338]]. The name of the row's icon action ("Open on
			/// GitHub"), or empty for none. Drawn as an icon-only button
			/// where a row has no labelled action.
			icon_action,
			/// [[BPR-1365]]. True for the pull request this window has open.
			reviewing,
			/// True only for last accepted GitHub draft status.
			draft,
			/// [[BPR-1407]]. Lines added and removed ("+1,204 / −318"), drawn
			/// at the right beside the first line, the counts in green and
			/// red; empty where unknown.
			size,
			/// [[BPR-1407]]. Whole days since opening ("21d", "<1d"), drawn
			/// beside the second line; empty where unknown.
			age,
			/// [[BPR-1407]]. The comment count ("14"), drawn after the age
			/// behind a comment icon; empty where unknown.
			comments,
			/// The identity as the row shows it, at the head of its second
			/// line: `identity`, less what the row's group already names
			/// ("name#123" under an owner, "#123" under a repository). Absent
			/// means `identity`.
			shown_identity,
			/// [[BPR-1414]]. The login that opened the pull request, drawn
			/// after the identity on every row, the reviewer's own included;
			/// empty where unknown.
			author,
			/// [[BPR-1718]]. The verdict chip's words ("Approved · new
			/// commits"), drawn in a chip leading the second line; empty for
			/// none.
			verdict,
			/// `int(core::my_review_verdict)`, which picks the chip's mark.
			verdict_state,
			/// True when commits followed the verdict, which quiets its mark.
			verdict_stale,
			/// The chip's tooltip: "You approved this on 14 Oct 2026."
			verdict_tip,
			/// [[BPR-1865]]. What Home's filter matched, as a `QVariantList` of
			/// `QPoint(start, length)` runs in UTF-16: of `title`, of
			/// `identity` ("owner/name#123") and of `author`. Absent while
			/// nothing is filtered.
			title_marks,
			identity_marks,
			author_marks,
			/// [[RFC-BPR-0098]]. `int(home_row_tone)` for a row whose colour is
			/// its next move's rather than its state's; absent otherwise.
			tone,
			/// [[BPR-2049]]. What the row's labelled action does, as its
			/// tooltip says it; empty for none.
			row_action_tip,
			/// RFC-BPR-0108 (X02) as the owner amended it on 2026-12-07
			/// ([[BPR-2550]]). True when the local PR draft associated with
			/// this pull request holds something GitHub does not have: its
			/// chip says Unpublished ("Draft, unpublished" for a GitHub draft).
			local_preparation,
			/// [[BPR-2550]]. What is unpublished, in words: the chip's tooltip.
			local_preparation_tip,
			/// RFC-BPR-0138 as amended 2026-12-08 ([[BPR-2553]]). True on a
			/// babysat pull request's row: its Babysitting chip.
			babysat,
		};
	} // namespace home_row_role

	/// \brief [[RFC-BPR-0098]]. The colour a pull request of mine says its
	/// next move in: Returned in Needs me's, Ready in the confirmed colour,
	/// Failing and Blocked in the error colour, Waiting in its section's and
	/// every other move in My pull requests'.
	enum class home_row_tone : std::uint8_t {
		needs_me,
		my_pull_requests,
		waiting_on_others,
		confirmed,
		error,
	};

	/// \brief [[BPR-1365]]. The tag on the row of the review this window has
	/// open: "Reviewing", the word Home's landing title says it in.
	[[nodiscard]] auto home_reviewing_text() -> QString;
	/// \brief [[BPR-1365]]. What that row's accessible description begins with.
	[[nodiscard]] auto home_reviewing_description() -> QString;
	/// \brief [[BPR-2550]]. The chip of a row whose local draft holds
	/// something GitHub does not have: "Unpublished", and "Draft, unpublished"
	/// on a GitHub draft (RFC-BPR-0108 X02 as the owner amended it, 2026-12-07).
	[[nodiscard]] auto home_unpublished_text() -> QString;
	[[nodiscard]] auto home_draft_unpublished_text() -> QString;
	/// \brief RFC-BPR-0138 ([[BPR-2553]]). A babysat row's chip: "Babysitting".
	[[nodiscard]] auto home_babysitting_chip_text() -> QString;

	/// \brief Home's section colours at text strength.
	struct home_state_colours
	{
		QColor NeedsMe;
		QColor WaitingOnOthers;
		QColor Following;
		/// [[BPR-1528]]. My pull requests' header and rail only: its rows keep
		/// their own state colours.
		QColor MyPullRequests;
		/// [[BPR-1357]]. The ink a row says it could not be opened in: the
		/// theme's defect colour, which every variant holds at text strength.
		QColor Failure;
		/// [[BPR-1407]]. Lines added and removed, at text strength: the
		/// theme's accepted and defect inks. The owner's one exception to
		/// colour meaning state on Home.
		QColor Added;
		QColor Removed;
		/// [[RFC-BPR-0098]]. A Ready row's word: the theme's accepted ink.
		QColor Confirmed;

		/// \brief The colour of one of Home's groups.
		[[nodiscard]] auto for_group(home_group aGroup) const -> QColor;
		/// \brief [[RFC-BPR-0098]]. The colour of one next move's tone.
		[[nodiscard]] auto for_tone(home_row_tone aTone) const -> QColor;
	};

	/// \brief Reads Home's state colours for the variant a profile resolved.
	[[nodiscard]] auto home_state_colours_for(const appearance_profile& aProfile)
		-> home_state_colours;

	/// \brief The strengths Home mixes a state colour at, over the palette's ground.
	namespace home_strength {
		/// A panel header's tint.
		inline constexpr qreal header = 0.18;
		/// The rule under an expanded header.
		inline constexpr qreal header_rule = 0.35;
		/// The rail down a state panel, and a band's mark.
		inline constexpr qreal rail = 0.6;
		/// A neutral header: Mid over Base.
		inline constexpr qreal neutral_header = 0.35;
		/// [[BPR-2515]]. A selected row: the palette's selection colour over
		/// Base at the most strength its inks stay legible on, never under
		/// `selection_least`, lowered by `selection_step` at a time; without
		/// the keyboard, `selection_unfocused` of that.
		inline constexpr qreal selection_least     = 0.2;
		inline constexpr qreal selection_step      = 0.05;
		inline constexpr qreal selection_unfocused = 0.6;
	} // namespace home_strength

	/// \brief Mixes one colour over a ground at the given strength, channel by channel.
	[[nodiscard]] auto mix_colour(const QColor& aTone, const QColor& aGround, qreal aStrength)
		-> QColor;

	/// \brief [[BPR-2515]]. A selected Home row's ground, on which the row
	/// keeps the inks it has at rest.
	///
	/// \details The palette's selection colour over Base at the greatest
	/// strength, from full down to `home_strength::selection_least`, on which
	/// Text keeps 4.5:1 and the quiet ink and every state colour 3:1 (or what
	/// it has on Base, where that is less). A theme whose selection colour is
	/// made to carry text keeps it whole; a saturated system accent becomes a
	/// wash. Without the keyboard, `home_strength::selection_unfocused` of
	/// that strength.
	[[nodiscard]] auto home_selection_ground(
		const QPalette&           aPalette,
		QPalette::ColorGroup      aGroup,
		bool                      aFocused,
		const home_state_colours& aColours) -> QColor;

	/// \brief [[BPR-2515]]. The ring on the row that has the keyboard: the
	/// selection colour, moved toward Text by `home_strength::selection_step`
	/// at a time until it holds 3:1 against `aGround`, so focus shows where the
	/// selection colour is the ground itself.
	[[nodiscard]] auto home_focus_ring(const QPalette& aPalette, QPalette::ColorGroup aGroup, const QColor& aGround)
		-> QColor;

	/// \brief [[BPR-0783]]. The ink an account chip's outline and login, or a
	/// profile's tile, is drawn in.
	///
	/// \details Neutral palette roles only. On Home colour means state, so a chip
	/// drawn in a state's colour would claim a state its account does not have.
	/// [[BPR-1583]] The chip's avatar is the person's own colour instead, the
	/// one they have on every surface.
	struct home_chip_ink
	{
		QColor Label;
		QColor Initial;
		QColor Tile;
		QColor Border;
	};

	/// \brief The chip and tile ink for one palette group; a selected row keeps
	/// the style's own selected text colour.
	[[nodiscard]] auto home_chip_ink_for(
		const QPalette& aPalette, QPalette::ColorGroup aGroup, bool aSelected) -> home_chip_ink;

	/// \brief The one character an avatar tile shows for a login or an owner.
	[[nodiscard]] auto home_tile_initial(const QString& aName) -> QString;

	/// \brief [[BPR-0783]]. An account chip's text: the login, and " on host" off
	/// github.com, which is the one place a host is repeated.
	[[nodiscard]] auto home_account_chip_text(const QString& aLogin, const QString& aHost) -> QString;

	/// \brief What one chip occupies: its tile, the gap and the whole text.
	///
	/// \details Remote literal text is never elided here, so the chip asks for
	/// the width its login needs and the row's text yields instead.
	[[nodiscard]] auto home_chip_size(const QFont& aFont, const QString& aText) -> QSize;

	/// \brief Draws one account chip: the account's avatar ([[BPR-1583]]), then
	/// its text, in a bordered pill.
	void draw_home_chip(
		QPainter&                      aPainter,
		const QRect&                   aRect,
		const QString&                 aText,
		const QFont&                   aFont,
		const home_chip_ink&           aInk,
		const identity_avatar_grounds& aGrounds);

	/// \brief An avatar tile's extent for a font.
	[[nodiscard]] auto home_tile_extent(const QFont& aFont) -> int;

	/// \brief Draws one neutral initial tile, round or with a small radius: the
	/// Profiles sheet's, because a profile is not a person. A person or a GitHub
	/// owner is drawn with `paint_identity_avatar` ([[BPR-1583]]).
	void draw_home_tile(
		QPainter&            aPainter,
		const QRect&         aRect,
		const QString&       aInitial,
		bool                 aRound,
		const QFont&         aFont,
		const home_chip_ink& aInk);

	/// \brief [[BPR-1357]]. Where the pull request a Home row opens stands.
	enum class home_row_open_phase : std::uint8_t {
		none,
		/// Asked for; a turning mark in the line's ink and "Opening #42…".
		opening,
		/// Still unanswered after the core's wait: the step it is on, and Cancel.
		waiting,
		/// It could not be opened: the reason in the failure ink, and Retry.
		failed,
	};

	/// \brief [[BPR-1357]]. The one Home row a pull request is being opened from.
	///
	/// \details Presentation of the core's opening, by the row's identity: the
	/// row's second line gives way to `Line` behind a mark, and the action
	/// place holds `Action` ("Cancel" or "Retry") for as long as it is shown.
	/// `Frame` turns the opening mark; it is animation, and decides nothing.
	struct home_row_open
	{
		QString             Identity;
		home_row_open_phase Phase = home_row_open_phase::none;
		QString             Line;
		QString             Action;
		int                 Frame = 0;

		auto operator==(const home_row_open&) const -> bool = default;
	};

	/// \brief How many steps the opening mark turns through in one revolution.
	inline constexpr int home_open_frames = 12;

	/// \brief [[BPR-1357]]. Draws the opening mark: a faint ring and a turning arc.
	void draw_home_open_mark(QPainter& aPainter, const QRect& aRect, int aFrame, const QColor& aArc, const QColor& aRing);
	/// \brief [[BPR-1407]]. Draws the comment icon: an outlined speech bubble.
	void draw_home_comment_mark(QPainter& aPainter, const QRect& aRect, const QColor& aInk);
	/// \brief [[BPR-1357]]. Draws the failure mark: a ring with an exclamation in it.
	void draw_home_failure_mark(QPainter& aPainter, const QRect& aRect, const QFont& aFont, const QColor& aInk);

	/// \brief [[BPR-0776]]. Draws one Home row: identity and title, the why
	/// sentence ending in the reason word, and the time and progress at the right.
	///
	/// \details One anatomy for the queue and for Recently viewed. The row keeps
	/// the style's own selection, hover and focus painting; its text wraps and is
	/// never elided; its colours and fonts come from the style option, except the
	/// reason word, which is the one place a state colour is drawn.
	///
	/// [[BPR-1365]]. The row of the review this window has open is not a
	/// selection: unselected, its ground is the palette's AlternateBase (the
	/// theme's current-line tint) and it carries a "Reviewing" tag in neutral
	/// ink beside the time. Selected, the style's selection covers the tint and
	/// the tag takes the selected ink, so the two never look alike.
	class home_row_delegate final : public QStyledItemDelegate
	{
	public:
		explicit home_row_delegate(QObject* aParent = nullptr);

		void               set_state_colours(const home_state_colours& aColours);
		[[nodiscard]] auto state_colours() const noexcept -> const home_state_colours&;
		/// \brief Draws a 3-point mark at each row's left ([[BPR-0783]], State headers off).
		void set_marks(bool aMarks);
		/// \brief [[BPR-1357]]. The row a pull request is being opened from.
		void               set_open(home_row_open aOpen);
		[[nodiscard]] auto open() const noexcept -> const home_row_open&;
		/// \brief Whether a row is the one being opened from.
		[[nodiscard]] auto opens(const QModelIndex& aIndex) const -> bool;
		/// \brief Where a row's open action ("Cancel" or "Retry") sits, in the
		/// option's coordinates; empty for a row that has none.
		[[nodiscard]] auto open_action_rect(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const -> QRect;

		void paint(QPainter* aPainter, const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const
			override;
		[[nodiscard]] auto sizeHint(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const
			-> QSize override;

		/// \brief Where a row's action sits, in the option's coordinates; empty for none.
		/// \details The labelled action's place, or the icon action's where the
		/// row has no labelled one.
		[[nodiscard]] static auto action_rect(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex)
			-> QRect;
		/// \brief [[BPR-1365]]. Where the Reviewing tag is painted, in the
		/// option's coordinates; empty for a row that is not the open review.
		[[nodiscard]] auto reviewing_rect(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const
			-> QRect;
		/// \brief Complete leading Draft chip, or empty for a row without that status.
		[[nodiscard]] auto draft_rect(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const -> QRect;
		/// \brief [[BPR-1718]]. The complete verdict chip leading the second
		/// line, in the option's coordinates; empty for a row without a verdict.
		[[nodiscard]] auto verdict_rect(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const -> QRect;
		/// \brief [[BPR-1718]]. Shows the verdict's sentence over its chip.
		auto helpEvent(QHelpEvent* aEvent, QAbstractItemView* aView, const QStyleOptionViewItem& aOption, const QModelIndex& aIndex)
			-> bool override;
		/// \brief [[BPR-1407]]. Where the size and history are painted, in the
		/// option's coordinates; empty for a row without either.
		[[nodiscard]] auto facts_rect(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const -> QRect;
		/// \brief Where the reason word is painted, in the option's coordinates.
		[[nodiscard]] auto reason_rect(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const
			-> QRect;
		/// \brief [[BPR-1865]]. Where the filter's matched characters are
		/// marked, in the option's coordinates: one rectangle per run and line.
		[[nodiscard]] auto mark_rects(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const
			-> std::vector<QRect>;
		/// \brief The laid-out lines of the row's text, first line group then second.
		[[nodiscard]] auto line_texts(const QStyleOptionViewItem& aOption, const QModelIndex& aIndex) const
			-> QStringList;

		static constexpr int minimum_row_height = 44;
		static constexpr int hairline           = 1;
		static constexpr int inset              = 14;
		static constexpr int mark_width         = 3;
		static constexpr int vertical_padding   = 5;
		static constexpr int line_gap           = 1;
		static constexpr int column_gap         = 12;

	private:
		[[nodiscard]] auto state_colour(const QModelIndex& aIndex) const -> QColor;

		home_state_colours Colours;
		home_row_open      Open;
		bool               Marks = false;
	};
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_HOME_ROW_DELEGATE_HPP
