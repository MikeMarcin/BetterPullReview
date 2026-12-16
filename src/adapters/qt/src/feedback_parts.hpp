#ifndef BPR_SRC_ADAPTERS_QT_SRC_FEEDBACK_PARTS_HPP
#define BPR_SRC_ADAPTERS_QT_SRC_FEEDBACK_PARTS_HPP

#include "bpr/core/feedback_disposition.hpp"

#include <QAbstractButton>
#include <QColor>
#include <QFrame>
#include <QIcon>
#include <QPalette>
#include <QPushButton>
#include <QString>
#include <QToolButton>
#include <QWidget>

#include <cstdint>
#include <optional>

class QEnterEvent;
class QFocusEvent;
class QMouseEvent;
class QPaintEvent;
class QPainter;

/// \file
/// \brief [[BPR-2607]]. The parts Author's Feedback tab is drawn from.
///
/// \details Feedback is a drawer tab, so it is drawn in the drawer's own
/// vocabulary (RFC-BPR-0085) rather than from stock widgets: an item is the
/// Comments drawer's card, led by the reviewer's face; its disposition is the
/// pill the replies sheet shows for the same item; what the agent proposes
/// is dashed until the author takes it (principle 3), and so is a reply not
/// yet sent. Everything is painted from palette roles, the Agent accent and
/// the colours of meaning the drawer already has; nothing here uses a style
/// sheet, starts a run or decides what an item is.
namespace bpr::qt::feedback_parts {
	/// \brief A disposition's name, as Feedback and the replies sheet say it.
	[[nodiscard]] auto disposition_words(core::feedback_disposition aDisposition) -> QString;
	/// \brief A disposition's ink: fixing is the green of a change made, a
	/// reply the teal of an answer, already addressed the blue of what is
	/// there, declining the quiet ink.
	[[nodiscard]] auto disposition_ink(core::feedback_disposition aDisposition, const QPalette& aPalette) -> QColor;
	/// \brief The blue of what is new and of where you write, as words on
	/// the palette's window: its highlight, moved toward the text's ink only
	/// as far as it must to read there.
	[[nodiscard]] auto new_ink(const QPalette& aPalette) -> QColor;
	/// \brief A link's ink as words on the palette's window: its `Link`,
	/// moved toward the text's ink only as far as it must to read there. A
	/// dark palette that leaves `Link` at Qt's own blue is not read on its
	/// window.
	[[nodiscard]] auto link_ink(const QPalette& aPalette) -> QColor;
	/// \brief The hairline between two parts of a drawer page.
	[[nodiscard]] auto rule_colour(const QPalette& aPalette) -> QColor;

	/// \brief A one-pixel rule across its width, short of each end by its inset.
	class hairline final : public QWidget
	{
	public:
		explicit hairline(QWidget* aParent = nullptr, int aInset = 0);

		/// \brief Whether the rule is drawn. Beside a lifted card, whose own
		/// edge parts it from its neighbour, it keeps its room and draws nothing.
		void set_drawn(bool aDrawn);

	protected:
		void paintEvent(QPaintEvent* aEvent) override;

	private:
		int  Inset = 0;
		bool Drawn = true;
	};

	/// \brief The foot's one filled button: the stage's decision.
	///
	/// \details Filled in every style, so the decision reads the same on each
	/// platform: the Agent accent with the window's colour for its words while
	/// it starts or continues an agent run (`agent_run_control`), otherwise
	/// the palette's `Highlight` and `HighlightedText`, as an accented tool
	/// is. Disabled, the fill fades toward the window.
	class decision_button final : public QPushButton
	{
	public:
		explicit decision_button(const QString& aText, QWidget* aParent = nullptr);

		[[nodiscard]] auto sizeHint() const -> QSize override;
		[[nodiscard]] auto minimumSizeHint() const -> QSize override { return sizeHint(); }

	protected:
		void paintEvent(QPaintEvent* aEvent) override;
		void focusInEvent(QFocusEvent* aEvent) override;

	private:
		bool KeyboardFocus = false;
	};

	/// \brief The same decision with another way to take it in a menu: a
	/// press on the words takes the decision, a press on the chevron at its
	/// end opens the menu.
	class decision_menu_button final : public QToolButton
	{
	public:
		explicit decision_menu_button(QWidget* aParent = nullptr);

		[[nodiscard]] auto sizeHint() const -> QSize override;
		[[nodiscard]] auto minimumSizeHint() const -> QSize override { return sizeHint(); }

