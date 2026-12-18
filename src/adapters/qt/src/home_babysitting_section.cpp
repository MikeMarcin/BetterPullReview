// RFC-BPR-0138 as amended by the owner on 2026-12-08 ([[BPR-2553]]). Home's
// Babysitting section in its compact form, its activity log and Babysitting
// Options. Presentation only: the window builds the lines from the core's
// babysitting state and Home's queue.
#include "bpr/qt/home_babysitting_section.hpp"

#include "agent_card_frame.hpp"
#include "bpr/qt/feedback_label_controls.hpp"
#include "bpr/qt/markdown_body_view.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/quiet_tool_button.hpp"
#include "settings_card.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QFont>
#include <QFontMetrics>
#include <QFormLayout>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QPainter>
#include <QPalette>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bpr::qt {
	namespace {
		constexpr auto seconds_per_day = std::int64_t{ 24 } * 60 * 60;
		/// The line's inset matches a Home row's.
		constexpr auto line_inset = 14;

		[[nodiscard]] auto text(const std::string& aValue) -> QString
		{
			return QString::fromStdString(aValue);
		}

		[[nodiscard]] auto clock_time(const std::int64_t aAt) -> QString
		{
			const auto when = QDateTime::fromSecsSinceEpoch(aAt);
			const auto day  = QDateTime::currentDateTime().date() == when.date();
			return QLocale{ }.toString(when, day ? QLocale{ }.timeFormat(QLocale::ShortFormat) : QStringLiteral("d MMM ") + QLocale{ }.timeFormat(QLocale::ShortFormat));
		}

		[[nodiscard]] auto kind_word(const core::babysat_log_kind aKind) -> QString
		{
			switch (aKind) {
			case core::babysat_log_kind::raise:     return QStringLiteral("Raised");
			case core::babysat_log_kind::withdrawn: return QStringLiteral("Withdrawn");
			case core::babysat_log_kind::quiet:     return QStringLiteral("Quiet");
			case core::babysat_log_kind::lifecycle: break;
			}
			return QString{ };
		}
	} // namespace

	auto home_babysat_note(const core::babysat_log_entry& aEntry) -> QString
	{
		auto words = text(aEntry.Text);
		if (aEntry.Kind == core::babysat_log_kind::raise && aEntry.Reason == core::babysat_reason::failing && words.startsWith(QStringLiteral("Failing: "))) {
			return words.mid(9) + QStringLiteral(" failed");
		}
		for (const auto& lead : { QStringLiteral("Failing: "), QStringLiteral("Blocked: "), QStringLiteral("Returned: ") }) {
			if (words.startsWith(lead)) {
				words = words.mid(lead.size());
				if (!words.isEmpty()) {
					words[0] = words[0].toUpper();
				}
				break;
			}
		}
		return words;
	}

	auto home_babysat_age(const std::int64_t aAt, const std::optional<std::int64_t> aNow) -> QString
	{
		if (!aNow) {
			return clock_time(aAt);
		}
		const auto elapsed = std::max<std::int64_t>(*aNow - aAt, 0);
		if (elapsed < 60) {
			return QStringLiteral("now");
		}
		if (elapsed < 60 * 60) {
			return QStringLiteral("%1 min").arg(elapsed / 60);
		}
		if (elapsed < seconds_per_day) {
			return QStringLiteral("%1 h").arg(elapsed / (60 * 60));
		}
		return QStringLiteral("%1 d").arg(elapsed / seconds_per_day);
	}

	auto home_babysitting_summary(const core::babysitting_state& aState) -> QString
	{
		const auto babysat = core::babysat_count(aState);
		auto       raised  = 0;
		for (const auto& pullRequest : aState.PullRequests) {
			const auto* const unseen = core::babysat_unseen_entry(pullRequest);
			raised += unseen != nullptr && unseen->Kind == core::babysat_log_kind::raise ? 1 : 0;
		}
		auto words = QStringLiteral("%1 babysat").arg(babysat);
		if (raised > 0) {
			words += raised == 1 ? QStringLiteral("; 1 new raise") : QStringLiteral("; %1 new raises").arg(raised);
		}
		return words;
	}

	namespace {
		/// \brief A label's ink from the palette, never a style sheet: a tone is
		/// set on the label's own palette; `ink_role` follows the theme itself.
		void ink_colour(QLabel& aLabel, const QColor& aColour)
		{
			auto colours = aLabel.palette();
			colours.setColor(QPalette::WindowText, aColour);
			aLabel.setPalette(colours);
		}

		/// \brief A section button's height: its words and 6 pixels, the line
		/// the accepted Lines form keeps, where the chip's own would be taller.
		[[nodiscard]] auto compact_button_height(const QWidget& aButton) -> int
		{
			return aButton.fontMetrics().height() + 6;
		}
	} // namespace

	home_babysitting_section::home_babysitting_section(QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("homeBabysittingSection"));
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(0, 4, 0, 6);
		column->setSpacing(2);
		Status = new QLabel{ this };
		Status->setObjectName(QStringLiteral("homeBabysittingStatus"));
		Status->setWordWrap(true);
		Status->setTextFormat(Qt::PlainText);
		Status->setContentsMargins(line_inset, 2, line_inset, 4);
		Status->hide();
		// The section's own control: Pause or Resume every babysat read. It
		// stands on the panel's header line, which takes it as its child.
		// The owner, 2026-12-08: "a single button, can use fill color and
		// label to denote pause resume. Give it an actual button border." It
		// is raised with a border at rest, and filled with the accent paused.
		Pause = new quiet_tool_button{ this };
		Pause->setAutoRaise(false);
		// As tall as a line's words and a little more, so the header keeps
		// its height and the lines their rhythm.
		Pause->setMaximumHeight(compact_button_height(*Pause));
		Pause->setObjectName(QStringLiteral("homeBabysittingPause"));
		Pause->setFocusPolicy(Qt::StrongFocus);
		Pause->hide();
		connect(Pause, &QToolButton::clicked, this, [this] {
			if (PauseDispatch) {
				PauseDispatch(!Paused);
			}
		});
		column->addWidget(Status);
		LineMenu = new QMenu{ this };
		LineMenu->setObjectName(QStringLiteral("homeBabysatLineMenu"));
		// The owner, 2026-12-09: "From a babysit entry I must be able to jump
		// to that pull request's row in Home", and its menu "also gets Stop
		// Babysitting".
		// RFC-BPR-0144 ([[BPR-2567]]). The status first: what is wrong and
		// its one button.
		LineStatus = LineMenu->addAction(QStringLiteral("Babysitting Status"));
		LineStatus->setObjectName(QStringLiteral("homeBabysatLineStatus"));
		connect(LineStatus, &QAction::triggered, this, [this] {
			if (MenuRef && StatusDispatch) {
				StatusDispatch(*MenuRef);
			}
		});
		LineShow = LineMenu->addAction(QStringLiteral("Show in Home"));
		LineShow->setObjectName(QStringLiteral("homeBabysatLineShow"));
		// [[BPR-2662]]. The owner, 2026-12-17: "I should be able to go to the
		// GitHub pr page from a babysitted context menu on home." Worded as a
		// Home row's; the window's host admits the pull request and opens it.
		LinePage = LineMenu->addAction(QStringLiteral("Open on GitHub"));
		LinePage->setObjectName(QStringLiteral("homeBabysatLineOpenOnGithub"));
		LinePage->setStatusTip(QStringLiteral("Open the pull request's page on GitHub in your browser"));
		connect(LinePage, &QAction::triggered, this, [this] {
			if (MenuRef && PageDispatch) {
				PageDispatch(*MenuRef);
			}
		});
		LineMenu->addSeparator();
		LineOptions = LineMenu->addAction(QStringLiteral("Babysitting Options\u2026"));
		LineOptions->setObjectName(QStringLiteral("homeBabysatLineOptions"));
		LineLog = LineMenu->addAction(QStringLiteral("Babysitting Log"));
		LineLog->setObjectName(QStringLiteral("homeBabysatLineLog"));
		LineMenu->addSeparator();
		LineStop = LineMenu->addAction(QStringLiteral("Stop Babysitting"));
		LineStop->setObjectName(QStringLiteral("homeBabysatLineStop"));
		// The owner, 2026-12-17: "I should be able to remove something from
		// babysitting once it's merged." An ended line has nothing left to
		// stop; it is removed instead, in Stop's place.
		LineRemove = LineMenu->addAction(QStringLiteral("Remove from Babysitting"));
		LineRemove->setObjectName(QStringLiteral("homeBabysatLineRemove"));
		LineRemove->setStatusTip(QStringLiteral("Take this ended pull request off Babysitting now, with its log. Nothing changes on GitHub."));
		connect(LineRemove, &QAction::triggered, this, [this] {
			if (MenuRef && RemoveDispatch) {
				RemoveDispatch(*MenuRef);
			}
		});
		connect(LineShow, &QAction::triggered, this, [this] {
			if (MenuRef && ShowDispatch) {
				ShowDispatch(*MenuRef);
			}
		});
		connect(LineStop, &QAction::triggered, this, [this] {
			if (MenuRef && StopDispatch) {
				StopDispatch(*MenuRef);
			}
		});
		connect(LineOptions, &QAction::triggered, this, [this] {
			if (MenuRef && OptionsDispatch) {
				OptionsDispatch(*MenuRef);
			}
		});
		connect(LineLog, &QAction::triggered, this, [this] {
			if (MenuRef && LogDispatch) {
				LogDispatch(*MenuRef);
			}
		});
		Grid = new QGridLayout{ };
		Grid->setContentsMargins(line_inset, 0, line_inset - 6, 0);
		Grid->setHorizontalSpacing(10);
		Grid->setVerticalSpacing(1);
		// The title takes what is left; the note is elided before it.
		Grid->setColumnStretch(1, 3);
		Grid->setColumnStretch(3, 2);
		column->addLayout(Grid);
	}

	void home_babysitting_section::set_lines(std::vector<home_babysat_line> aLines)
	{
		if (Lines == aLines) {
			return;
		}
		Lines = std::move(aLines);
		rebuild();
	}

	void home_babysitting_section::set_status(const QString& aStatus)
	{
		Status->setText(aStatus);
		Status->setAccessibleName(aStatus);
		Status->setVisible(!aStatus.isEmpty());
	}

	void home_babysitting_section::set_paused(const bool aPaused, const bool aShown, const bool aEnabled)
	{
		Paused = aPaused;
		Pause->setText(aPaused ? QStringLiteral("Resume") : QStringLiteral("Pause"));
		const auto tip  = aPaused ? QStringLiteral("Read every babysat pull request again. Nothing changes on GitHub.")
								  : QStringLiteral("Stop every babysat read until I resume; each stays babysat. Nothing changes on GitHub.");
		const auto name = aPaused ? QStringLiteral("Resume Babysitting") : QStringLiteral("Pause Babysitting");
		Pause->setToolTip(name + QStringLiteral(": ") + tip);
		Pause->setAccessibleName(name);
		Pause->setAccessibleDescription(aPaused ? QStringLiteral("Babysitting is paused. ") + tip : tip);
		Pause->set_accented(aPaused);
		Pause->setVisible(aShown);
		Pause->setEnabled(aEnabled);
	}

	void home_babysitting_section::set_pause_dispatch(std::function<void(bool)> aDispatch)
	{
		PauseDispatch = std::move(aDispatch);
	}

	void home_babysitting_section::changeEvent(QEvent* const aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (aEvent->type() == QEvent::FontChange) {
			Pause->setMaximumHeight(compact_button_height(*Pause));
			for (const auto& widgets : Widgets) {
				widgets.Log->setMaximumHeight(compact_button_height(*widgets.Log));
				if (widgets.Act != nullptr) {
					widgets.Act->setMaximumHeight(compact_button_height(*widgets.Act));
				}
			}
		}
	}

	auto home_babysitting_section::pause_button() const noexcept -> quiet_tool_button*
	{
		return Pause;
	}

	void home_babysitting_section::set_open_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch)
	{
		OpenDispatch = std::move(aDispatch);
	}

	void home_babysitting_section::set_log_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch)
	{
		LogDispatch = std::move(aDispatch);
	}

	void home_babysitting_section::set_options_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch)
	{
		OptionsDispatch = std::move(aDispatch);
	}

	void home_babysitting_section::set_show_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch)
	{
		ShowDispatch = std::move(aDispatch);
	}

	void home_babysitting_section::set_stop_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch)
	{
		StopDispatch = std::move(aDispatch);
	}

	void home_babysitting_section::set_remove_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch)
	{
		RemoveDispatch = std::move(aDispatch);
	}

	void home_babysitting_section::set_page_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch)
	{
		PageDispatch = std::move(aDispatch);
	}

	void home_babysitting_section::set_status_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch)
	{
		StatusDispatch = std::move(aDispatch);
	}

	void home_babysitting_section::set_button_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch)
	{
		ButtonDispatch = std::move(aDispatch);
	}

	auto home_babysitting_section::action_button(const std::size_t aLine) const -> QToolButton*
	{
		return aLine < Widgets.size() ? Widgets[aLine].Act : nullptr;
	}

	auto home_babysitting_section::move_label(const std::size_t aLine) const -> QLabel*
	{
		return aLine < Widgets.size() ? Widgets[aLine].Move : nullptr;
	}

	auto home_babysitting_section::eventFilter(QObject* const aWatched, QEvent* const aEvent) -> bool
	{
		// Double-clicking a line shows its row in Home. The title is a link
		// that opens the pull request on one click and Log is a button, so
		// the double click belongs to the rest of the line.
		// RFC-BPR-0144: one click on the move word opens the status.
		if (aEvent->type() == QEvent::MouseButtonRelease && StatusDispatch) {
			for (std::size_t line = 0; line < Widgets.size() && line < Lines.size(); ++line) {
				if (aWatched == Widgets[line].Move && !Lines[line].Ended) {
					StatusDispatch(Lines[line].Ref);
					return true;
				}
			}
		}
		if (aEvent->type() == QEvent::MouseButtonDblClick) {
			for (std::size_t line = 0; line < Widgets.size() && line < Lines.size(); ++line) {
				const auto& widgets = Widgets[line];
				if ((aWatched == widgets.Dot || aWatched == widgets.Move || aWatched == widgets.Note || aWatched == widgets.When) && !Lines[line].Ended && ShowDispatch) {
					ShowDispatch(Lines[line].Ref);
					return true;
				}
			}
		}
		return QWidget::eventFilter(aWatched, aEvent);
	}

	auto home_babysitting_section::line_menu() const noexcept -> QMenu*
	{
		return LineMenu;
	}

	auto home_babysitting_section::show_line_menu(const std::size_t aLine, const QPoint& aGlobal) -> bool
	{
		if (aLine >= Lines.size()) {
			return false;
		}
		MenuRef = Lines[aLine].Ref;
		// An ended line's pull request has left Home and is no longer babysat.
		LineShow->setEnabled(!Lines[aLine].Ended && static_cast<bool>(ShowDispatch));
		LineOptions->setEnabled(!Lines[aLine].Ended && static_cast<bool>(OptionsDispatch));
		LineStop->setVisible(!Lines[aLine].Ended);
		LineStop->setEnabled(!Lines[aLine].Ended && static_cast<bool>(StopDispatch));
		LineRemove->setVisible(Lines[aLine].Ended);
		LineRemove->setEnabled(Lines[aLine].Ended && static_cast<bool>(RemoveDispatch));
		LineLog->setEnabled(static_cast<bool>(LogDispatch));
		// An ended line's pull request is still on GitHub.
		LinePage->setEnabled(static_cast<bool>(PageDispatch));
		LineStatus->setEnabled(!Lines[aLine].Ended && static_cast<bool>(StatusDispatch));
		LineMenu->popup(aGlobal);
		return true;
	}

	auto home_babysitting_section::lines() const noexcept -> const std::vector<home_babysat_line>&
	{
		return Lines;
	}

	auto home_babysitting_section::status_label() const noexcept -> QLabel*
	{
		return Status;
	}

	auto home_babysitting_section::open_label(const std::size_t aLine) const -> QLabel*
	{
		return aLine < Widgets.size() ? Widgets[aLine].Open : nullptr;
	}

	auto home_babysitting_section::log_button(const std::size_t aLine) const -> QToolButton*
	{
		return aLine < Widgets.size() ? Widgets[aLine].Log : nullptr;
	}

	auto home_babysitting_section::focus_chain() const -> std::vector<QWidget*>
	{
		auto chain = std::vector<QWidget*>{ };
		for (const auto& widgets : Widgets) {
			chain.push_back(widgets.Open);
			if (widgets.Act != nullptr) {
				chain.push_back(widgets.Act);
			}
			chain.push_back(widgets.Log);
		}
		return chain;
	}

	void home_babysitting_section::rebuild()
	{
		for (auto& widgets : Widgets) {
			for (QWidget* const widget : { static_cast<QWidget*>(widgets.Dot), static_cast<QWidget*>(widgets.Open), static_cast<QWidget*>(widgets.Move),
										   static_cast<QWidget*>(widgets.Note), static_cast<QWidget*>(widgets.When), static_cast<QWidget*>(widgets.Act), static_cast<QWidget*>(widgets.Log) }) {
				if (widget == nullptr) {
					continue;
				}
				Grid->removeWidget(widget);
				// Hidden at once: a line drawn before the deferred delete would
				// lie under its replacement ("alice approved" over its old word).
				widget->hide();
				widget->deleteLater();
			}
		}
		Widgets.clear();
		const auto muted = palette().color(QPalette::PlaceholderText);
		auto       row   = 0;
		for (const auto& line : Lines) {
			auto widgets = line_widgets{ };
			// The dot: something I have not seen, in the move's colour for a raise.
			widgets.Dot = new QLabel{ this };
			widgets.Dot->setObjectName(QStringLiteral("homeBabysatDot"));
			widgets.Dot->setText(line.Unseen ? QStringLiteral("●") : QString{ });
			// Room for the whole mark in the font that draws it.
			widgets.Dot->setFixedWidth(std::max(10, widgets.Dot->fontMetrics().horizontalAdvance(QStringLiteral("●")) + 1));
			if (line.Raised && line.Tone.isValid()) {
				ink_colour(*widgets.Dot, line.Tone);
			} else {
				widgets.Dot->setForegroundRole(QPalette::Highlight);
			}
			widgets.Dot->setAccessibleName(line.Unseen ? QStringLiteral("New") : QString{ });

			const auto title = line.Title.isEmpty() ? line.Repository : line.Title;
			widgets.Open     = new QLabel{ this };
			widgets.Open->setObjectName(QStringLiteral("homeBabysatOpen"));
			widgets.Open->setTextFormat(Qt::RichText);
			widgets.Open->setText(QStringLiteral("<a href=\"open\" style=\"text-decoration:none; color:palette(text);\"><span style=\"color:%1\">%2</span>&nbsp; %3</a>")
									  .arg(muted.name(), line.Number.toHtmlEscaped(), title.toHtmlEscaped()));
			widgets.Open->setToolTip(QStringLiteral("%1%2 in %3. Open it.").arg(line.Number, line.Title.isEmpty() ? QString{ } : QStringLiteral(" ") + line.Title, line.Repository));
			widgets.Open->setAccessibleName(QStringLiteral("%1 %2, %3").arg(line.Number, title, line.Move));
			widgets.Open->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
			widgets.Open->setFocusPolicy(Qt::StrongFocus);
			widgets.Open->setMinimumWidth(120);
			const auto ref = line.Ref;
			connect(widgets.Open, &QLabel::linkActivated, this, [this, ref](const QString&) {
				if (OpenDispatch) {
					OpenDispatch(ref);
				}
			});

			widgets.Move = new QLabel{ line.Move, this };
			widgets.Move->setObjectName(QStringLiteral("homeBabysatMove"));
			if (!line.Ended) {
				widgets.Move->setToolTip(QStringLiteral("Show the status of %1: what is wrong and its one button.").arg(line.Number));
				widgets.Move->setCursor(Qt::PointingHandCursor);
			}
			auto bold = widgets.Move->font();
			bold.setWeight(QFont::DemiBold);
			widgets.Move->setFont(bold);
			if (line.Tone.isValid() && !line.Ended) {
				ink_colour(*widgets.Move, line.Tone);
			} else {
				widgets.Move->setForegroundRole(QPalette::PlaceholderText);
			}

			widgets.Note = new QLabel{ this };
			widgets.Note->setObjectName(QStringLiteral("homeBabysatNote"));
			widgets.Note->setTextFormat(Qt::PlainText);
			widgets.Note->setText(line.Latest);
			widgets.Note->setToolTip(line.Latest);
			widgets.Note->setMinimumWidth(60);
			widgets.Note->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
			if (line.Unseen) {
				auto unseen = widgets.Note->font();
				unseen.setWeight(QFont::Medium);
				widgets.Note->setFont(unseen);
			} else {
				widgets.Note->setForegroundRole(QPalette::PlaceholderText);
			}

			widgets.When = new QLabel{ line.When, this };
			widgets.When->setObjectName(QStringLiteral("homeBabysatWhen"));
			widgets.When->setForegroundRole(QPalette::PlaceholderText);
			widgets.When->setAlignment(Qt::AlignRight | Qt::AlignVCenter);

			// RFC-BPR-0144 ([[BPR-2567]]): a raised line shows the status's one
			// button, always, not on hover.
			if (!line.Button.isEmpty() && !line.Ended) {
				auto* const act = new quiet_tool_button{ this };
				act->set_surface(QPalette::Base);
				act->setAutoRaise(false);
				act->set_accented(true);
				widgets.Act = act;
				widgets.Act->setObjectName(QStringLiteral("homeBabysatButton"));
				widgets.Act->setText(line.Button);
				widgets.Act->setMaximumHeight(compact_button_height(*widgets.Act));
				widgets.Act->setToolTip(line.ButtonTip);
				widgets.Act->setAccessibleName(QStringLiteral("%1 %2").arg(line.Button, line.Number));
				widgets.Act->setAccessibleDescription(line.ButtonTip);
				widgets.Act->setFocusPolicy(Qt::StrongFocus);
				widgets.Act->setEnabled(!line.Pressing && static_cast<bool>(ButtonDispatch));
				connect(widgets.Act, &QToolButton::clicked, this, [this, ref] {
					if (ButtonDispatch) {
						ButtonDispatch(ref);
					}
				});
			}

			auto* const log = new quiet_tool_button{ this };
			// The section's lines sit on the panel's card.
			log->set_surface(QPalette::Base);
			widgets.Log = log;
			widgets.Log->setObjectName(QStringLiteral("homeBabysatLog"));
			widgets.Log->setText(QStringLiteral("Log"));
			widgets.Log->setAutoRaise(true);
			widgets.Log->setMaximumHeight(compact_button_height(*widgets.Log));
			widgets.Log->setToolTip(QStringLiteral("Show what babysitting saw, kept quiet and raised for %1").arg(line.Number));
			widgets.Log->setAccessibleName(QStringLiteral("Activity log of %1").arg(line.Number));
			widgets.Log->setFocusPolicy(Qt::StrongFocus);
			connect(widgets.Log, &QToolButton::clicked, this, [this, ref] {
				if (LogDispatch) {
					LogDispatch(ref);
				}
			});

			// The line's menu, from anywhere on the line.
			const auto lineIndex = Widgets.size();
			for (QWidget* const widget : { static_cast<QWidget*>(widgets.Dot), static_cast<QWidget*>(widgets.Open), static_cast<QWidget*>(widgets.Move),
										   static_cast<QWidget*>(widgets.Note), static_cast<QWidget*>(widgets.When), static_cast<QWidget*>(widgets.Log) }) {
				widget->setContextMenuPolicy(Qt::CustomContextMenu);
				connect(widget, &QWidget::customContextMenuRequested, this, [this, widget, lineIndex](const QPoint& aAt) {
					static_cast<void>(show_line_menu(lineIndex, widget->mapToGlobal(aAt)));
				});
			}

			for (QWidget* const widget : { static_cast<QWidget*>(widgets.Dot), static_cast<QWidget*>(widgets.Move), static_cast<QWidget*>(widgets.Note), static_cast<QWidget*>(widgets.When) }) {
				widget->installEventFilter(this);
			}
			if (!line.Ended) {
				widgets.Note->setToolTip(line.Latest + QStringLiteral("\nDouble-click to show it in Home."));
			}

			Grid->addWidget(widgets.Dot, row, 0);
			Grid->addWidget(widgets.Open, row, 1);
			Grid->addWidget(widgets.Move, row, 2);
			Grid->addWidget(widgets.Note, row, 3);
			Grid->addWidget(widgets.When, row, 4);
			if (widgets.Act != nullptr) {
				Grid->addWidget(widgets.Act, row, 5);
			}
			Grid->addWidget(widgets.Log, row, 6);
			Widgets.push_back(widgets);
			++row;
		}
		updateGeometry();
	}

	babysitting_log_dialog::babysitting_log_dialog(QWidget* const aParent)
		: QDialog{ aParent }
	{
		setObjectName(QStringLiteral("babysittingLogDialog"));
		setWindowTitle(QStringLiteral("Babysitting Log"));
		auto* const column = new QVBoxLayout{ this };
		Heading            = new QLabel{ this };
		Heading->setObjectName(QStringLiteral("babysittingLogHeading"));
		Heading->setWordWrap(true);
		Heading->setTextFormat(Qt::PlainText);
		column->addWidget(Heading);
		Entries = new QTableWidget{ 0, 2, this };
		Entries->setObjectName(QStringLiteral("babysittingLogEntries"));
		Entries->setHorizontalHeaderLabels({ QStringLiteral("Time"), QStringLiteral("Message") });
		Entries->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
		Entries->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
		Entries->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
		Entries->verticalHeader()->hide();
		Entries->setSelectionMode(QAbstractItemView::NoSelection);
		Entries->setEditTriggers(QAbstractItemView::NoEditTriggers);
		Entries->setShowGrid(false);
		Entries->setWordWrap(true);
		Entries->setAccessibleName(QStringLiteral("Activity log, newest first"));
		// A wrapped message's height follows its column's width, which is only
		// known once the dialog is laid out.
		connect(Entries->horizontalHeader(), &QHeaderView::sectionResized, Entries, [this] { Entries->resizeRowsToContents(); });
		column->addWidget(Entries, 1);
		// RFC-BPR-0141 AC10. Each preparation run: what it asked, on which agent,
		// how long it took, what it reported it cost and how it ended.
		RunsHeading = new QLabel{ QStringLiteral("Agent preparation runs"), this };
		RunsHeading->setObjectName(QStringLiteral("babysittingRunsHeading"));
		auto strong = RunsHeading->font();
		strong.setWeight(QFont::DemiBold);
		RunsHeading->setFont(strong);
		column->addWidget(RunsHeading);
		Runs = new QTableWidget{ 0, 6, this };
		Runs->setObjectName(QStringLiteral("babysittingRuns"));
		Runs->setHorizontalHeaderLabels({ QStringLiteral("Started"), QStringLiteral("Question"), QStringLiteral("Agent"), QStringLiteral("Took"), QStringLiteral("Cost"), QStringLiteral("Result") });
		for (auto section = 0; section < 6; ++section) {
			Runs->horizontalHeader()->setSectionResizeMode(section, section == 1 ? QHeaderView::Stretch : QHeaderView::ResizeToContents);
		}
		Runs->horizontalHeader()->setDefaultAlignment(Qt::AlignLeft | Qt::AlignVCenter);
		Runs->verticalHeader()->hide();
		Runs->setSelectionMode(QAbstractItemView::NoSelection);
		Runs->setEditTriggers(QAbstractItemView::NoEditTriggers);
		Runs->setShowGrid(false);
		Runs->setAccessibleName(QStringLiteral("Agent preparation runs, newest first"));
		column->addWidget(Runs);
		RunsHeading->hide();
		Runs->hide();
		auto* const buttons = new QDialogButtonBox{ QDialogButtonBox::Close, this };
		connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
		column->addWidget(buttons);
		// The table opens without the keyboard, so no cell wears a focus frame
		// no pointer put there; Tab still reaches it.
		buttons->button(QDialogButtonBox::Close)->setFocus();
		resize(520, 460);
	}

	void babysitting_log_dialog::present(const core::babysat_pull_request& aPullRequest, const QString& aHeading, const std::optional<std::int64_t> aLastLooked,
										 const std::vector<core::babysat_preparation_run>& aRuns, const core::babysat_preparation_budget& aBudget)
	{
		Ref = aPullRequest.Ref;
		Heading->setText(aHeading);
		Entries->clearSpans();
		Entries->setRowCount(0);
		const auto muted  = palette().color(QPalette::PlaceholderText);
		auto       marked = false;
		const auto cell   = [this](const int aRow, const int aColumn, const QString& aText, const QString& aKind) {
			auto* const item = new QTableWidgetItem{ aText };
			item->setData(Qt::UserRole, aKind);
			item->setFlags(Qt::ItemIsEnabled);
			item->setTextAlignment(Qt::AlignLeft | Qt::AlignTop);
			Entries->setItem(aRow, aColumn, item);
			return item;
		};
		for (auto entry = aPullRequest.Log.rbegin(); entry != aPullRequest.Log.rend(); ++entry) {
			if (!marked && aLastLooked && entry->At <= *aLastLooked && entry != aPullRequest.Log.rbegin()) {
				// The line where I last looked, across both columns: everything
				// above it is new to me.
				const auto row = Entries->rowCount();
				Entries->insertRow(row);
				auto* const line = cell(row, 0, QStringLiteral("Last looked %1").arg(clock_time(*aLastLooked)), QStringLiteral("last-look"));
				line->setForeground(palette().color(QPalette::Highlight));
				line->setTextAlignment(Qt::AlignCenter);
				Entries->setSpan(row, 0, 1, 2);
				marked = true;
			}
			if (aLastLooked && entry->At <= *aLastLooked) {
				marked = true;
			}
			const auto kind = kind_word(entry->Kind);
			const auto role = kind.isEmpty() ? QStringLiteral("lifecycle") : kind.toLower();
			const auto row  = Entries->rowCount();
			Entries->insertRow(row);
			auto* const when  = cell(row, 0, clock_time(entry->At), role);
			auto        words = (kind.isEmpty() ? QString{ } : kind + QStringLiteral(": ")) + text(entry->Text);
			if (entry->Kind == core::babysat_log_kind::raise) {
				// AC10: the raise's entry names the answers prepared for it.
				auto named = QStringList{ };
				for (const auto& run : aRuns) {
					if (run.Cause == entry->At && run.Outcome == core::babysat_preparation_outcome::answered) {
						const auto kindWords = core::label(run.Kind);
						named.push_back(QString::fromUtf8(kindWords.data(), static_cast<qsizetype>(kindWords.size())));
					}
				}
				if (!named.isEmpty()) {
					words += QStringLiteral("\nPrepared: ") + named.join(QStringLiteral(", "));
				}
			}
			auto* const message = cell(row, 1, words, role);
			if (entry->Kind == core::babysat_log_kind::raise) {
				auto font = message->font();
				font.setWeight(QFont::DemiBold);
				message->setFont(font);
				when->setFont(font);
			} else if (entry->Kind != core::babysat_log_kind::lifecycle) {
				message->setForeground(muted);
				when->setForeground(muted);
			}
		}
		Entries->resizeRowsToContents();
		Runs->setRowCount(0);
		for (auto run = aRuns.rbegin(); run != aRuns.rend(); ++run) {
			const auto row = Runs->rowCount();
			Runs->insertRow(row);
			const auto put = [this, row](const int aColumn, const QString& aText) {
				auto* const item = new QTableWidgetItem{ aText };
				item->setFlags(Qt::ItemIsEnabled);
				Runs->setItem(row, aColumn, item);
			};
			const auto kindWords = core::label(run->Kind);
			auto       question  = QString::fromUtf8(kindWords.data(), static_cast<qsizetype>(kindWords.size()));
			if (!run->Subject.empty()) {
				question += QStringLiteral(" (%1)").arg(text(run->Subject));
			}
			put(0, clock_time(run->StartedAt));
			put(1, question + QStringLiteral(" about ") + text(core::babysat_short_commit(run->Head)));
			put(2, text(run->Agent));
			const auto took = run->EndedAt ? *run->EndedAt - run->StartedAt : std::int64_t{ -1 };
			put(3, took < 0 ? QStringLiteral("\u2014") : took < 60 ? QStringLiteral("%1 s").arg(took)
																   : QStringLiteral("%1 min %2 s").arg(took / 60).arg(took % 60));
			// A cost the agent did not report is not known, never zero.
			put(4, run->Cost ? text(core::agent_cost_words(*run->Cost)) : QStringLiteral("Not reported"));
			auto result = text(core::babysat_preparation_outcome_words(run->Outcome, aBudget));
			if (run->Discarded) {
				result += QStringLiteral(", discarded");
			}
			put(5, result);
		}
		RunsHeading->setVisible(!aRuns.empty());
		Runs->setVisible(!aRuns.empty());
		if (!aRuns.empty()) {
			// Six columns of runs need more room than the log alone.
			resize(std::max(width(), 760), std::max(height(), 600));
		}
		show();
		// Shown, the message column has its width; a row measured before
		// that is as tall as its text wrapped in a narrower one.
		QTimer::singleShot(0, Entries, [this] { Entries->resizeRowsToContents(); });
		raise();
		activateWindow();
	}

	auto babysitting_log_dialog::ref() const noexcept -> const std::optional<core::pull_request_ref>&
	{
		return Ref;
	}

	auto babysitting_log_dialog::entries() const noexcept -> QTableWidget*
	{
		return Entries;
	}

	auto babysitting_log_dialog::runs() const noexcept -> QTableWidget*
	{
		return Runs;
	}

	auto babysitting_log_dialog::heading() const noexcept -> QLabel*
	{
		return Heading;
	}

	babysitting_options_form::babysitting_options_form(QWidget* const aParent, const bool aPrepareHere)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("babysittingOptionsForm"));
		// Design round A ([[BPR-2557]], owner 2026-12-09): the waiting time
		// stands on the line of the choice it belongs to. The owner, at the
		// look: "having "answered after" be part of the text then positioning
		// the picker", so "after" is the checkbox's own word and the picker
		// follows it.
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(0, 0, 0, 0);
		column->setSpacing(6);
		RaiseReady = new QCheckBox{ QStringLiteral("Tell me when it is ready to merge"), this };
		RaiseReady->setObjectName(QStringLiteral("babysittingRaiseReady"));
		RaiseReady->setToolTip(QStringLiteral("Approved, required checks passed and mergeable. Never told while auto-merge is on."));
		RaiseStillWaiting = new QCheckBox{ QStringLiteral("Tell me when reviewers have not answered after"), this };
		RaiseStillWaiting->setObjectName(QStringLiteral("babysittingRaiseStillWaiting"));
		WaitDays = new QSpinBox{ this };
		WaitDays->setObjectName(QStringLiteral("babysittingWaitDays"));
		WaitDays->setRange(1, 30);
		WaitDays->setAccessibleName(QStringLiteral("Waiting time"));
		// RFC-BPR-0140 ([[BPR-2559]]), the owner at the AC09 look: "why are
		// those checkmarks misaligned". The macOS style lays a check box out
		// by a rect inset from its widget, and that inset differs between a
		// column and a row beside a spin box, so the boxes stood a few
		// pixels apart. Laid out by their own rects, every box starts at its
		// layout's edge.
		RaiseReady->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		RaiseStillWaiting->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		column->addWidget(RaiseReady);
		auto* const waiting = new QHBoxLayout{ };
		waiting->setSpacing(6);
		waiting->addWidget(RaiseStillWaiting);
		waiting->addWidget(WaitDays);
		waiting->addStretch(1);
		column->addLayout(waiting);
		// RFC-BPR-0141 ([[BPR-2561]]). D07: turning Babysit on is the press, so
		// preparation is on unless turned off here.
		Prepare = new QCheckBox{ QStringLiteral("Let an agent prepare answers"), this };
		Prepare->setObjectName(QStringLiteral("babysittingPrepare"));
		Prepare->setAccessibleName(QStringLiteral("Agent preparation"));
		Prepare->setToolTip(QStringLiteral("Agent preparation: while it babysits, the agent you set up may prepare the answer you will want. It reads only."));
		Prepare->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		if (aPrepareHere) {
			column->addWidget(Prepare);
		} else {
			Prepare->hide();
		}
		// "1 day", never "1 days".
		const auto unit = [this] { WaitDays->setSuffix(WaitDays->value() == 1 ? QStringLiteral(" day") : QStringLiteral(" days")); };
		connect(WaitDays, &QSpinBox::valueChanged, this, unit);
		unit();
		const auto changed = [this] {
			WaitDays->setEnabled(RaiseStillWaiting->isChecked());
			if (!Setting && Observer) {
				Observer();
			}
		};
		connect(RaiseReady, &QCheckBox::toggled, this, changed);
		connect(RaiseStillWaiting, &QCheckBox::toggled, this, changed);
		connect(WaitDays, &QSpinBox::valueChanged, this, changed);
		connect(Prepare, &QCheckBox::toggled, this, changed);
		set_options({ });
	}

	babysitting_settings_card::babysitting_settings_card(QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("babysittingSettingsGroup"));
		auto* const outer = new QVBoxLayout{ this };
		outer->setContentsMargins(0, 0, 0, 0);
		auto card = detail::make_settings_card(this, QStringLiteral("Babysitting"), QStringLiteral("babysittingSettingsCard"));
		card.Title->setObjectName(QStringLiteral("babysittingSettingsHeading"));
		card.Body->setContentsMargins(detail::settings_card_inset, detail::settings_row_inset, detail::settings_card_inset, detail::settings_row_inset);
		card.Body->setSpacing(6);
		auto* const body = card.Body->parentWidget();
		auto* const lead = new QLabel{ QStringLiteral("For pull requests I start babysitting. A failed required check, a conflict, a review that asks for changes and a pull request that cannot be read are always told."), body };
		lead->setObjectName(QStringLiteral("babysittingSettingsLead"));
		lead->setWordWrap(true);
		lead->setTextFormat(Qt::PlainText);
		card.Body->addWidget(lead);
		Form = new babysitting_options_form{ body };
		Form->setObjectName(QStringLiteral("babysittingDefaultsForm"));
		card.Body->addWidget(Form);
		// Off by default.
		Reviewed = new QCheckBox{ QStringLiteral("Babysit every pull request I review"), body };
		Reviewed->setObjectName(QStringLiteral("babysitReviewedCheckBox"));
		Reviewed->setToolTip(QStringLiteral("From the moment you submit a review. When its head moves, a change that holds nothing new to you is marked seen for you. Nothing changes on GitHub."));
		// On the form's edge, as its two boxes are.
		Reviewed->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		card.Body->addWidget(Reviewed);
		// RFC-BPR-0141 ([[BPR-2561]]). The preparation budget's numbers are
		// settings (P15).
		auto* const budgetLead = new QLabel{ QStringLiteral("Agent preparation stops for the day when it reaches any of these."), body };
		budgetLead->setObjectName(QStringLiteral("babysittingBudgetLead"));
		budgetLead->setWordWrap(true);
		budgetLead->setTextFormat(Qt::PlainText);
		card.Body->addSpacing(6);
		card.Body->addWidget(budgetLead);
		Budget = new babysitting_budget_form{ body };
		card.Body->addWidget(Budget);
		outer->addWidget(card.Frame);
	}

	auto babysitting_settings_card::form() const noexcept -> babysitting_options_form*
	{
		return Form;
	}

	auto babysitting_settings_card::babysit_reviewed() const noexcept -> QCheckBox*
	{
		return Reviewed;
	}

	auto babysitting_settings_card::budget() const noexcept -> babysitting_budget_form*
	{
		return Budget;
	}

	void babysitting_options_form::set_options(const core::babysat_options& aOptions)
	{
		Setting = true;
		RaiseReady->setChecked(aOptions.RaiseReady);
		RaiseStillWaiting->setChecked(aOptions.RaiseStillWaiting);
		WaitDays->setValue(static_cast<int>(std::clamp<std::int64_t>((aOptions.WaitSeconds + seconds_per_day - 1) / seconds_per_day, 1, 30)));
		WaitDays->setEnabled(aOptions.RaiseStillWaiting);
		Prepare->setChecked(aOptions.Prepare);
		Setting = false;
	}

	auto babysitting_options_form::options() const -> core::babysat_options
	{
		return { .RaiseReady        = RaiseReady->isChecked(),
				 .RaiseStillWaiting = RaiseStillWaiting->isChecked(),
				 .WaitSeconds       = static_cast<std::int64_t>(WaitDays->value()) * seconds_per_day,
				 .Prepare           = Prepare->isChecked() };
	}

	void babysitting_options_form::set_change_observer(std::function<void()> aObserver)
	{
		Observer = std::move(aObserver);
	}

	auto babysitting_options_form::raise_ready() const noexcept -> QCheckBox*
	{
		return RaiseReady;
	}

	auto babysitting_options_form::raise_still_waiting() const noexcept -> QCheckBox*
	{
		return RaiseStillWaiting;
	}

	auto babysitting_options_form::wait_days() const noexcept -> QSpinBox*
	{
		return WaitDays;
	}

	auto babysitting_options_form::prepare() const noexcept -> QCheckBox*
	{
		return Prepare;
	}

	namespace {
		/// The sheet's content width; its height follows the layout, so a
		/// grant that appears never squeezes or scrolls anything.
		constexpr auto options_content_width = 440;
		/// A grant's words stand in from the control that gives them, past
		/// the checkbox's own mark.
		constexpr auto grant_indent = 22;
		constexpr auto grant_edge   = 3;

		/// A grant: what turning an act on allows, in the core's words. It is
		/// what the owner consents to, so it is drawn in the text's own ink
		/// with the Highlight at its leading edge (the edge Home's Active
		/// review card wears), never as a muted caption.
		class grant_label final : public QLabel
		{
		public:
			explicit grant_label(QWidget* aParent)
				: QLabel{ aParent }
			{
				setWordWrap(true);
				setTextFormat(Qt::PlainText);
				setForegroundRole(QPalette::WindowText);
				setContentsMargins(grant_edge + 9, 1, 0, 1);
			}

		protected:
			void paintEvent(QPaintEvent* aEvent) override
			{
				QLabel::paintEvent(aEvent);
				auto       painter = QPainter{ this };
				const auto edge    = layoutDirection() == Qt::RightToLeft ? QRect{ width() - grant_edge, 0, grant_edge, height() } : QRect{ 0, 0, grant_edge, height() };
				painter.fillRect(edge, palette().color(QPalette::Highlight));
			}
		};

		[[nodiscard]] auto indented(QWidget& aChild) -> QHBoxLayout*
		{
			auto* const row = new QHBoxLayout{ };
			row->setContentsMargins(grant_indent, 0, 0, 0);
			row->addWidget(&aChild);
			return row;
		}
	} // namespace

	/// Design round, candidate A "Form" ([[BPR-2557]]; owner 2026-12-09): one
	/// column, a rule between being told and the acts, the acts under "Allow
	/// on GitHub without asking", each grant under the control that gives it.
	babysitting_options_dialog::babysitting_options_dialog(QWidget* const aParent)
		: QDialog{ aParent }
	{
		setObjectName(QStringLiteral("babysittingOptionsDialog"));
		setWindowTitle(QStringLiteral("Babysitting Options"));
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(20, 18, 20, 16);
		column->setSpacing(10);
		column->setSizeConstraint(QLayout::SetFixedSize);
		auto* const content = new QWidget{ this };
		content->setFixedWidth(options_content_width);
		auto* const stack = new QVBoxLayout{ content };
		stack->setContentsMargins(0, 0, 0, 0);
		stack->setSpacing(8);
		column->addWidget(content);

		// "Babysitting #4037 Resize …": the sheet says what it is even where
		// it has no title bar. One line; the whole title in its tooltip.
		auto strong = font();
		strong.setWeight(QFont::DemiBold);
		auto* const headingRow = new QHBoxLayout{ };
		headingRow->setSpacing(8);
		auto* const lead = new QLabel{ QStringLiteral("Babysitting"), content };
		lead->setFont(strong);
		auto* const number = new QLabel{ content };
		number->setObjectName(QStringLiteral("babysittingOptionsNumber"));
		number->setForegroundRole(QPalette::PlaceholderText);
		Heading = new QLabel{ content };
		Heading->setObjectName(QStringLiteral("babysittingOptionsHeading"));
		Heading->setTextFormat(Qt::PlainText);
		Heading->setWordWrap(false);
		Heading->setFont(strong);
		headingRow->addWidget(lead);
		headingRow->addWidget(number);
		headingRow->addWidget(Heading, 1);
		stack->addLayout(headingRow);
		stack->addSpacing(4);

		Form = new babysitting_options_form{ content, false };
		stack->addWidget(Form);
		// The owner, rejecting "… are always told" on 2026-12-09: "Maybe
		// something like: Always tell me when there's a failed required check,
		// a conflict, a change requested, or a pull request that cannot be
		// read."
		auto* const always = new QLabel{ QStringLiteral("Always tell me when there's a failed required check, a conflict, a change requested, or a pull request that cannot be read."), content };
		always->setObjectName(QStringLiteral("babysittingAlwaysTold"));
		always->setWordWrap(true);
		always->setTextFormat(Qt::PlainText);
		always->setForegroundRole(QPalette::PlaceholderText);
		stack->addLayout(indented(*always));

		stack->addSpacing(4);
		auto* const rule = new QFrame{ content };
		rule->setFrameShape(QFrame::HLine);
		rule->setFrameShadow(QFrame::Sunken);
		stack->addWidget(rule);
		stack->addSpacing(4);

		// RFC-BPR-0139 ([[BPR-2555]], [[BPR-2556]]). The two acts, off until
		// turned on here; each says what turning it on allows.
		auto* const acts = new QWidget{ content };
		acts->setObjectName(QStringLiteral("babysittingActs"));
		const auto actsTitle = QStringLiteral("Allow on GitHub without asking");
		acts->setAccessibleName(actsTitle);
		auto* const actsColumn = new QVBoxLayout{ acts };
		actsColumn->setContentsMargins(0, 0, 0, 0);
		actsColumn->setSpacing(6);
		auto* const actsHeading = new QLabel{ actsTitle, acts };
		actsHeading->setObjectName(QStringLiteral("babysittingActsHeading"));
		actsHeading->setFont(strong);
		actsColumn->addWidget(actsHeading);

		Rerun = new QComboBox{ acts };
		Rerun->setObjectName(QStringLiteral("babysittingRerun"));
		Rerun->setAccessibleName(QStringLiteral("Rerun checks"));
		Rerun->setSizeAdjustPolicy(QComboBox::AdjustToContents);
		for (const auto value : { core::babysat_rerun::never, core::babysat_rerun::did_not_finish, core::babysat_rerun::any_failed }) {
			const auto words = core::label(value);
			Rerun->addItem(QString::fromUtf8(words.data(), static_cast<qsizetype>(words.size())), static_cast<int>(value));
		}
		auto* const rerunLabel = new QLabel{ QStringLiteral("Rerun checks"), acts };
		rerunLabel->setBuddy(Rerun);
		auto* const rerunRow = new QHBoxLayout{ };
		rerunRow->setSpacing(8);
		rerunRow->addWidget(rerunLabel);
		rerunRow->addWidget(Rerun);
		rerunRow->addStretch(1);
		actsColumn->addLayout(rerunRow);
		RerunGrant = new grant_label{ acts };
		RerunGrant->setObjectName(QStringLiteral("babysittingRerunGrant"));
		actsColumn->addLayout(indented(*RerunGrant));
		actsColumn->addSpacing(2);

		MergeBase = new QCheckBox{ QStringLiteral("Merge the base in"), acts };
		MergeBase->setObjectName(QStringLiteral("babysittingMergeBase"));
		// The last row of its own widget while its grant is hidden: laid out by
		// the macOS style's smaller rect, its box and descenders were cut.
		MergeBase->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		actsColumn->addWidget(MergeBase);
		MergeGrant = new grant_label{ acts };
		MergeGrant->setObjectName(QStringLiteral("babysittingMergeGrant"));
		actsColumn->addLayout(indented(*MergeGrant));
		stack->addWidget(acts);

		// RFC-BPR-0141 ([[BPR-2561]]). Agent preparation, with what it starts in
		// the core's words, drawn as a grant is: it is what turning Babysit on
		// consented to (D07).
		stack->addSpacing(4);
		auto* const prepareRule = new QFrame{ content };
		prepareRule->setFrameShape(QFrame::HLine);
		prepareRule->setFrameShadow(QFrame::Sunken);
		stack->addWidget(prepareRule);
		stack->addSpacing(4);
		Form->prepare()->setParent(content);
		Form->prepare()->show();
		stack->addWidget(Form->prepare());
		Preparation = new grant_label{ content };
		Preparation->setObjectName(QStringLiteral("babysittingPreparation"));
		stack->addLayout(indented(*Preparation));
		connect(Form->prepare(), &QCheckBox::toggled, this, [this] { show_grants(); });

		connect(Rerun, &QComboBox::currentIndexChanged, this, [this] { show_grants(); });
		connect(MergeBase, &QCheckBox::toggled, this, [this] { show_grants(); });
		auto* const buttons = new QDialogButtonBox{ QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this };
		buttons->button(QDialogButtonBox::Ok)->setObjectName(QStringLiteral("babysittingOptionsOk"));
		buttons->button(QDialogButtonBox::Ok)->setDefault(true);
		connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
		connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
		column->addSpacing(6);
		column->addWidget(buttons);
		// Ready, Still waiting, Waiting time, Rerun checks, Merge the base in,
		// then the buttons.
		setTabOrder(Form->raise_ready(), Form->raise_still_waiting());
		setTabOrder(Form->raise_still_waiting(), Form->wait_days());
		setTabOrder(Form->wait_days(), Rerun);
		setTabOrder(Rerun, MergeBase);
		setTabOrder(MergeBase, Form->prepare());
	}

	void babysitting_options_dialog::present(const core::pull_request_ref& aRef, const QString& aHeading, const core::babysat_options& aOptions, const QString& aBase, const QString& aPreparation)
	{
		Ref  = aRef;
		Base = aBase;
		Preparation->setText(aPreparation);
		// `aHeading` is "#4037 Resize …": the number in the muted ink, the
		// title elided to the one line that is left.
		const auto  space    = aHeading.indexOf(QLatin1Char{ ' ' });
		const auto  numbered = aHeading.startsWith(QLatin1Char{ '#' }) && space > 0;
		auto* const number   = findChild<QLabel*>(QStringLiteral("babysittingOptionsNumber"));
		number->setText(numbered ? aHeading.left(space) : QString{ });
		number->setVisible(numbered);
		const auto title = numbered ? aHeading.mid(space + 1) : aHeading;
		const auto room  = options_content_width - QFontMetrics{ font() }.horizontalAdvance(QStringLiteral("Babysitting  ") + number->text()) - 40;
		Heading->setText(QFontMetrics{ Heading->font() }.elidedText(title, Qt::ElideRight, std::max(room, 40)));
		Heading->setToolTip(aHeading);
		Heading->setAccessibleName(QStringLiteral("Babysitting ") + aHeading);
		Form->set_options(aOptions);
		Rerun->setCurrentIndex(std::max(0, Rerun->findData(static_cast<int>(aOptions.Rerun))));
		MergeBase->setChecked(aOptions.MergeBase);
		show_grants();
		// A window of its own, so its title shows; QDialog::open() makes a
		// sheet on macOS, which has none.
		setWindowModality(Qt::ApplicationModal);
		show();
		raise();
		activateWindow();
		Form->raise_ready()->setFocus(Qt::OtherFocusReason);
	}

	void babysitting_options_dialog::show_grants()
	{
		const auto rerun = static_cast<core::babysat_rerun>(Rerun->currentData().toInt());
		RerunGrant->setText(QString::fromStdString(core::babysat_grant_words(rerun)));
		RerunGrant->setVisible(rerun != core::babysat_rerun::never);
		MergeGrant->setText(QString::fromStdString(core::babysat_merge_grant_words(Base.isEmpty() ? std::string{ "the base" } : Base.toStdString())));
		MergeGrant->setVisible(MergeBase->isChecked());
		// A screen reader hears what was just allowed without leaving the
		// control.
		Rerun->setAccessibleDescription(RerunGrant->isVisibleTo(this) ? RerunGrant->text() : QString{ });
		MergeBase->setAccessibleDescription(MergeGrant->isVisibleTo(this) ? MergeGrant->text() : QString{ });
		// With no agent set up the words say why nothing runs, whatever the box says.
		const auto unset = Preparation->text().startsWith(QStringLiteral("No agent"));
		Preparation->setVisible(!Preparation->text().isEmpty() && (unset || Form->prepare()->isChecked()));
		Form->prepare()->setAccessibleDescription(Preparation->isVisibleTo(this) ? Preparation->text() : QString{ });
	}

	auto babysitting_options_dialog::preparation() const noexcept -> QLabel*
	{
		return Preparation;
	}

	auto babysitting_options_dialog::heading() const noexcept -> QLabel*
	{
		return Heading;
	}

	auto babysitting_options_dialog::options() const -> core::babysat_options
	{
		auto value      = Form->options();
		value.Rerun     = static_cast<core::babysat_rerun>(Rerun->currentData().toInt());
		value.MergeBase = MergeBase->isChecked();
		return value;
	}

	auto babysitting_options_dialog::rerun() const noexcept -> QComboBox*
	{
		return Rerun;
	}

	auto babysitting_options_dialog::merge_base() const noexcept -> QCheckBox*
	{
		return MergeBase;
	}

	auto babysitting_options_dialog::rerun_grant() const noexcept -> QLabel*
	{
		return RerunGrant;
	}

	auto babysitting_options_dialog::merge_grant() const noexcept -> QLabel*
	{
		return MergeGrant;
	}

	auto babysitting_options_dialog::ref() const noexcept -> const std::optional<core::pull_request_ref>&
	{
		return Ref;
	}

	auto babysitting_options_dialog::form() const noexcept -> babysitting_options_form*
	{
		return Form;
	}

	// --- RFC-BPR-0141 ([[BPR-2561]]) ---------------------------------------------

	namespace {
		constexpr auto billionths_per_dollar = 1'000'000'000.0;
	} // namespace

	babysitting_budget_form::babysitting_budget_form(QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("babysittingBudgetForm"));
		auto* const form = new QFormLayout{ this };
		form->setContentsMargins(0, 0, 0, 0);
		form->setFieldGrowthPolicy(QFormLayout::FieldsStayAtSizeHint);
		const auto count = [this](const QString& aName, const int aMaximum) {
			auto* const box = new QSpinBox{ this };
			box->setObjectName(aName);
			box->setRange(1, aMaximum);
			box->setSuffix(QStringLiteral(" runs"));
			return box;
		};
		PerPullRequest = count(QStringLiteral("babysittingBudgetPerPullRequest"), 100);
		PerProfile     = count(QStringLiteral("babysittingBudgetPerProfile"), 500);
		Spend          = new QDoubleSpinBox{ this };
		Spend->setObjectName(QStringLiteral("babysittingBudgetSpend"));
		Spend->setRange(0.0, 1000.0);
		Spend->setDecimals(2);
		Spend->setSingleStep(0.5);
		Spend->setPrefix(QStringLiteral("$"));
		Minutes = new QSpinBox{ this };
		Minutes->setObjectName(QStringLiteral("babysittingBudgetMinutes"));
		Minutes->setRange(1, 60);
		Minutes->setSuffix(QStringLiteral(" min"));
		form->addRow(QStringLiteral("Per pull request in 24 hours:"), PerPullRequest);
		form->addRow(QStringLiteral("For all babysat in 24 hours:"), PerProfile);
		form->addRow(QStringLiteral("Spend in 24 hours, where reported:"), Spend);
		form->addRow(QStringLiteral("Stop a run after:"), Minutes);
		const auto changed = [this] {
			if (!Setting && Observer) {
				Observer();
			}
		};
		for (auto* const box : { PerPullRequest, PerProfile, Minutes }) {
			connect(box, &QSpinBox::valueChanged, this, changed);
		}
		connect(Spend, &QDoubleSpinBox::valueChanged, this, changed);
		set_budget({ });
	}

	void babysitting_budget_form::set_budget(const core::babysat_preparation_budget& aBudget)
	{
		Setting = true;
		Kept    = aBudget;
		PerPullRequest->setValue(static_cast<int>(aBudget.PerPullRequest));
		PerProfile->setValue(static_cast<int>(aBudget.PerProfile));
		Spend->setValue(static_cast<double>(aBudget.Spend) / billionths_per_dollar);
		Minutes->setValue(static_cast<int>(std::max<std::int64_t>(1, (aBudget.TimeoutSeconds + 59) / 60)));
		Setting = false;
	}

	auto babysitting_budget_form::budget() const -> core::babysat_preparation_budget
	{
		auto value           = Kept;
		value.PerPullRequest = static_cast<std::uint32_t>(PerPullRequest->value());
		value.PerProfile     = static_cast<std::uint32_t>(PerProfile->value());
		value.Spend          = static_cast<core::agent_cost>(std::llround(Spend->value() * 100.0)) * 10'000'000ULL;
		value.TimeoutSeconds = static_cast<std::int64_t>(Minutes->value()) * 60;
		return value;
	}

	void babysitting_budget_form::set_change_observer(std::function<void()> aObserver)
	{
		Observer = std::move(aObserver);
	}

	auto babysitting_budget_form::per_pull_request() const noexcept -> QSpinBox*
	{
		return PerPullRequest;
	}

	auto babysitting_budget_form::per_profile() const noexcept -> QSpinBox*
	{
		return PerProfile;
	}

	auto babysitting_budget_form::spend() const noexcept -> QDoubleSpinBox*
	{
		return Spend;
	}

	auto babysitting_budget_form::minutes() const noexcept -> QSpinBox*
	{
		return Minutes;
	}

	babysitting_statement_dialog::babysitting_statement_dialog(QWidget* const aParent)
		: QDialog{ aParent }
	{
		setObjectName(QStringLiteral("babysittingStatementDialog"));
		setWindowTitle(QStringLiteral("Babysitting"));
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(20, 18, 20, 16);
		column->setSpacing(10);
		column->setSizeConstraint(QLayout::SetFixedSize);
		auto* const heading = new QLabel{ QStringLiteral("Babysitting can have an agent prepare answers"), this };
		heading->setObjectName(QStringLiteral("babysittingStatementHeading"));
		auto strong = heading->font();
		strong.setWeight(QFont::DemiBold);
		heading->setFont(strong);
		column->addWidget(heading);
		Statement = new grant_label{ this };
		Statement->setObjectName(QStringLiteral("babysittingStatement"));
		Statement->setFixedWidth(options_content_width);
		column->addWidget(Statement);
		auto* const buttons = new QDialogButtonBox{ QDialogButtonBox::Ok, this };
		buttons->button(QDialogButtonBox::Ok)->setDefault(true);
		connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
		column->addWidget(buttons);
	}

	void babysitting_statement_dialog::present(const QString& aStatement)
	{
		Statement->setText(aStatement);
		setAccessibleDescription(aStatement);
		// A window of its own, as Babysitting Options is; nothing waits on it.
		show();
		raise();
		activateWindow();
	}

	auto babysitting_statement_dialog::statement() const noexcept -> QLabel*
	{
		return Statement;
	}

	prepared_answer_mark::prepared_answer_mark(QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("preparedAnswerMark"));
		auto* const row = new QHBoxLayout{ this };
		row->setContentsMargins(0, 0, 0, 0);
		row->setSpacing(8);
		auto* const words = new QVBoxLayout{ };
		words->setSpacing(2);
		Mark = new QLabel{ this };
		Mark->setObjectName(QStringLiteral("preparedAnswerMarkWords"));
		Mark->setTextFormat(Qt::PlainText);
		Mark->setWordWrap(true);
		Mark->setForegroundRole(QPalette::PlaceholderText);
		Moved = new QLabel{ this };
		Moved->setObjectName(QStringLiteral("preparedAnswerMoved"));
		Moved->setTextFormat(Qt::PlainText);
		Moved->setWordWrap(true);
		words->addWidget(Mark);
		words->addWidget(Moved);
		row->addLayout(words, 1);
		Discard = new quiet_tool_button{ this };
		Discard->setObjectName(QStringLiteral("preparedAnswerDiscard"));
		Discard->setText(QStringLiteral("Discard"));
		Discard->setToolTip(QStringLiteral("Discard this prepared answer"));
		Discard->setAccessibleName(QStringLiteral("Discard prepared answer"));
		row->addWidget(Discard, 0, Qt::AlignTop);
		connect(Discard, &QToolButton::clicked, this, [this] {
			if (DiscardDispatch && Run != 0U) {
				DiscardDispatch(Run);
			}
		});
	}

	void prepared_answer_mark::present(const core::babysat_preparation_run& aRun, const std::string& aCurrentHead)
	{
		Run = aRun.Id;
		Mark->setText(text(core::babysat_prepared_mark(aRun)) + QStringLiteral(" at ") + clock_time(aRun.EndedAt.value_or(aRun.StartedAt)));
		const auto moved = core::babysat_prepared_moved(aRun, aCurrentHead);
		Moved->setText(text(moved));
		Moved->setVisible(!moved.empty());
		Discard->setEnabled(!aRun.Discarded);
		setVisible(!aRun.Discarded);
	}

	void prepared_answer_mark::set_discard_dispatch(std::function<void(std::uint64_t)> aDispatch)
	{
		DiscardDispatch = std::move(aDispatch);
	}

	auto prepared_answer_mark::mark() const noexcept -> QLabel*
	{
		return Mark;
	}

	auto prepared_answer_mark::moved() const noexcept -> QLabel*
	{
		return Moved;
	}

	auto prepared_answer_mark::discard_button() const noexcept -> QToolButton*
	{
		return Discard;
	}

	// --- RFC-BPR-0141 ([[BPR-2562]]): prepared answers in the Agent tab -----

	namespace {
		/// The question a prepared answer answers, as its press would ask it.
		[[nodiscard]] auto prepared_question(const core::babysat_preparation_run& aRun) -> QString
		{
			switch (aRun.Kind) {
			case core::babysat_preparation_kind::what_changed:      return QStringLiteral("What changed since my review");
			case core::babysat_preparation_kind::was_addressed:     return QStringLiteral("Was this addressed?");
			case core::babysat_preparation_kind::check_failure:     return QStringLiteral("Why did %1 fail?").arg(text(aRun.Subject));
			case core::babysat_preparation_kind::evaluate_feedback: return QStringLiteral("Evaluate feedback");
			}
			return { };
		}
	} // namespace

	prepared_answers_view::prepared_answers_view(QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("preparedAnswers"));
		Column = new QVBoxLayout{ this };
		Column->setContentsMargins(0, 0, 0, 0);
		Column->setSpacing(8);
		hide();
	}

	void prepared_answers_view::present(const std::vector<core::babysat_preparation_run>& aRuns, const std::string& aCurrentHead)
	{
		const auto same = aRuns.size() == Items.size() && std::ranges::equal(aRuns, Items, [](const core::babysat_preparation_run& aRun, const item& aItem) { return aRun == aItem.Run; });
		if (same) {
			for (const auto& kept : Items) {
				kept.Mark->present(kept.Run, aCurrentHead);
			}
			return;
		}
		for (auto& kept : Items) {
			if (kept.Report && CloseReport && std::ranges::find(aRuns, kept.Run.Id, &core::babysat_preparation_run::Id) == aRuns.end()) {
				CloseReport(kept.Run.Id);
			}
			kept.Card->deleteLater();
		}
		Items.clear();
		for (const auto& run : aRuns) {
			auto  kept = item{ .Run = run };
			auto* card = new agent_card::rounded{ agent_card::rounded::look::card, this };
			card->setObjectName(QStringLiteral("preparedAnswer"));
			auto* const col = new QVBoxLayout{ card };
			col->setContentsMargins(agent_card::reply_left_margin, 10, agent_card::reply_right_margin, 10);
			col->setSpacing(6);
			// What it answers, as the question a press would have asked;
			// Was this addressed names its conversation's file.
			auto* const asked = new QLabel{ card };
			asked->setObjectName(QStringLiteral("preparedAnswerQuestion"));
			auto bold = asked->font();
			bold.setBold(true);
			asked->setFont(bold);
			asked->setTextFormat(Qt::PlainText);
			asked->setWordWrap(true);
			asked->setText(prepared_question(run));
			col->addWidget(asked);
			kept.Mark = new prepared_answer_mark{ card };
			kept.Mark->present(run, aCurrentHead);
			kept.Mark->set_discard_dispatch([this](const std::uint64_t aRun) {
				if (DiscardDispatch) {
					DiscardDispatch(aRun);
				}
			});
			col->addWidget(kept.Mark);
			if (run.Kind == core::babysat_preparation_kind::what_changed) {
				kept.Report = new quiet_push_button{ tr("Open report"), card };
				kept.Report->setObjectName(QStringLiteral("preparedAnswerReport"));
				kept.Report->setAccessibleName(tr("Open report in a file tab: %1").arg(prepared_question(run)));
				col->addWidget(kept.Report, 0, Qt::AlignLeft);
				connect(kept.Report, &QPushButton::clicked, this, [this, id = run.Id] {
					const auto found = std::ranges::find_if(Items, [id](const item& aItem) { return aItem.Run.Id == id; });
					if (OpenReport && found != Items.end()) {
						OpenReport(found->Run, clock_time(found->Run.EndedAt.value_or(found->Run.StartedAt)));
					}
				});
			} else {
				auto* const body = new markdown_body_view{ card };
				body->setObjectName(QStringLiteral("preparedAnswerBody"));
				body->set_body(run.Answer, "prepared-" + std::to_string(run.Id));
				col->addWidget(body);
			}
			kept.AskMore = new quiet_push_button{ QStringLiteral("Ask more"), card };
			kept.AskMore->setObjectName(QStringLiteral("preparedAnswerAskMore"));
			kept.AskMore->setFlat(true);
			col->addWidget(kept.AskMore, 0, Qt::AlignLeft);
			connect(kept.AskMore, &QPushButton::clicked, this, [this, question = prepared_question(run), answer = text(run.Answer), check = run.Kind == core::babysat_preparation_kind::check_failure] {
				if (AskMoreDispatch) {
					AskMoreDispatch(question, answer, check);
				}
			});
			kept.Card = card;
			Column->addWidget(card);
			Items.push_back(kept);
		}
		setVisible(!Items.empty());
	}

	void prepared_answers_view::set_report_dispatch(report_dispatch aOpen, std::function<void(std::uint64_t)> aClose)
	{
		OpenReport  = std::move(aOpen);
		CloseReport = std::move(aClose);
	}

	auto prepared_answers_view::report_button(const std::size_t aIndex) const -> QPushButton*
	{
		return aIndex < Items.size() ? Items[aIndex].Report : nullptr;
	}

	void prepared_answers_view::set_discard_dispatch(std::function<void(std::uint64_t)> aDispatch)
	{
		DiscardDispatch = std::move(aDispatch);
	}

	void prepared_answers_view::set_ask_more_dispatch(std::function<void(const QString& aQuestion, const QString& aAnswer, bool aCheckAnswer)> aDispatch)
	{
		AskMoreDispatch = std::move(aDispatch);
	}

	auto prepared_answers_view::run(const std::size_t aIndex) const -> std::uint64_t
	{
		return aIndex < Items.size() ? Items[aIndex].Run.Id : 0U;
	}

	auto prepared_answers_view::question(const std::size_t aIndex) const -> QString
	{
		return aIndex < Items.size() ? prepared_question(Items[aIndex].Run) : QString{ };
	}

	auto prepared_answers_view::answer(const std::size_t aIndex) const -> QString
	{
		return aIndex < Items.size() ? text(Items[aIndex].Run.Answer) : QString{ };
	}

	auto prepared_answers_view::mark(const std::size_t aIndex) const -> prepared_answer_mark*
	{
		return aIndex < Items.size() ? Items[aIndex].Mark : nullptr;
	}

	auto prepared_answers_view::ask_more_button(const std::size_t aIndex) const -> QPushButton*
	{
		return aIndex < Items.size() ? Items[aIndex].AskMore : nullptr;
	}

	// --- RFC-BPR-0144 ([[BPR-2567]]): the status ----------------------------

	namespace {
		/// The status is one column this wide; its height follows its words.
		constexpr auto status_width = 520;
		/// The room at the column's sides, and inside the card what is wrong is
		/// drawn in.
		constexpr auto status_inset      = 20;
		constexpr auto status_card_inset = 14;
		/// The mark before each thing that is wrong, and the room after it: the
		/// dot a raised line wears on Home, in the colour of the raise.
		constexpr auto status_dot     = 8;
		constexpr auto status_dot_gap = 9;
		/// The room between a name of where it stands and its value.
		constexpr auto status_name_gap = 18;
		/// The most lines of an opened answer shown at once; a longer one
		/// scrolls inside the card, so the button stays on the screen.
		constexpr auto status_answer_lines = 12;

		constexpr auto status_wrap = static_cast<int>(Qt::AlignLeft) | static_cast<int>(Qt::AlignTop) | static_cast<int>(Qt::TextWordWrap);

		/// \brief One line of where it stands, drawn as a row of a ledger: its
		/// name quietly in a column every row shares, then its value.
		/// \details The core words a line "Checks: 1 passed, 1 failed", and
		/// that stays its text, so it is read out as the one sentence it is. A
		/// line without a name ("Not read yet since BetterPullReview started")
		/// takes the row's whole width.
		class standing_line final : public QLabel
		{
		public:
			standing_line(const QString& aText, QWidget* const aParent)
				: QLabel{ aText, aParent }
			{
				setTextFormat(Qt::PlainText);
				setWordWrap(true);
				const auto split = aText.indexOf(QStringLiteral(": "));
				Name             = split > 0 ? aText.left(split) : QString{ };
				Value            = split > 0 ? aText.mid(split + 2) : aText;
			}

			/// \brief The width its name takes; none for a line without one.
			[[nodiscard]] auto name_width() const -> int { return Name.isEmpty() ? 0 : fontMetrics().horizontalAdvance(Name); }

			/// \brief Where every row's value starts.
			void set_value_column(const int aColumn)
			{
				Column = aColumn;
				updateGeometry();
				update();
			}

			[[nodiscard]] auto hasHeightForWidth() const -> bool override { return true; }
			[[nodiscard]] auto heightForWidth(const int aWidth) const -> int override { return value_size(aWidth).height(); }
			[[nodiscard]] auto sizeHint() const -> QSize override { return QSize{ value_column() + fontMetrics().horizontalAdvance(Value), fontMetrics().lineSpacing() }; }
			[[nodiscard]] auto minimumSizeHint() const -> QSize override { return QSize{ value_column() + fontMetrics().averageCharWidth() * 8, fontMetrics().lineSpacing() }; }

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto       painter = QPainter{ this };
				const auto column  = value_column();
				if (!Name.isEmpty()) {
					painter.setPen(palette().color(QPalette::PlaceholderText));
					painter.drawText(QRect{ 0, 0, column, height() }, static_cast<int>(Qt::AlignLeft) | static_cast<int>(Qt::AlignTop) | static_cast<int>(Qt::TextSingleLine), Name);
				}
				painter.setPen(palette().color(QPalette::WindowText));
				painter.drawText(QRect{ column, 0, std::max(1, width() - column), height() }, status_wrap, Value);
			}

		private:
			[[nodiscard]] auto value_column() const -> int { return Name.isEmpty() ? 0 : Column; }
			[[nodiscard]] auto value_size(const int aWidth) const -> QSize
			{
				return fontMetrics().boundingRect(QRect{ 0, 0, std::max(1, aWidth - value_column()), QWIDGETSIZE_MAX }, status_wrap, Value).size();
			}

			QString Name;
			QString Value;
			int     Column = 0;
		};

		/// \brief An agent's claim and, opened, its answer: set off as a
		/// quotation by a rule down its left, so what the agent says is never
		/// read as what was observed.
		class claim_quote final : public QWidget
		{
		public:
			using QWidget::QWidget;

			/// Where its rule stands: under the first letter of what is wrong.
			static constexpr auto rule_at = status_dot + status_dot_gap;

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				painter.setPen(Qt::NoPen);
				painter.setBrush(agent_card::mixed(palette().color(QPalette::Window), palette().color(QPalette::WindowText), 0.32));
				painter.drawRoundedRect(QRectF{ static_cast<qreal>(rule_at), 0.0, 2.0, static_cast<qreal>(height()) }, 1.0, 1.0);
			}
		};

		/// \brief The mark before a thing that is wrong: a dot in the colour of
		/// the raise, centred on the first line of its words.
		class raise_dot final : public QWidget
		{
		public:
			raise_dot(const QColor& aColour, const int aLine, QWidget* const aParent)
				: QWidget{ aParent }
				, Colour{ aColour }
			{
				setFixedSize(status_dot, aLine);
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				painter.setPen(Qt::NoPen);
				painter.setBrush(Colour);
				painter.drawEllipse(QRectF{ 0.0, (height() - status_dot) / 2.0, static_cast<qreal>(status_dot), static_cast<qreal>(status_dot) });
			}

		private:
			QColor Colour;
		};

		/// \brief An opened answer: whole while it is short, and at most
		/// `status_answer_lines` of it at once when it is long, the rest
		/// scrolling inside the card.
		class answer_scroll final : public QScrollArea
		{
		public:
			answer_scroll(QLabel* const aAnswer, QWidget* const aParent)
				: QScrollArea{ aParent }
				, Answer{ aAnswer }
			{
				setFrameShape(QFrame::NoFrame);
				setWidgetResizable(true);
				setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
				// A word wider than the card is cut at its edge; it never gives
				// the answer a sideways range.
				aAnswer->setMinimumWidth(1);
				setWidget(aAnswer);
				// The card's ground shows through: setWidget fills the answer's.
				aAnswer->setAutoFillBackground(false);
				viewport()->setAutoFillBackground(false);
				auto policy = QSizePolicy{ QSizePolicy::Preferred, QSizePolicy::Preferred };
				policy.setHeightForWidth(true);
				setSizePolicy(policy);
			}

			[[nodiscard]] auto hasHeightForWidth() const -> bool override { return true; }
			[[nodiscard]] auto heightForWidth(const int aWidth) const -> int override
			{
				return std::min(Answer->heightForWidth(aWidth), status_answer_lines * fontMetrics().lineSpacing());
			}
			[[nodiscard]] auto sizeHint() const -> QSize override { return QSize{ Answer->sizeHint().width(), heightForWidth(std::max(1, width())) }; }
			[[nodiscard]] auto minimumSizeHint() const -> QSize override { return QSize{ 1, fontMetrics().lineSpacing() }; }

		private:
			QLabel* Answer = nullptr;
		};

		/// \brief The hairline between the ledger's heading and its rows: the
		/// window's ground a step toward its ink, as the band's is.
		[[nodiscard]] auto status_hairline(const QPalette& aPalette) -> QColor
		{
			return agent_card::mixed(aPalette.color(QPalette::Window), aPalette.color(QPalette::WindowText), 0.16);
		}

		class status_rule final : public QWidget
		{
		public:
			explicit status_rule(QWidget* const aParent)
				: QWidget{ aParent }
			{
				setFixedHeight(1);
			}

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto painter = QPainter{ this };
				painter.fillRect(rect(), status_hairline(palette()));
			}
		};

		/// \brief The decision's band at the dialog's foot, under a hairline
		/// and on a ground a step off the window's: what the button will do and
		/// the button belong together, apart from what was read.
		class decision_band final : public QWidget
		{
		public:
			using QWidget::QWidget;

		protected:
			void paintEvent(QPaintEvent* /*aEvent*/) override
			{
				auto        painter = QPainter{ this };
				const auto& colours = palette();
				const auto  window  = colours.color(QPalette::Window);
				const auto  ink     = colours.color(QPalette::WindowText);
				painter.fillRect(rect(), agent_card::mixed(window, ink, 0.045));
				painter.fillRect(QRect{ 0, 0, width(), 1 }, status_hairline(colours));
			}
		};

		/// \brief The look of the card what is wrong is drawn in, by the raise
		/// the button answers: a failure or a conflict is red, ready is green,
		/// anything else that waits on me is the attention amber. With no
		/// raise, something is ready for me and nothing is wrong: the accent.
		[[nodiscard]] auto callout_look(const core::babysat_status& aStatus) -> agent_card::card_look
		{
			if (!aStatus.Raise) {
				return agent_card::card_look::callout;
			}
			const auto is = [raise = *aStatus.Raise](const std::initializer_list<core::babysat_reason> aReasons) { return std::ranges::find(aReasons, raise) != aReasons.end(); };
			if (is({ core::babysat_reason::failing, core::babysat_reason::did_not_finish, core::babysat_reason::failed_again, core::babysat_reason::failing_last_in_way, core::babysat_reason::conflicts })) {
				return agent_card::card_look::danger;
			}
			return is({ core::babysat_reason::ready }) ? agent_card::card_look::ready : agent_card::card_look::warning;
		}

		/// \brief The colour of a look, as the dot before what is wrong wears it.
		/// The accent's is the link ink that reads on the window: a theme's
		/// own highlight is its selection's fill, too faint for a mark.
		[[nodiscard]] auto callout_tone(const agent_card::card_look aLook, const QPalette& aPalette) -> QColor
		{
			switch (aLook) {
			case agent_card::card_look::danger:  return agent_card::danger_red(aPalette);
			case agent_card::card_look::ready:   return agent_card::ready_green(aPalette);
			case agent_card::card_look::warning: return agent_card::warning_amber(aPalette);
			case agent_card::card_look::card:
			case agent_card::card_look::callout:
			case agent_card::card_look::field:   break;
			}
			return readable_link_colour(aPalette);
		}

		[[nodiscard]] auto demi_bold(QFont aFont) -> QFont
		{
			aFont.setWeight(QFont::DemiBold);
			return aFont;
		}
	} // namespace

	babysitting_status_dialog::babysitting_status_dialog(QWidget* const aParent)
		: QDialog{ aParent }
	{
		setObjectName(QStringLiteral("babysittingStatusDialog"));
		setWindowTitle(QStringLiteral("Babysitting Status"));
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(0, 0, 0, 0);
		column->setSpacing(0);
		// As tall as what it shows: it grows when an answer opens and is that
		// much shorter when it closes.
		column->setSizeConstraint(QLayout::SetFixedSize);

		// What was read: the pull request, what is wrong, where it stands.
		auto* const report = new QWidget{ this };
		report->setFixedWidth(status_width);
		auto* const page = new QVBoxLayout{ report };
		page->setContentsMargins(status_inset, 18, status_inset, 18);
		page->setSpacing(16);
		column->addWidget(report);

		Heading = new QLabel{ report };
		Heading->setObjectName(QStringLiteral("babysittingStatusHeading"));
		Heading->setWordWrap(true);
		Heading->setTextFormat(Qt::PlainText);
		// The repository under the title, quieter: which pull request, then
		// where it lives.
		Where = new QLabel{ report };
		Where->setObjectName(QStringLiteral("babysittingStatusWhere"));
		Where->setTextFormat(Qt::PlainText);
		Where->setWordWrap(true);
		Where->setForegroundRole(QPalette::PlaceholderText);
		auto* const named = new QVBoxLayout{ };
		named->setSpacing(2);
		named->addWidget(Heading);
		named->addWidget(Where);
		page->addLayout(named);

		// What is wrong comes first: it is why the status was opened. It is
		// the one toned thing here, so it needs no title over it.
		auto* const card = new agent_card::rounded{ agent_card::card_look::warning, report };
		card->setObjectName(QStringLiteral("babysittingStatusCallout"));
		card->setAccessibleName(QStringLiteral("What is wrong"));
		Callout    = card;
		WrongLines = new QVBoxLayout{ card };
		WrongLines->setContentsMargins(status_card_inset, 12, status_card_inset, 12);
		WrongLines->setSpacing(8);
		page->addWidget(card);

		// Where it stands, headed by when that was read; reading it again is
		// offered there, beside the time it would change.
		auto* const ledger = new QVBoxLayout{ };
		ledger->setSpacing(8);
		auto* const facts = new QHBoxLayout{ };
		facts->setSpacing(10);
		StandingTitle = new QLabel{ QStringLiteral("Where it stands"), report };
		StandingTitle->setObjectName(QStringLiteral("babysittingStatusStandingTitle"));
		facts->addWidget(StandingTitle);
		facts->addStretch(1);
		ReadAt = new QLabel{ report };
		ReadAt->setObjectName(QStringLiteral("babysittingStatusRead"));
		ReadAt->setForegroundRole(QPalette::PlaceholderText);
		facts->addWidget(ReadAt);
		CheckNow = new quiet_push_button{ QStringLiteral("Check now"), report };
		CheckNow->setObjectName(QStringLiteral("babysittingStatusCheckNow"));
		CheckNow->setAutoDefault(false);
		CheckNow->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		// As tall as the heading's words and a little more, as the section's
		// own buttons are: the heading keeps its line.
		CheckNow->setMaximumHeight(compact_button_height(*CheckNow));
		CheckNow->setToolTip(QStringLiteral("Read the pull request on GitHub now."));
		connect(CheckNow, &QPushButton::clicked, this, [this] {
			if (StatusShown && CheckNowDispatch) {
				CheckNowDispatch(StatusShown->Ref);
			}
		});
		facts->addWidget(CheckNow);
		ledger->addLayout(facts);
		ledger->addWidget(new status_rule{ report });
		StandingLines = new QVBoxLayout{ };
		StandingLines->setSpacing(6);
		ledger->addLayout(StandingLines);
		page->addLayout(ledger);

		// The decision: what the button will do, said right above it, and
		// the button alone with Close.
		auto* const band = new decision_band{ this };
		band->setFixedWidth(status_width);
		auto* const decision = new QVBoxLayout{ band };
		decision->setContentsMargins(status_inset, 14, status_inset, 16);
		decision->setSpacing(12);
		column->addWidget(band);
		Will = new QLabel{ band };
		Will->setObjectName(QStringLiteral("babysittingStatusWill"));
		Will->setWordWrap(true);
		Will->setTextFormat(Qt::PlainText);
		decision->addWidget(Will);
		// The platform's own order of the two: Close before the button on
		// macOS, after it on Windows.
		auto* const buttons = new QDialogButtonBox{ band };
		auto* const close   = buttons->addButton(QStringLiteral("Close"), QDialogButtonBox::RejectRole);
		close->setObjectName(QStringLiteral("babysittingStatusClose"));
		close->setAutoDefault(false);
		connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
		Primary = buttons->addButton(QString{ }, QDialogButtonBox::AcceptRole);
		Primary->setObjectName(QStringLiteral("babysittingStatusPrimary"));
		Primary->setDefault(true);
		Primary->setAutoDefault(true);
		connect(Primary, &QPushButton::clicked, this, [this] {
			if (StatusShown && ButtonDispatch) {
				ButtonDispatch(*StatusShown);
			}
		});
		decision->addWidget(buttons);
		apply_fonts();
	}

	void babysitting_status_dialog::apply_fonts()
	{
		auto large = font();
		if (large.pointSizeF() > 0.0) {
			large.setPointSizeF(large.pointSizeF() * 1.3);
		} else {
			large.setPixelSize(static_cast<int>(std::lround(large.pixelSize() * 1.3)));
		}
		Heading->setFont(demi_bold(large));
		StandingTitle->setFont(demi_bold(font()));
	}

	void babysitting_status_dialog::changeEvent(QEvent* const aEvent)
	{
		QDialog::changeEvent(aEvent);
		if (Primary == nullptr) {
			return;
		}
		// The claim's link, the card's edge and the ledger's column are worked
		// out from the palette and the font: work them out again.
		const auto type = aEvent->type();
		if (type == QEvent::FontChange) {
			apply_fonts();
			CheckNow->setMaximumHeight(compact_button_height(*CheckNow));
		}
		if (type == QEvent::FontChange || type == QEvent::PaletteChange || type == QEvent::StyleChange) {
			rebuild();
		}
	}

	void babysitting_status_dialog::clear(QVBoxLayout& aLayout)
	{
		while (auto* const item = aLayout.takeAt(0)) {
			if (auto* const widget = item->widget()) {
				widget->hide();
				widget->deleteLater();
			}
			delete item;
		}
	}

	void babysitting_status_dialog::present(const core::babysat_status& aStatus, const QString& aHeading, const QString& aRead, const bool aPressing)
	{
		// An answer I opened stays open while the same pull request is shown.
		if (StatusShown && StatusShown->Ref != aStatus.Ref) {
			Opened.clear();
		}
		StatusShown   = aStatus;
		HeadingShown  = aHeading;
		ReadShown     = aRead;
		PressingShown = aPressing;
		rebuild();
		Primary->setFocus();
	}

	void babysitting_status_dialog::rebuild()
	{
		if (!StatusShown) {
			return;
		}
		const auto& status = *StatusShown;
		// The heading's first line names the pull request; the next, where it lives.
		const auto split = HeadingShown.indexOf(QLatin1Char{ '\n' });
		Heading->setText(split < 0 ? HeadingShown : HeadingShown.left(split));
		Where->setText(split < 0 ? QString{ } : HeadingShown.mid(split + 1));
		Where->setVisible(split >= 0);
		clear(*WrongLines);
		clear(*StandingLines);
		WrongLabels.clear();
		StandingLabels.clear();
		const auto words = [](const std::string_view aText) { return QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size())); };

		auto* const card = static_cast<agent_card::rounded*>(Callout);
		card->Look       = callout_look(status);
		const auto tone  = callout_tone(card->Look, palette());
		card->setVisible(!status.Wrong.empty());
		card->update();
		// The link in the text's own colour, underlined, as Home's are: it
		// reads on the card's ground whatever its tone, light and dark.
		const auto link = palette().color(QPalette::Active, QPalette::WindowText).name();
		for (const auto& line : status.Wrong) {
			if (!line.Claim) {
				auto* const fact = new QWidget{ card };
				auto* const row  = new QHBoxLayout{ fact };
				row->setContentsMargins(0, 0, 0, 0);
				row->setSpacing(status_dot_gap);
				auto* const label = new QLabel{ words(line.Text), fact };
				label->setObjectName(QStringLiteral("babysittingStatusWrong"));
				label->setTextFormat(Qt::PlainText);
				label->setWordWrap(true);
				label->setFont(demi_bold(card->font()));
				row->addWidget(new raise_dot{ tone, label->fontMetrics().lineSpacing(), fact }, 0, Qt::AlignTop);
				row->addWidget(label, 1);
				WrongLines->addWidget(fact);
				WrongLabels.push_back(label);
				continue;
			}
			// An agent's answer is its claim: said as one, in its own voice,
			// and opening in full below on request.
			auto* const quote = new claim_quote{ card };
			auto* const said  = new QVBoxLayout{ quote };
			said->setContentsMargins(claim_quote::rule_at + 12, 1, 0, 2);
			said->setSpacing(6);
			auto* const claim = new QLabel{ quote };
			claim->setObjectName(QStringLiteral("babysittingStatusClaim"));
			claim->setWordWrap(true);
			claim->setTextFormat(Qt::RichText);
			claim->setAccessibleName(QStringLiteral("Agent's claim: %1").arg(words(line.Text)));
			claim->setTextInteractionFlags(Qt::LinksAccessibleByMouse | Qt::LinksAccessibleByKeyboard);
			said->addWidget(claim);
			WrongLines->addWidget(quote);
			WrongLabels.push_back(claim);
			const auto voiced = QStringLiteral("<p style=\"margin-top:0;margin-bottom:0\"><i>%1</i></p>").arg(words(line.Text).toHtmlEscaped());
			if (line.Full.empty()) {
				claim->setText(voiced);
				continue;
			}
			auto* const full = new QLabel{ words(line.Full), quote };
			full->setObjectName(QStringLiteral("babysittingStatusClaimFull"));
			full->setTextFormat(Qt::PlainText);
			full->setWordWrap(true);
			full->setAlignment(Qt::AlignLeft | Qt::AlignTop);
			full->setTextInteractionFlags(Qt::TextSelectableByMouse);
			auto* const scroll = new answer_scroll{ full, quote };
			said->addWidget(scroll);
			WrongLabels.push_back(full);
			// The link says what a press does now: read it, or put it away.
			const auto show = [claim, full, scroll, voiced, link](const bool aOpen) {
				claim->setText(voiced + QStringLiteral("<p style=\"margin-top:5px;margin-bottom:0\"><a href=\"full\" style=\"color:%1\">%2</a></p>").arg(link, aOpen ? QStringLiteral("Hide the agent's answer") : QStringLiteral("Read the agent's answer")));
				full->setVisible(aOpen);
				scroll->setVisible(aOpen);
			};
			const auto key = line.Text + '\n' + line.Full;
			show(std::ranges::find(Opened, key) != Opened.end());
			connect(claim, &QLabel::linkActivated, full, [this, key, show] {
				const auto found = std::ranges::find(Opened, key);
				const auto open  = found == Opened.end();
				if (open) {
					Opened.push_back(key);
				} else {
					Opened.erase(found);
				}
				show(open);
				fit();
			});
		}

		auto rows   = std::vector<standing_line*>{ };
		auto widest = 0;
		for (const auto& line : status.Standing) {
			auto* const row = new standing_line{ words(line), this };
			row->setObjectName(QStringLiteral("babysittingStatusStanding"));
			StandingLines->addWidget(row);
			StandingLabels.push_back(row);
			rows.push_back(row);
			widest = std::max(widest, row->name_width());
		}
		for (auto* const row : rows) {
			row->set_value_column(widest + status_name_gap);
		}
		ReadAt->setText(ReadShown);
		ReadAt->setVisible(!ReadShown.isEmpty());
		Will->setText(PressingShown ? QStringLiteral("Reading GitHub, then sending it once…") : words(status.Will));
		Primary->setText(words(core::label(status.Button)));
		Primary->setToolTip(words(status.Will));
		Primary->setEnabled(!PressingShown && static_cast<bool>(ButtonDispatch));
		// Check now stands by the time it was read under every other button;
		// it is the button itself when nothing else is.
		CheckNow->setVisible(status.Button != core::babysat_button::check_now);
		CheckNow->setEnabled(static_cast<bool>(CheckNowDispatch));
		// A widget added to a shown dialog is shown on the event loop's next
		// turn, and until then counts for nothing in its layout: show each
		// now, so the dialog never stands a turn at the height of its old or
		// its missing lines.
		for (auto index = 0; index < WrongLines->count(); ++index) {
			WrongLines->itemAt(index)->widget()->show();
		}
		for (auto* const row : rows) {
			row->show();
		}
		fit();
	}

	void babysitting_status_dialog::fit()
	{
		// A layout hears of a changed part one level and one turn of the event
		// loop at a time, and the dialog would be drawn at each height on the
		// way. Every part's layout is told now, and the dialog takes the
		// height of what it shows at once.
		for (auto* const part : findChildren<QWidget*>()) {
			if (!part->isHidden()) {
				part->updateGeometry();
			}
		}
		layout()->invalidate();
		layout()->activate();
	}

	void babysitting_status_dialog::set_button_dispatch(std::function<void(const core::babysat_status&)> aDispatch)
	{
		ButtonDispatch = std::move(aDispatch);
	}

	void babysitting_status_dialog::set_check_now_dispatch(std::function<void(const core::pull_request_ref&)> aDispatch)
	{
		CheckNowDispatch = std::move(aDispatch);
	}

	auto babysitting_status_dialog::status() const noexcept -> const std::optional<core::babysat_status>&
	{
		return StatusShown;
	}

	auto babysitting_status_dialog::heading() const noexcept -> QLabel*
	{
		return Heading;
	}

	auto babysitting_status_dialog::primary() const noexcept -> QPushButton*
	{
		return Primary;
	}

	auto babysitting_status_dialog::check_now() const noexcept -> QPushButton*
	{
		return CheckNow;
	}

	auto babysitting_status_dialog::will() const noexcept -> QLabel*
	{
		return Will;
	}

	auto babysitting_status_dialog::read_label() const noexcept -> QLabel*
	{
		return ReadAt;
	}

	auto babysitting_status_dialog::wrong() const -> std::vector<QLabel*>
	{
		return WrongLabels;
	}

	auto babysitting_status_dialog::standing() const -> std::vector<QLabel*>
	{
		return StandingLabels;
	}

	auto babysitting_status_dialog::callout() const noexcept -> QWidget*
	{
		return Callout;
	}
} // namespace bpr::qt
