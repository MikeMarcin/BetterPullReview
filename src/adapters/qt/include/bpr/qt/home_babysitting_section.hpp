#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_HOME_BABYSITTING_SECTION_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_HOME_BABYSITTING_SECTION_HPP

#include "bpr/core/babysat_status.hpp"
#include "bpr/core/babysitting.hpp"
#include "bpr/core/babysitting_preparation.hpp"

#include <QColor>
#include <QDialog>
#include <QString>
#include <QWidget>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

class QCheckBox;
class QPushButton;
class QVBoxLayout;
class QDoubleSpinBox;
class QAction;
class QComboBox;
class QEvent;
class QGridLayout;
class QLabel;
class QMenu;
class QPoint;
class QTableWidget;
class QSpinBox;
class QToolButton;

/// \file
/// \brief RFC-BPR-0138 as amended by the owner on 2026-12-08 ([[BPR-2553]]).
/// Home's Babysitting section: one compact line per babysat pull request, the
/// activity log it opens, and Babysitting Options.
///
/// \details The owner, rejecting a row mark and a log popover: "Why not just a
/// category on home?", then "Yes, a section", "They don't have to leave their
/// sections though" and "You can even design a compact form for babysit
/// section, it doesn't have to look like the rest necessarily". Every row
/// also stays in its RFC-BPR-0098 move section. The section decides nothing:
/// the window builds its lines from the core's babysitting state and Home's
/// queue, and it reports a line opened and a log asked for.
namespace bpr::qt {
	class quiet_tool_button;

	/// \brief One line of the Babysitting section, as the window built it.
	///
	/// \details The line's form is the section's; what it says is here, so
	/// another form is a layout and not a new projection.
	struct home_babysat_line
	{
		core::pull_request_ref Ref;
		/// "#17".
		QString Number;
		/// The pull request's title; empty when not known.
		QString Title;
		/// "octo-org/review-repository".
		QString Repository;
		/// The next move's word ("Failing", "Waiting"), or how babysitting
		/// ended ("Merged", "Closed").
		QString Move;
		/// The move's colour; invalid for a neutral word.
		QColor Tone;
		/// The newest log entry's words, and how long ago.
		QString Latest;
		QString When;
		/// The newest entry is one I have not seen, and whether it is a raise.
		bool Unseen = false;
		bool Raised = false;
		/// Babysitting ended; the line stays while its log is kept.
		bool Ended = false;
		/// RFC-BPR-0144 ([[BPR-2567]]). The status's one button while a raise
		/// stands, shown on the line always, not on hover; empty for none. Its
		/// tip says what it will do.
		QString Button;
		QString ButtonTip;
		/// A pressed write of this pull request is on its way.
		bool Pressing = false;

		auto operator==(const home_babysat_line&) const -> bool = default;
	};

	/// \brief The Babysitting section's content: a sentence for the rate
	/// floor, then a line per babysat pull request. Its Pause is the panel
	/// header's (`pause_button`, which the window hands to the header).
	class home_babysitting_section final : public QWidget
	{
	public:
		explicit home_babysitting_section(QWidget* aParent = nullptr);

