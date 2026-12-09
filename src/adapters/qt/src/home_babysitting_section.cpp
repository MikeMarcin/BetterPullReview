// RFC-BPR-0138 as amended by the owner on 2026-12-08 ([[BPR-2553]]). Home's
// Babysitting section in its compact form, its activity log and Babysitting
// Options. Presentation only: the window builds the lines from the core's
// babysitting state and Home's queue.
#include "bpr/qt/home_babysitting_section.hpp"

#include "bpr/qt/quiet_tool_button.hpp"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialogButtonBox>
#include <QEvent>
#include <QFont>
#include <QFormLayout>
#include <QGridLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMenu>
#include <QPalette>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <string_view>
#include <utility>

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
		LineOptions = LineMenu->addAction(QStringLiteral("Babysitting Options\u2026"));
		LineOptions->setObjectName(QStringLiteral("homeBabysatLineOptions"));
		LineLog = LineMenu->addAction(QStringLiteral("Babysitting Log"));
		LineLog->setObjectName(QStringLiteral("homeBabysatLineLog"));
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
		LineOptions->setEnabled(!Lines[aLine].Ended && static_cast<bool>(OptionsDispatch));
		LineLog->setEnabled(static_cast<bool>(LogDispatch));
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
			chain.push_back(widgets.Log);
		}
		return chain;
	}

	void home_babysitting_section::rebuild()
	{
		for (auto& widgets : Widgets) {
			for (QWidget* const widget : { static_cast<QWidget*>(widgets.Dot), static_cast<QWidget*>(widgets.Open), static_cast<QWidget*>(widgets.Move),
										   static_cast<QWidget*>(widgets.Note), static_cast<QWidget*>(widgets.When), static_cast<QWidget*>(widgets.Log) }) {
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
			widgets.Dot->setFixedWidth(10);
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

			Grid->addWidget(widgets.Dot, row, 0);
			Grid->addWidget(widgets.Open, row, 1);
			Grid->addWidget(widgets.Move, row, 2);
			Grid->addWidget(widgets.Note, row, 3);
			Grid->addWidget(widgets.When, row, 4);
			Grid->addWidget(widgets.Log, row, 5);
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
		column->addWidget(Entries, 1);
		auto* const buttons = new QDialogButtonBox{ QDialogButtonBox::Close, this };
		connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::close);
		column->addWidget(buttons);
		// The table opens without the keyboard, so no cell wears a focus frame
		// no pointer put there; Tab still reaches it.
		buttons->button(QDialogButtonBox::Close)->setFocus();
		resize(520, 460);
	}

	void babysitting_log_dialog::present(const core::babysat_pull_request& aPullRequest, const QString& aHeading, const std::optional<std::int64_t> aLastLooked)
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
			auto* const when    = cell(row, 0, clock_time(entry->At), role);
			auto* const message = cell(row, 1, (kind.isEmpty() ? QString{ } : kind + QStringLiteral(": ")) + text(entry->Text), role);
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
		show();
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

	auto babysitting_log_dialog::heading() const noexcept -> QLabel*
	{
		return Heading;
	}

	babysitting_options_form::babysitting_options_form(QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("babysittingOptionsForm"));
		auto* const form = new QFormLayout{ this };
		form->setContentsMargins(0, 0, 0, 0);
		RaiseReady = new QCheckBox{ QStringLiteral("Tell me when it is ready to merge"), this };
		RaiseReady->setObjectName(QStringLiteral("babysittingRaiseReady"));
		RaiseReady->setToolTip(QStringLiteral("Approved, required checks passed and mergeable. Never told while auto-merge is on."));
		RaiseStillWaiting = new QCheckBox{ QStringLiteral("Tell me when reviewers have not answered"), this };
		RaiseStillWaiting->setObjectName(QStringLiteral("babysittingRaiseStillWaiting"));
		WaitDays = new QSpinBox{ this };
		WaitDays->setObjectName(QStringLiteral("babysittingWaitDays"));
		WaitDays->setRange(1, 30);
		WaitDays->setSuffix(QStringLiteral(" days"));
		WaitDays->setAccessibleName(QStringLiteral("Waiting time"));
		form->addRow(RaiseReady);
		form->addRow(RaiseStillWaiting);
		form->addRow(QStringLiteral("After waiting"), WaitDays);
		const auto changed = [this] {
			WaitDays->setEnabled(RaiseStillWaiting->isChecked());
			if (!Setting && Observer) {
				Observer();
			}
		};
		connect(RaiseReady, &QCheckBox::toggled, this, changed);
		connect(RaiseStillWaiting, &QCheckBox::toggled, this, changed);
		connect(WaitDays, &QSpinBox::valueChanged, this, changed);
		set_options({ });
	}

	void babysitting_options_form::set_options(const core::babysat_options& aOptions)
	{
		Setting = true;
		RaiseReady->setChecked(aOptions.RaiseReady);
		RaiseStillWaiting->setChecked(aOptions.RaiseStillWaiting);
		WaitDays->setValue(static_cast<int>(std::clamp<std::int64_t>((aOptions.WaitSeconds + seconds_per_day - 1) / seconds_per_day, 1, 30)));
		WaitDays->setEnabled(aOptions.RaiseStillWaiting);
		Setting = false;
	}

	auto babysitting_options_form::options() const -> core::babysat_options
	{
		return { .RaiseReady = RaiseReady->isChecked(), .RaiseStillWaiting = RaiseStillWaiting->isChecked(), .WaitSeconds = static_cast<std::int64_t>(WaitDays->value()) * seconds_per_day };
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

	babysitting_options_dialog::babysitting_options_dialog(QWidget* const aParent)
		: QDialog{ aParent }
	{
		setObjectName(QStringLiteral("babysittingOptionsDialog"));
		setWindowTitle(QStringLiteral("Babysitting Options"));
		auto* const column = new QVBoxLayout{ this };
		Heading            = new QLabel{ this };
		Heading->setWordWrap(true);
		Heading->setTextFormat(Qt::PlainText);
		column->addWidget(Heading);
		auto* const always = new QLabel{ QStringLiteral("A failed required check, a conflict, a review that asks for changes and a pull request that cannot be read are always told."), this };
		always->setWordWrap(true);
		always->setForegroundRole(QPalette::PlaceholderText);
		column->addWidget(always);
		Form = new babysitting_options_form{ this };
		column->addWidget(Form);
		// RFC-BPR-0139 ([[BPR-2555]], [[BPR-2556]]). The two acts, off until
		// turned on here; each says what turning it on allows.
		auto* const acts = new QFormLayout{ };
		acts->setContentsMargins(0, 8, 0, 0);
		Rerun = new QComboBox{ this };
		Rerun->setObjectName(QStringLiteral("babysittingRerun"));
		Rerun->setAccessibleName(QStringLiteral("Rerun checks"));
		for (const auto value : { core::babysat_rerun::never, core::babysat_rerun::did_not_finish, core::babysat_rerun::any_failed }) {
			const auto words = core::label(value);
			Rerun->addItem(QString::fromUtf8(words.data(), static_cast<qsizetype>(words.size())), static_cast<int>(value));
		}
		acts->addRow(QStringLiteral("Rerun checks"), Rerun);
		RerunGrant = new QLabel{ this };
		RerunGrant->setObjectName(QStringLiteral("babysittingRerunGrant"));
		RerunGrant->setWordWrap(true);
		RerunGrant->setTextFormat(Qt::PlainText);
		RerunGrant->setForegroundRole(QPalette::PlaceholderText);
		acts->addRow(RerunGrant);
		MergeBase = new QCheckBox{ QStringLiteral("Merge the base in"), this };
		MergeBase->setObjectName(QStringLiteral("babysittingMergeBase"));
		acts->addRow(MergeBase);
		MergeGrant = new QLabel{ this };
		MergeGrant->setObjectName(QStringLiteral("babysittingMergeGrant"));
		MergeGrant->setWordWrap(true);
		MergeGrant->setTextFormat(Qt::PlainText);
		MergeGrant->setForegroundRole(QPalette::PlaceholderText);
		acts->addRow(MergeGrant);
		column->addLayout(acts);
		connect(Rerun, &QComboBox::currentIndexChanged, this, [this] { show_grants(); });
		connect(MergeBase, &QCheckBox::toggled, this, [this] { show_grants(); });
		auto* const buttons = new QDialogButtonBox{ QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this };
		buttons->button(QDialogButtonBox::Ok)->setObjectName(QStringLiteral("babysittingOptionsOk"));
		connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
		connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
		column->addWidget(buttons);
	}

	void babysitting_options_dialog::present(const core::pull_request_ref& aRef, const QString& aHeading, const core::babysat_options& aOptions, const QString& aBase)
	{
		Ref  = aRef;
		Base = aBase;
		Heading->setText(aHeading);
		Form->set_options(aOptions);
		Rerun->setCurrentIndex(std::max(0, Rerun->findData(static_cast<int>(aOptions.Rerun))));
		MergeBase->setChecked(aOptions.MergeBase);
		show_grants();
		open();
	}

	void babysitting_options_dialog::show_grants()
	{
		const auto rerun = static_cast<core::babysat_rerun>(Rerun->currentData().toInt());
		RerunGrant->setText(QString::fromStdString(core::babysat_grant_words(rerun)));
		RerunGrant->setVisible(rerun != core::babysat_rerun::never);
		MergeGrant->setText(QString::fromStdString(core::babysat_merge_grant_words(Base.isEmpty() ? std::string{ "the base" } : Base.toStdString())));
		MergeGrant->setVisible(MergeBase->isChecked());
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
} // namespace bpr::qt