	protected:
		void paintEvent(QPaintEvent* aEvent) override;
		void mousePressEvent(QMouseEvent* aEvent) override;
		void focusInEvent(QFocusEvent* aEvent) override;

	private:
		/// The chevron's zone at the button's end; empty with no menu.
		[[nodiscard]] auto menu_zone() const -> QRect;

		bool KeyboardFocus = false;
	};

	/// \brief The workflow's stages as a rail of short segments: those done,
	/// the one Feedback stands at, and those to come. The stage's name stands
	/// beside it; the rail says only where it is among the others.
	class stage_rail final : public QWidget
	{
	public:
		explicit stage_rail(QWidget* aParent = nullptr);

		/// \brief `aCurrent` of `aCount` stages, counted from zero.
		void               set_stage(int aCurrent, int aCount);
		[[nodiscard]] auto current() const noexcept -> int { return Current; }
		[[nodiscard]] auto sizeHint() const -> QSize override;
		[[nodiscard]] auto minimumSizeHint() const -> QSize override { return sizeHint(); }

	protected:
		void paintEvent(QPaintEvent* aEvent) override;

	private:
		int Current = 0;
		int Count   = 4;
	};

	/// \brief An item's Select control: the face of who raised it, which
	/// turns into a tick while the item is selected.
	///
	/// \details At rest it is the avatar the Comments drawer leads a
	/// conversation with, so an unselected page carries no control of its
	/// own. Under the pointer it wears a ring; checked, it is a filled disc
	/// with a tick in the blue of where you write. A failed check has no
	/// person: it shows the failure's mark instead. It is a checkable button
	/// with one keyboard stop; its accessible name says what it selects.
	class select_face final : public QAbstractButton
	{
	public:
		explicit select_face(QWidget* aParent = nullptr);

		/// \brief The login whose face it shows; empty is the neutral face.
		void set_person(const QString& aLogin);
		/// \brief A failed check's mark in place of a face.
		void set_failed_check();
		/// \brief Whether a press selects. Without it the face is only a
		/// face: no keyboard stop, no hand, and a press goes to the card.
		void               set_selects(bool aSelects);
		[[nodiscard]] auto sizeHint() const -> QSize override;
		[[nodiscard]] auto minimumSizeHint() const -> QSize override { return sizeHint(); }

	protected:
		void paintEvent(QPaintEvent* aEvent) override;
		void enterEvent(QEnterEvent* aEvent) override;
		void leaveEvent(QEvent* aEvent) override;

	private:
		QString Login;
		bool    FailedCheck = false;
	};

	/// \brief An item's disposition as the pill the replies sheet shows for
	/// it, pressed to choose another: an outline and a word in the
	/// disposition's ink, and a chevron for the menu it opens.
	class disposition_pill final : public QToolButton
	{
	public:
		explicit disposition_pill(QWidget* aParent = nullptr);

		/// \brief The disposition it wears; none is the quiet "Not decided".
		void               set_disposition(std::optional<core::feedback_disposition> aDisposition);
		[[nodiscard]] auto disposition() const noexcept -> std::optional<core::feedback_disposition> { return Disposition; }
		[[nodiscard]] auto sizeHint() const -> QSize override;
		[[nodiscard]] auto minimumSizeHint() const -> QSize override { return sizeHint(); }

	protected:
		void paintEvent(QPaintEvent* aEvent) override;
		void focusInEvent(QFocusEvent* aEvent) override;

	private:
		std::optional<core::feedback_disposition> Disposition;
		bool                                      KeyboardFocus = false;
	};

	/// \brief [[BPR-2639]]. The glyph of Suggest an answer: the agent's
	/// four-point spark, solid, with a tick at its foot.
	///
	/// \details The owner, 2026-12-15: "a smaller AI glyph almost like
	/// enhance but different". Enhance is the spark with what it works on, a
	/// nib; this is the same spark with what it gives, an answer's tick. It
	/// is not the Agent tab's pair of outlined sparks, which names a place.
	/// Draws `aSide` logical pixels square at the painter's origin.
	void               paint_suggest_glyph(QPainter& aPainter, qreal aSide, const QColor& aInk);
	[[nodiscard]] auto suggest_icon(const QPalette& aPalette) -> QIcon;