		void set_lines(std::vector<home_babysat_line> aLines);
		/// \brief Reads held back by the rate floor; empty for none. Paused is
		/// the header's word, not a sentence here.
		void set_status(const QString& aStatus);
		/// \brief The owner, rejecting Pause in a row's menu ("it reads the
		/// same as stop"): Pause Babysitting and Resume Babysitting are the
		/// section's, for every babysat pull request at once. Rejecting it on a
		/// row of its own ("Make it a button on the section header to save
		/// space"), the button reads Pause or Resume on the section's header
		/// line; its accessible name and tooltip say Pause Babysitting or Resume
		/// Babysitting. Rejecting a separate Paused word there ("a single
		/// button, can use fill color and label to denote pause resume"), it is
		/// one bordered button, filled with the accent while paused. `aShown`
		/// while anything is babysat or paused.
		void set_paused(bool aPaused, bool aShown, bool aEnabled);
		/// \brief Told `true` to pause, `false` to resume.
		void               set_pause_dispatch(std::function<void(bool)> aDispatch);
		[[nodiscard]] auto pause_button() const noexcept -> quiet_tool_button*;
		void               set_open_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch);
		void               set_log_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch);
		void               set_options_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch);
		/// \brief The owner, 2026-12-09 ([[BPR-2557]]): Show in Home (also a
		/// double click on the line outside its title and Log) selects and
		/// scrolls to the pull request's row in its move section; Stop
		/// Babysitting ends it from the line.
		void set_show_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch);
		void set_stop_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch);
		/// \brief The owner, 2026-12-17: "I should be able to remove something
		/// from babysitting once it's merged." An ended line's menu offers
		/// Remove from Babysitting where a babysat line's offers Stop
		/// Babysitting; it takes the line and its log off the profile.
		void set_remove_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch);
		/// \brief [[BPR-2662]]. The owner, 2026-12-17: "I should be able to go
		/// to the GitHub pr page from a babysitted context menu on home." The
		/// line's menu offers Open on GitHub, as a Home row's does, on every
		/// line, an ended one too. It names the pull request; the window's
		/// host admits it and opens the page.
		void set_page_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch);
		/// \brief RFC-BPR-0144 ([[BPR-2567]]). The line's move word, and
		/// Babysitting Status in its menu, open the status; the line's button
		/// is the status's one button.
		void set_status_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch);
		void set_button_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch);
		/// \brief The line's button; null for a line with none.
		[[nodiscard]] auto action_button(std::size_t aLine) const -> QToolButton*;
		/// \brief The line's move word, which opens the status.
		[[nodiscard]] auto move_label(std::size_t aLine) const -> QLabel*;
		/// \brief The owner, 2026-12-08 ([[BPR-2557]]): "Babysitting options
		/// should be available on the context menu of the row in the
		/// babysitting section." A line's context menu (right click or the
		/// menu key on its title or Log) holds Babysitting Options… and
		/// Babysitting Log for that line; Options is off for an ended line.
		[[nodiscard]] auto line_menu() const noexcept -> QMenu*;
		/// \brief Shows the line's menu at `aGlobal`; false for no such line.
		auto show_line_menu(std::size_t aLine, const QPoint& aGlobal) -> bool;

		[[nodiscard]] auto lines() const noexcept -> const std::vector<home_babysat_line>&;
		[[nodiscard]] auto status_label() const noexcept -> QLabel*;
		/// \brief The line's title link, which opens the pull request.
		[[nodiscard]] auto open_label(std::size_t aLine) const -> QLabel*;
		/// \brief The line's Log button.
		[[nodiscard]] auto log_button(std::size_t aLine) const -> QToolButton*;
		/// \brief The keyboard stops of the lines, in reading order; Pause is the
		/// header's and comes before them.
		[[nodiscard]] auto focus_chain() const -> std::vector<QWidget*>;

	protected:
		void changeEvent(QEvent* aEvent) override;
		auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override;

	private:
		void rebuild();

		struct line_widgets
		{
			QLabel*      Dot  = nullptr;
			QLabel*      Open = nullptr;
			QLabel*      Move = nullptr;
			QLabel*      Note = nullptr;
			QLabel*      When = nullptr;
			QToolButton* Act  = nullptr;
			QToolButton* Log  = nullptr;
		};

		std::vector<home_babysat_line>                     Lines;
		std::vector<line_widgets>                          Widgets;
		QLabel*                                            Status = nullptr;
		quiet_tool_button*                                 Pause  = nullptr;
		bool                                               Paused = false;
		std::function<void(bool)>                          PauseDispatch;
		QGridLayout*                                       Grid = nullptr;
		std::function<void(const core::pull_request_ref&)> OpenDispatch;
		std::function<void(const core::pull_request_ref&)> LogDispatch;
		std::function<void(const core::pull_request_ref&)> OptionsDispatch;
		QMenu*                                             LineMenu    = nullptr;
		QAction*                                           LineOptions = nullptr;
		QAction*                                           LineLog     = nullptr;
		QAction*                                           LineShow    = nullptr;
		QAction*                                           LineStop    = nullptr;
		QAction*                                           LineRemove  = nullptr;
		QAction*                                           LinePage    = nullptr;
		std::function<void(const core::pull_request_ref&)> ShowDispatch;
		std::function<void(const core::pull_request_ref&)> PageDispatch;
		std::function<void(const core::pull_request_ref&)> StopDispatch;
		std::function<void(const core::pull_request_ref&)> RemoveDispatch;
		QAction*                                           LineStatus = nullptr;
		std::function<void(const core::pull_request_ref&)> StatusDispatch;
		std::function<void(const core::pull_request_ref&)> ButtonDispatch;
		std::optional<core::pull_request_ref>              MenuRef;
	};

	/// \brief RFC-BPR-0144 ([[BPR-2567]]). A babysat pull request's status:
	/// what is wrong, with an agent's answers marked as its claims and opening
	/// in full; where it stands; what the button will do; and one primary
	/// button. It decides nothing: the core assembled the status and chose the
	/// button, and the dialog reports a press.
	///
	/// \details Its three parts are drawn as what they are. What is wrong is
	/// the one toned card, in the colour of its raise; an agent's claim is set
	/// off inside it as a quotation, and its answer opens under it. Where it
	/// stands is a ledger of names and values headed by when it was read, with
	/// Check now beside that time: reading again is about the facts, not the
	/// decision. The decision is the band at the foot: what the button will
	/// do, then that button, alone with Close. The dialog is as tall as what
	/// it shows and grows when an answer opens; an answer left open stays open
	/// while the same pull request is presented again (RFC-BPR-0136).
	class babysitting_status_dialog final : public QDialog
	{
	public:
		explicit babysitting_status_dialog(QWidget* aParent = nullptr);
		/// \brief Shows `aStatus`. `aRead` says when it was last read
		/// ("Read 2 min ago"); `aPressing` while its write is on its way.
		void present(const core::babysat_status& aStatus, const QString& aHeading, const QString& aRead, bool aPressing);
		/// \brief Told the status whose button was pressed.
		void               set_button_dispatch(std::function<void(const core::babysat_status&)> aDispatch);
		void               set_check_now_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch);
		[[nodiscard]] auto status() const noexcept -> const std::optional<core::babysat_status>&;
		[[nodiscard]] auto heading() const noexcept -> QLabel*;
		[[nodiscard]] auto primary() const noexcept -> QPushButton*;
		[[nodiscard]] auto check_now() const noexcept -> QPushButton*;
		[[nodiscard]] auto will() const noexcept -> QLabel*;
		[[nodiscard]] auto read_label() const noexcept -> QLabel*;
		/// \brief What is wrong, a label a line; an agent's claim is followed
		/// by its answer in full, hidden until asked for.
		[[nodiscard]] auto wrong() const -> std::vector<QLabel*>;
		/// \brief Where it stands, a label a line. A label's text is the
		/// core's whole line ("Checks: 2 passed"), which it draws as a name
		/// and its value.
		[[nodiscard]] auto standing() const -> std::vector<QLabel*>;
		/// \brief The card what is wrong is drawn in; hidden when nothing is.
		[[nodiscard]] auto callout() const noexcept -> QWidget*;

	protected:
		void changeEvent(QEvent* aEvent) override;

	private:
		void clear(QVBoxLayout& aLayout);
		void apply_fonts();
		void rebuild();
		void fit();

		std::optional<core::babysat_status> StatusShown;
		QString                             HeadingShown;
		QString                             ReadShown;
		bool                                PressingShown = false;
		/// The claims whose answers I opened, of the pull request shown.
		std::vector<std::string>                           Opened;
		QLabel*                                            Heading    = nullptr;
		QLabel*                                            Where      = nullptr;
		QWidget*                                           Callout    = nullptr;
		QVBoxLayout*                                       WrongLines = nullptr;
		std::vector<QLabel*>                               WrongLabels;
		QLabel*                                            StandingTitle = nullptr;
		QVBoxLayout*                                       StandingLines = nullptr;
		std::vector<QLabel*>                               StandingLabels;
		QLabel*                                            ReadAt   = nullptr;
		QLabel*                                            Will     = nullptr;
		QPushButton*                                       Primary  = nullptr;
		QPushButton*                                       CheckNow = nullptr;
		std::function<void(const core::babysat_status&)>   ButtonDispatch;
		std::function<void(const core::pull_request_ref&)> CheckNowDispatch;
	};

	/// \brief The Babysitting section's collapsed summary: "3 babysat; 1 new
	/// raise". Paused is said by the header itself.
	[[nodiscard]] auto home_babysitting_summary(const core::babysitting_state& aState) -> QString;

	/// \brief A log entry as the section's line says it, beside the move's
	/// word: "Failing: build-linux" is "build-linux failed", and "Blocked: " or
	/// "Returned: " is dropped, as the notification says them.
	[[nodiscard]] auto home_babysat_note(const core::babysat_log_entry& aEntry) -> QString;

	/// \brief How long ago, compactly: "now", "4 min", "2 h", "3 d"; the
	/// clock time without `aNow`.
	[[nodiscard]] auto home_babysat_age(std::int64_t aAt, std::optional<std::int64_t> aNow) -> QString;

	/// \brief One babysat pull request's activity log, newest first, with a
	/// line where I last looked: a table of the time and the message, as the
	/// owner asked ("a table with columns for the timestamp and messages"). It holds no source or comment text: the log's
	/// entries are names, logins, counts and short commit ids.
	class babysitting_log_dialog final : public QDialog
	{
	public:
		explicit babysitting_log_dialog(QWidget* aParent = nullptr);

		/// \brief Shows this log; `aLastLooked` is when I looked before opening it.
		/// RFC-BPR-0141 ([[BPR-2561]]): `aRuns` are this babysitting's preparation
		/// runs. A raise's entry names the answers prepared for it, and a second
		/// table lists each run with its kind, agent, duration and reported cost.
		void present(const core::babysat_pull_request& aPullRequest, const QString& aHeading, std::optional<std::int64_t> aLastLooked,
					 const std::vector<core::babysat_preparation_run>& aRuns = { }, const core::babysat_preparation_budget& aBudget = { });
		/// \brief The preparation runs, newest first; hidden when there are none.
		[[nodiscard]] auto runs() const noexcept -> QTableWidget*;
		[[nodiscard]] auto ref() const noexcept -> const std::optional<core::pull_request_ref>&;
		[[nodiscard]] auto entries() const noexcept -> QTableWidget*;
		[[nodiscard]] auto heading() const noexcept -> QLabel*;

	private:
		std::optional<core::pull_request_ref> Ref;
		QLabel*                               Heading     = nullptr;
		QTableWidget*                         Entries     = nullptr;
		QLabel*                               RunsHeading = nullptr;
		QTableWidget*                         Runs        = nullptr;
	};

	/// \brief What is raised for a babysat pull request, and how long reviewers
	/// may be awaited: Babysitting Options… and the Settings defaults.
	class babysitting_options_form final : public QWidget
	{
	public:
		/// \brief `aPrepareHere` lays Agent preparation out in the form's own
		/// column; Babysitting Options… lays it out in a section of its own.
		explicit babysitting_options_form(QWidget* aParent = nullptr, bool aPrepareHere = true);

		void               set_options(const core::babysat_options& aOptions);
		[[nodiscard]] auto options() const -> core::babysat_options;
		/// \brief Told on every change the person makes.
		void set_change_observer(std::function<void()> aObserver);

		[[nodiscard]] auto raise_ready() const noexcept -> QCheckBox*;
		[[nodiscard]] auto raise_still_waiting() const noexcept -> QCheckBox*;
		[[nodiscard]] auto wait_days() const noexcept -> QSpinBox*;
		/// \brief RFC-BPR-0141 ([[BPR-2561]]). Agent preparation: on for this
		/// pull request, or in Settings for new ones.
		[[nodiscard]] auto prepare() const noexcept -> QCheckBox*;

	private:
		QCheckBox*            Prepare           = nullptr;
		QCheckBox*            RaiseReady        = nullptr;
		QCheckBox*            RaiseStillWaiting = nullptr;
		QSpinBox*             WaitDays          = nullptr;
		std::function<void()> Observer;
		bool                  Setting = false;
	};

	/// \brief Babysitting Options… for one babysat pull request.
	class babysitting_options_dialog final : public QDialog
	{
	public:
		explicit babysitting_options_dialog(QWidget* aParent = nullptr);

		/// \brief RFC-BPR-0139. `aBase` names the branch Merge the base in merges.
		/// RFC-BPR-0141 ([[BPR-2561]]). `aPreparation` is what Agent preparation
		/// starts, in the core's words (`core::babysat_preparation_statement`),
		/// or why nothing runs.
		void               present(const core::pull_request_ref& aRef, const QString& aHeading, const core::babysat_options& aOptions, const QString& aBase = { }, const QString& aPreparation = { });
		[[nodiscard]] auto ref() const noexcept -> const std::optional<core::pull_request_ref>&;
		[[nodiscard]] auto form() const noexcept -> babysitting_options_form*;
		/// \brief "Babysitting #4037 Resize …" on one line, the title elided.
		[[nodiscard]] auto heading() const noexcept -> QLabel*;
		/// \brief The form's options with the two acts (RFC-BPR-0139), which
		/// are this pull request's alone and never a default.
		[[nodiscard]] auto options() const -> core::babysat_options;
		[[nodiscard]] auto rerun() const noexcept -> QComboBox*;
		[[nodiscard]] auto merge_base() const noexcept -> QCheckBox*;
		/// \brief What turning each act on allows, in the core's words; hidden while it is off.
		[[nodiscard]] auto rerun_grant() const noexcept -> QLabel*;
		[[nodiscard]] auto merge_grant() const noexcept -> QLabel*;
		/// \brief What Agent preparation starts, or why nothing runs.
		[[nodiscard]] auto preparation() const noexcept -> QLabel*;

	private:
		void show_grants();

		std::optional<core::pull_request_ref> Ref;
		QString                               Base;
		QLabel*                               Heading     = nullptr;
		babysitting_options_form*             Form        = nullptr;
		QComboBox*                            Rerun       = nullptr;
		QLabel*                               RerunGrant  = nullptr;
		QCheckBox*                            MergeBase   = nullptr;
		QLabel*                               MergeGrant  = nullptr;
		QLabel*                               Preparation = nullptr;
	};

	/// \brief RFC-BPR-0141 ([[BPR-2561]]). The preparation budget in Settings:
	/// runs per pull request and per profile in 24 hours, the spend where the
	/// agent reports cost, and the minutes a run may take.
	class babysitting_budget_form final : public QWidget
	{
	public:
		explicit babysitting_budget_form(QWidget* aParent = nullptr);

		void               set_budget(const core::babysat_preparation_budget& aBudget);
		[[nodiscard]] auto budget() const -> core::babysat_preparation_budget;
		void               set_change_observer(std::function<void()> aObserver);

		[[nodiscard]] auto per_pull_request() const noexcept -> QSpinBox*;
		[[nodiscard]] auto per_profile() const noexcept -> QSpinBox*;
		[[nodiscard]] auto spend() const noexcept -> QDoubleSpinBox*;
		[[nodiscard]] auto minutes() const noexcept -> QSpinBox*;

	private:
		QSpinBox*                        PerPullRequest = nullptr;
		QSpinBox*                        PerProfile     = nullptr;
		QDoubleSpinBox*                  Spend          = nullptr;
		QSpinBox*                        Minutes        = nullptr;
		core::babysat_preparation_budget Kept;
		std::function<void()>            Observer;
		bool                             Setting = false;
	};

	/// \brief RFC-BPR-0140 ([[BPR-2559]]). Settings' Babysitting section on
	/// Home & queue: Review's card (its title in the header strip), the
	/// defaults new babysitting takes, and "Babysit every pull request I
	/// review", then the preparation budget. Its switches share one left edge.
	class babysitting_settings_card final : public QWidget
	{
	public:
		explicit babysitting_settings_card(QWidget* aParent = nullptr);

		[[nodiscard]] auto form() const noexcept -> babysitting_options_form*;
		[[nodiscard]] auto babysit_reviewed() const noexcept -> QCheckBox*;
		/// \brief RFC-BPR-0141's preparation budget.
		[[nodiscard]] auto budget() const noexcept -> babysitting_budget_form*;

	private:
		babysitting_options_form* Form     = nullptr;
		QCheckBox*                Reviewed = nullptr;
		babysitting_budget_form*  Budget   = nullptr;
	};

	/// \brief RFC-BPR-0141 AC01. Said once, at the profile's first Babysit:
	/// which questions may run, with which agent, under
	/// what budget; or, with no agent set up, why nothing runs.
	class babysitting_statement_dialog final : public QDialog
	{
	public:
		explicit babysitting_statement_dialog(QWidget* aParent = nullptr);

		void               present(const QString& aStatement);
		[[nodiscard]] auto statement() const noexcept -> QLabel*;

	private:
		QLabel* Statement = nullptr;
	};

	/// \brief RFC-BPR-0141 AC09. The mark a prepared answer wears where it
	/// waits: prepared by babysitting, the commit it was asked about and when,
	/// that the head has moved since when it has, and Discard.
	class prepared_answer_mark final : public QWidget
	{
	public:
		explicit prepared_answer_mark(QWidget* aParent = nullptr);

		/// \brief `aCurrentHead` is the pull request's head as last read.
		void               present(const core::babysat_preparation_run& aRun, const std::string& aCurrentHead);
		void               set_discard_dispatch(std::function<void(std::uint64_t)> aDispatch);
		[[nodiscard]] auto mark() const noexcept -> QLabel*;
		[[nodiscard]] auto moved() const noexcept -> QLabel*;
		[[nodiscard]] auto discard_button() const noexcept -> QToolButton*;

	private:
		std::uint64_t                      Run     = 0U;
		QLabel*                            Mark    = nullptr;
		QLabel*                            Moved   = nullptr;
		quiet_tool_button*                 Discard = nullptr;
		std::function<void(std::uint64_t)> DiscardDispatch;
	};

	class markdown_body_view;
	class quiet_push_button;

	/// \brief RFC-BPR-0141 ([[BPR-2562]]). The answers babysitting prepared
	/// for the pull request, where they wait in its Agent tab: each under
	/// what it answers, with its mark (prepared by babysitting, its commit
	/// and time, whether the head moved since, Discard) and Ask more, which
	/// continues it as Ask more on a pressed answer does. Hidden with none.
	class prepared_answers_view final : public QWidget
	{
	public:
		explicit prepared_answers_view(QWidget* aParent = nullptr);

		/// \brief The answers, newest first; `aCurrentHead` is the pull
		/// request's head as last read.
		void present(const std::vector<core::babysat_preparation_run>& aRuns, const std::string& aCurrentHead);
		void set_discard_dispatch(std::function<void(std::uint64_t)> aDispatch);
		/// [[BPR-2564]]. A prepared report opens as a document and closes
		/// when the preparation is discarded.
		using report_dispatch = std::function<void(const core::babysat_preparation_run&, const QString&)>;
		void               set_report_dispatch(report_dispatch aOpen, std::function<void(std::uint64_t)> aClose);
		[[nodiscard]] auto report_button(std::size_t aIndex) const -> QPushButton*;
		/// \brief Ask more: the question the answer answers, the answer, and
		/// whether it answers a failed check (RFC-BPR-0143 AC09).
		void set_ask_more_dispatch(std::function<void(const QString& aQuestion, const QString& aAnswer, bool aCheckAnswer)> aDispatch);

		[[nodiscard]] auto count() const noexcept -> std::size_t { return Items.size(); }
		[[nodiscard]] auto run(std::size_t aIndex) const -> std::uint64_t;
		[[nodiscard]] auto question(std::size_t aIndex) const -> QString;
		[[nodiscard]] auto answer(std::size_t aIndex) const -> QString;
		[[nodiscard]] auto mark(std::size_t aIndex) const -> prepared_answer_mark*;
		[[nodiscard]] auto ask_more_button(std::size_t aIndex) const -> QPushButton*;

	private:
		struct item
		{
			core::babysat_preparation_run Run;
			QWidget*                      Card    = nullptr;
			prepared_answer_mark*         Mark    = nullptr;
			quiet_push_button*            Report  = nullptr;
			quiet_push_button*            AskMore = nullptr;
		};

		report_dispatch                                           OpenReport;
		std::function<void(std::uint64_t)>                        CloseReport;
		QVBoxLayout*                                              Column = nullptr;
		std::vector<item>                                         Items;
		std::function<void(std::uint64_t)>                        DiscardDispatch;
		std::function<void(const QString&, const QString&, bool)> AskMoreDispatch;
	};
} // namespace bpr::qt

#endif