	/// \brief [[BPR-2639]]. An item's Suggest an answer: the glyph alone,
	/// beside the item's disposition, as tall as its pill.
	///
	/// \details It starts a run, so it wears the Agent accent. While the
	/// agent is asked about its item it is a stop square in the ordinary ink
	/// and a press stops the question, as Enhance does. Its accessible name
	/// and tooltip say which; the holder sets them.
	class suggest_button final : public QToolButton
	{
	public:
		explicit suggest_button(QWidget* aParent = nullptr);

		/// \brief Whether the agent is being asked about this item: Stop.
		void               set_asking(bool aAsking);
		[[nodiscard]] auto asking() const noexcept -> bool { return Asking; }
		[[nodiscard]] auto sizeHint() const -> QSize override;
		[[nodiscard]] auto minimumSizeHint() const -> QSize override { return sizeHint(); }

	protected:
		void paintEvent(QPaintEvent* aEvent) override;
		void focusInEvent(QFocusEvent* aEvent) override;
		void changeEvent(QEvent* aEvent) override;

	private:
		void restyle();

		bool Asking        = false;
		bool KeyboardFocus = false;
		bool Restyling     = false;
	};

	/// \brief [[BPR-2639]]. Address all: the report's one ask about every
	/// item, at the head's right end, where each item's own ask stands on
	/// its card.
	///
	/// \details The owner, 2026-12-15: "Like "Address all" in blue maybe."
	/// The Agent accent as its words and its glyph on a wash of the same
	/// accent, so it reads as the agent's action at a glance and the foot's
	/// filled button stays the page's one decision. While it does not start
	/// a run (no agent is chosen) it wears the ordinary roles.
	class address_all_button final : public QPushButton
	{
	public:
		explicit address_all_button(const QString& aText, QWidget* aParent = nullptr);

		[[nodiscard]] auto sizeHint() const -> QSize override;
		[[nodiscard]] auto minimumSizeHint() const -> QSize override { return sizeHint(); }
		/// \brief The wash under its words at rest, as painted: the accent
		/// over the window.
		[[nodiscard]] auto wash() const -> QColor;

	protected:
		void paintEvent(QPaintEvent* aEvent) override;
		void focusInEvent(QFocusEvent* aEvent) override;

	private:
		bool KeyboardFocus = false;
	};

	/// \brief An item's place (`path:line`), which is itself the way to its
	/// lines in the candidate when they are found there ([[BPR-2314]]: a line
	/// that reads as a link is pressed, not a button beside it).
	///
	/// \details One line, shortened in its middle where the drawer is
	/// narrow, with the whole place in its tooltip. While it opens something
	/// it has the pointing hand and an underline under the pointer; a place
	/// with no lines in the candidate is quiet words that press nothing.
	class place_link final : public QAbstractButton
	{
	public:
		explicit place_link(QWidget* aParent = nullptr);

		/// \brief Whether a press opens the place.
		void               set_opens(bool aOpens);
		[[nodiscard]] auto opens() const noexcept -> bool { return Opens; }
		[[nodiscard]] auto sizeHint() const -> QSize override;
		[[nodiscard]] auto minimumSizeHint() const -> QSize override;

	protected:
		void paintEvent(QPaintEvent* aEvent) override;
		void enterEvent(QEnterEvent* aEvent) override;
		void leaveEvent(QEvent* aEvent) override;

	private:
		bool Opens = false;
	};

	/// \brief Whose words a note holds, and whether they have been taken.
	enum class note_look : std::uint8_t {
		/// The agent's, not yet taken: a dashed outline in the Agent accent
		/// over its faint wash.
		agent,
		/// Taken or reported, with nothing left to decide: no box, only a
		/// rule at its left.
		taken,
		/// Only the author can answer: the attention amber.
		attention,
		/// The author's own words, not yet sent: the dashed outline a draft
		/// comment wears.
		unsent,
	};

	/// \brief A block of an item's card that holds someone's words about it:
	/// the agent's proposal, and a reply waiting to be sent.
	class note final : public QFrame
	{
	public:
		explicit note(note_look aLook, QWidget* aParent = nullptr);

		void               set_look(note_look aLook);
		[[nodiscard]] auto look() const noexcept -> note_look { return Look; }

	protected:
		void paintEvent(QPaintEvent* aEvent) override;

	private:
		void fit_margins();

		note_look Look;
	};
} // namespace bpr::qt::feedback_parts

#endif // BPR_SRC_ADAPTERS_QT_SRC_FEEDBACK_PARTS_HPP
