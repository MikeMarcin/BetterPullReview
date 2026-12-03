#include "bpr/qt/agent_run_settings_picker.hpp"

#include "bpr/core/agent_grant.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_setup_view.hpp"

#include <QAction>
#include <QActionGroup>
#include <QComboBox>
#include <QEnterEvent>
#include <QEvent>
#include <QInputDialog>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPushButton>
#include <QStyleOptionToolButton>
#include <QStylePainter>
#include <QTimer>

#include <algorithm>
#include <array>

namespace bpr::qt {
	namespace {
		[[nodiscard]] auto mixed(const QColor& aFrom, const QColor& aTo, const qreal aShare) -> QColor
		{
			const auto keep = 1.0 - aShare;
			return QColor::fromRgbF(static_cast<float>(aFrom.redF() * keep + aTo.redF() * aShare), static_cast<float>(aFrom.greenF() * keep + aTo.greenF() * aShare),
									static_cast<float>(aFrom.blueF() * keep + aTo.blueF() * aShare));
		}
	}

	agent_run_settings_source::agent_run_settings_source(agent_launch_panel& aLaunch)
		: Launch{ &aLaunch }
	{
		// The choice is the launch panel's; every picker follows it.
		QObject::connect(aLaunch.profile_selector(), &QComboBox::currentIndexChanged, &Context, [this] { refresh(); });
	}

	void agent_run_settings_source::present(std::vector<agent_run_settings> aSettings)
	{
		Shown = std::move(aSettings);
		refresh();
	}

	void agent_run_settings_source::report_model(const std::uint64_t aProfile, QString aModel)
	{
		ReportedModels[aProfile] = std::move(aModel);
		refresh();
	}

	auto agent_run_settings_source::current() const -> const agent_run_settings*
	{
		if (!Launch) {
			return nullptr;
		}
		const auto profile = Launch->selected_profile();
		if (!profile) {
			return nullptr;
		}
		const auto found = std::ranges::find_if(Shown, [&profile](const agent_run_settings& aSettings) { return aSettings.Profile == profile->value(); });
		return found == Shown.end() ? nullptr : &*found;
	}

	auto agent_run_settings_source::reported(const std::uint64_t aProfile) const -> QString
	{
		const auto found = ReportedModels.find(aProfile);
		return found == ReportedModels.end() ? QString{ } : found->second;
	}

	auto agent_run_settings_source::unavailable_name() const -> QString { return Launch ? Launch->unavailable_agent_name() : QString{ }; }

	void agent_run_settings_source::refresh()
	{
		for (auto* const picker : Pickers) {
			picker->present();
		}
	}

	void agent_run_settings_source::attach(agent_run_settings_picker* aPicker) { Pickers.push_back(aPicker); }
	void agent_run_settings_source::detach(agent_run_settings_picker* aPicker) { std::erase(Pickers, aPicker); }

	agent_run_settings_picker::agent_run_settings_picker(std::shared_ptr<agent_run_settings_source> aSource, QWidget* aParent)
		: QToolButton{ aParent }
		, Source{ std::move(aSource) }
	{
		setObjectName(QStringLiteral("agentRunSettings"));
		setAccessibleName(tr("Agent, model and effort"));
		setAutoRaise(true);
		setPopupMode(QToolButton::InstantPopup);
		setMenu(new QMenu{ this });
		setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
		connect(menu(), &QMenu::aboutToShow, this, [this] {
			// Claude's effort list is still fetched on demand.
			if (const auto* const settings = Source->current();
				settings != nullptr && settings->Listing == agent_model_listing::not_offered && Source->Catalog) {
				Source->Catalog(settings->Profile);
			}
			present();
		});
		connect(menu(), &QMenu::aboutToHide, this, [this] {
			update();
			if (MenuStale) {
				QTimer::singleShot(0, this, [this] { present(); });
			}
		});
		Source->attach(this);
		present();
	}

	agent_run_settings_picker::~agent_run_settings_picker() { Source->detach(this); }

	void agent_run_settings_picker::choose(const std::uint64_t aProfile)
	{
		if (Source->Choose) {
			static_cast<void>(Source->Choose(aProfile));
		}
	}

	void agent_run_settings_picker::set_attention(const QString& aNeed, const bool aFailed)
	{
		if (Attention == aNeed && AttentionFailed == aFailed) {
			return;
		}
		Attention       = aNeed;
		AttentionFailed = aFailed && !aNeed.isEmpty();
		present();
	}

	void agent_run_settings_picker::fit()
	{
		// [[BPR-1924]]. The whole words always: a narrow field gives the
		// picker a row of its own rather than an icon. The tooltip leads with
		// them, for the rare row narrower still.
		setText(Full);
		setToolTip(tr("Choose the agent and model: %1").arg(Full) + (Tip.isEmpty() ? QString{ } : QStringLiteral("\n") + Tip));
		updateGeometry();
		update();
	}

	void agent_run_settings_picker::present()
	{
		const auto* const settings = Source->current();
		if (settings == nullptr && !Source->unavailable_name().isEmpty()) {
			present_unavailable();
			return;
		}
		setVisible(settings != nullptr);
		if (settings == nullptr) {
			return;
		}
		// Short enough for the field's row: the model, or "Default model",
		// and the effort when one is chosen.
		// Owner look v004: a model by its name and version. The agent's own
		// default is named by what it last reported running, when it did.
		const auto reported = Source->reported(settings->Profile);
		const auto ranAs    = reported.isEmpty() ? QString{ } : agent_model_display_name(reported);
		const auto model    = settings->Model.empty() ? tr("default model") : agent_model_display_name(QString::fromStdString(settings->Model));
		auto       shown    = !settings->Model.empty() ? model : ranAs.isEmpty() ? tr("Default model")
																				 : ranAs;
		if (!settings->Effort.empty()) {
			shown += QStringLiteral(" · ") + tr("%1 effort").arg(QString::fromStdString(settings->Effort));
		}
		// Owner amendment 2026-10-23: agent · model · effort.
		Full = settings->Agent + QStringLiteral(" · ") + (!(settings->ModelChoosable || settings->EffortChoosable) ? tr("its own model") : shown);
		if (!Attention.isEmpty()) {
			Full = settings->Agent + QStringLiteral(" · ") + Attention;
		}
		setProperty("agentRunSettingsText", Full);
		// The whole words, shortened when the row is narrow.
		setAccessibleName(tr("Agent, model and effort: %1").arg(Full));
		// Owner look e97c6a3d: "Claude Code runs the program setup found" said
		// nothing; only a program of the reviewer's own choosing is named.
		auto       tip  = settings->Program.isEmpty() ? QString{ } : tr("%1 runs %2").arg(settings->Agent, settings->Program);
		const auto line = [&tip](const QString& aText) { tip += (tip.isEmpty() ? QString{ } : QStringLiteral("\n")) + aText; };
		if (settings->ModelChoosable) {
			line(settings->Model.empty() ? tr("Model: the agent's own default") : tr("Model: %1").arg(model));
		}
		if (settings->EffortChoosable) {
			line(settings->Effort.empty() ? tr("Effort: the agent's own default") : tr("Effort: %1").arg(QString::fromStdString(settings->Effort)));
		}
		if (settings->McpOn) {
			line(tr("MCP servers: on, from the agent's own configuration"));
		}
		if (settings->WebSearchApplies) {
			switch (settings->WebSearch) {
			case core::agent_web_search::off:         line(tr("Web search: off")); break;
			case core::agent_web_search::search_only: line(tr("Web search: search only")); break;
			case core::agent_web_search::own:         line(tr("Web search: the agent's own settings decide")); break;
			}
		}
		if (!settings->Note.isEmpty()) {
			line(settings->Note);
		}
		if (!ranAs.isEmpty()) {
			line(tr("Last answer ran %1 (%2)").arg(ranAs, reported));
		}
		Tip = tip;
		fit();
		auto* const choices = menu();
		// A menu open now is rebuilt once it closes, never under the pointer.
		if (choices->isVisible()) {
			MenuStale = true;
			return;
		}
		MenuStale = false;
		// `clear` keeps the Model and Effort menus it made; each rebuild
		// makes its own, so the old ones go.
		for (auto* const submenu : choices->findChildren<QMenu*>(Qt::FindDirectChildrenOnly)) {
			submenu->deleteLater();
		}
		choices->clear();
		// Every agent added, one press away; each keeps its own conversation
		// about this pull request (owner decision 2026-10-23).
		auto* const agents = new QActionGroup{ choices };
		for (const auto& offered : Source->shown()) {
			auto* const item = choices->addAction(offered.Agent);
			item->setObjectName(QStringLiteral("agentRunSettingsAgent"));
			item->setCheckable(true);
			item->setChecked(offered.Profile == settings->Profile);
			agents->addAction(item);
			connect(item, &QAction::triggered, this, [this, profile = offered.Profile] { choose(profile); });
		}
		choices->addSeparator();
		// Owner look e97c6a3d: no explainer lines in the menu; what an item
		// means is its tooltip.
		choices->setToolTipsVisible(true);
		const auto profile = settings->Profile;
		const auto apply   = [this, profile](std::optional<std::string> aModel, std::optional<std::string> aEffort) {
			if (Source->Dispatch && !Source->Dispatch(profile, std::move(aModel), std::move(aEffort)) && Source->Refused) {
				Source->Refused(tr("The agent doesn't take that setting."));
			}
		};
		if (settings->ModelChoosable) {
			auto* const models = choices->addMenu(tr("Model"));
			models->setObjectName(QStringLiteral("agentRunSettingsModels"));
			models->menuAction()->setToolTip(settings->ModelHint);
			auto* const group = new QActionGroup{ models };
			const auto  add   = [&](const std::string& aValue, const QString& aLabel) {
				auto* const action = models->addAction(aLabel);
				action->setCheckable(true);
				action->setChecked(settings->Model == aValue);
				group->addAction(action);
				connect(action, &QAction::triggered, this, [apply, aValue] { apply(aValue, std::nullopt); });
			};
			add({ }, ranAs.isEmpty() ? tr("Default (the agent's own setting)") : tr("Default (the agent's own; last ran %1)").arg(ranAs));
			if (settings->Listing == agent_model_listing::asking) {
				models->addAction(tr("Asking %1 for its models…").arg(settings->Agent))->setEnabled(false);
			} else if (settings->Listing == agent_model_listing::failed) {
				models->addAction(tr("%1 did not list its models.").arg(settings->Agent))->setEnabled(false);
				const auto retry = [this, profile] {
					if (Source->Catalog) {
						Source->Catalog(profile);
					}
				};
				models->setToolTipsVisible(true);
				auto* const again = models->addAction(tr("Ask again"));
				again->setToolTip(tr("Model requests can be retried one minute after a failure."));
				connect(again, &QAction::triggered, this, retry);
				// Keep this opening's failure and Other… available while the
				// host starts any eligible retry.
				connect(models, &QMenu::aboutToShow, this, [this, retry] { QTimer::singleShot(0, this, retry); });
			}
			for (const auto& [value, label] : settings->Models) {
				add(value, label);
			}
			const auto known = settings->Model.empty() || std::ranges::any_of(settings->Models, [&settings](const auto& aModel) { return aModel.first == settings->Model; });
			if (!known) {
				add(settings->Model, agent_model_display_name(QString::fromStdString(settings->Model)));
			}
			connect(models->addAction(tr("Other…")), &QAction::triggered, this, [this, apply, current = settings->Model] {
				auto       accepted = false;
				const auto name     = QInputDialog::getText(this, tr("Model"), tr("The model's name, as the agent's --model takes it:"), QLineEdit::Normal, QString::fromStdString(current), &accepted).trimmed();
				if (accepted) {
					apply(name.toStdString(), std::nullopt);
				}
			});
		}
		if (settings->EffortChoosable) {
			auto* const efforts = choices->addMenu(tr("Effort"));
			efforts->setObjectName(QStringLiteral("agentRunSettingsEfforts"));
			efforts->menuAction()->setToolTip(settings->EffortHint);
			auto* const group = new QActionGroup{ efforts };
			const auto  add   = [&](const std::string& aValue, const QString& aLabel) {
				auto* const action = efforts->addAction(aLabel);
				action->setCheckable(true);
				action->setChecked(settings->Effort == aValue);
				group->addAction(action);
				connect(action, &QAction::triggered, this, [apply, aValue] { apply(std::nullopt, aValue); });
			};
			add({ }, tr("Default (the agent's own setting)"));
			for (const auto& level : settings->Efforts) {
				add(level, QString::fromStdString(level));
			}
		}
		// [[BPR-2007]], [[BPR-2008]], RFC-BPR-0104 as amended 2026-11-11 (owner
		// look e97c6a3d). Two toggles for this pull request; each says in its
		// tooltip what it allows, who enforces it, or why it is unavailable.
		if (settings->GrantApplies) {
			choices->addSeparator();
			const auto toggle = [&](const QString& aText, const QString& aName, const bool aOn, const bool aEnabled, const QString& aTip) {
				auto* const action = choices->addAction(aText);
				action->setObjectName(aName);
				action->setCheckable(true);
				action->setChecked(aOn);
				action->setEnabled(aEnabled);
				action->setToolTip(aTip);
				action->setStatusTip(aTip);
				return action;
			};
			auto* const scratch = toggle(settings->ScratchText, QStringLiteral("agentRunSettingsScratch"), settings->ScratchOn, settings->ScratchEnabled, settings->ScratchTip);
			connect(scratch, &QAction::triggered, this, [this, profile](const bool aOn) {
				if (Source->ToggleScratch) {
					Source->ToggleScratch(profile, aOn);
				}
			});
			auto* const builds = toggle(tr("Allow build and run tests"), QStringLiteral("agentRunSettingsBuilds"), settings->BuildsOn, settings->BuildsEnabled, settings->BuildsTip);
			connect(builds, &QAction::triggered, this, [this, profile](const bool aOn) {
				if (Source->ToggleBuilds) {
					Source->ToggleBuilds(profile, aOn);
				}
			});
			if (settings->ScratchOpenable) {
				auto* const open = choices->addAction(tr("Open scratch folder"));
				open->setObjectName(QStringLiteral("agentRunSettingsOpenScratch"));
				connect(open, &QAction::triggered, this, [this, profile] {
					if (Source->OpenScratch) {
						Source->OpenScratch(profile);
					}
				});
			}
		}
		choices->addSeparator();
		// Owner look v006 ("This model picker dropdown should have a link to
		// open the agent settings page").
		auto* const open = choices->addAction(tr("Agent settings…"));
		open->setObjectName(QStringLiteral("agentRunSettingsOpenSettings"));
		connect(open, &QAction::triggered, this, [this] {
			if (Source->Setup) {
				Source->Setup();
			}
		});
	}

	auto make_build_question(QWidget* const aParent) -> std::unique_ptr<QMessageBox>
	{
		const auto question = core::agent_build_question;
		auto       box      = std::make_unique<QMessageBox>(QMessageBox::Question, QObject::tr("Build and run tests"), QString::fromUtf8(question.data(), static_cast<qsizetype>(question.size())), QMessageBox::NoButton, aParent);
		box->setObjectName(QStringLiteral("agentBuildQuestion"));
		box->setInformativeText(QObject::tr("Declining leaves the agent reading and writing scripts in its scratch folder. Agent settings turn building off for an agent."));
		auto* const allow = box->addButton(QObject::tr("Allow for this pull request"), QMessageBox::AcceptRole);
		allow->setObjectName(QStringLiteral("agentBuildAllow"));
		auto* const decline = box->addButton(QObject::tr("Don't allow"), QMessageBox::RejectRole);
		decline->setObjectName(QStringLiteral("agentBuildDecline"));
		box->setDefaultButton(decline);
		return box;
	}

	auto ask_build_question(QWidget* const aParent) -> std::optional<bool>
	{
		const auto box = make_build_question(aParent);
		box->exec();
		const auto* const clicked = box->clickedButton();
		if (clicked == nullptr) {
			return std::nullopt;
		}
		return clicked->objectName() == QStringLiteral("agentBuildAllow");
	}

	void agent_run_settings_picker::present_unavailable()
	{
		// [[BPR-1823]], owner ruling 2026-10-29. The chosen agent went (removed
		// in Settings, or not allowed here) and none was put in its place: the
		// pill says so, state first so a narrow pill keeps it, and its menu is
		// where another is chosen.
		const auto name = Source->unavailable_name();
		Full            = tr("Unavailable: %1").arg(name);
		setVisible(true);
		setProperty("agentRunSettingsText", Full);
		setAccessibleName(tr("Agent: %1 is unavailable. Choose an agent.").arg(name));
		Tip = tr("%1 isn't in your agents, or this pull request's server doesn't allow it. Nothing is sent until you choose an agent.").arg(name);
		fit();
		auto* const choices = menu();
		if (choices->isVisible()) {
			MenuStale = true;
			return;
		}
		MenuStale = false;
		for (auto* const submenu : choices->findChildren<QMenu*>(Qt::FindDirectChildrenOnly)) {
			submenu->deleteLater();
		}
		choices->clear();
		choices->addAction(tr("%1 isn't available. Choose an agent:").arg(name))->setEnabled(false);
		for (const auto& offered : Source->shown()) {
			auto* const item = choices->addAction(offered.Agent);
			item->setObjectName(QStringLiteral("agentRunSettingsAgent"));
			connect(item, &QAction::triggered, this, [this, profile = offered.Profile] { choose(profile); });
		}
		choices->addSeparator();
		auto* const open = choices->addAction(tr("Agent settings…"));
		open->setObjectName(QStringLiteral("agentRunSettingsOpenSettings"));
		connect(open, &QAction::triggered, this, [this] {
			if (Source->Setup) {
				Source->Setup();
			}
		});
	}

	/// Owner look v003: a word that may shorten, but never below a few
	/// letters, so a narrow row keeps every other control whole.
	auto agent_run_settings_picker::minimumSizeHint() const -> QSize
	{
		return { std::min(sizeHint().width(), fontMetrics().horizontalAdvance(QStringLiteral("Mmmm…")) + chrome_width), sizeHint().height() };
	}

	auto agent_run_settings_picker::sizeHint() const -> QSize
	{
		const auto hint = QToolButton::sizeHint();
		return { fontMetrics().horizontalAdvance(text()) + chrome_width + 2, std::max(hint.height(), fontMetrics().height() + 10) };
	}

	/// [[BPR-1924]], owner look on BPR-1914 v004 ("this box around the model
	/// picker looks more like a text entry field than a dropdown/picker"). A
	/// filled pill with the up-and-down chevron the scope menu beside it
	/// carries, so the two pickers in the row read as one kind of control
	/// and neither as a place to type. It deepens under the pointer and
	/// deeper again while pressed or open, and shows the keyboard focus as a
	/// ring in the highlight. Every colour comes from the palette.
	void agent_run_settings_picker::paintEvent(QPaintEvent* /*aEvent*/)
	{
		auto       painter = QPainter{ this };
		const auto group   = isEnabled() ? QPalette::Active : QPalette::Disabled;
		const auto ink     = palette().color(group, QPalette::WindowText);
		const auto base    = palette().color(QPalette::Active, QPalette::Base);
		const auto open    = isDown() || (menu() != nullptr && menu()->isVisible());
		painter.setRenderHint(QPainter::Antialiasing, true);
		painter.setPen(Qt::NoPen);
		painter.setBrush(mixed(base, ink, open ? 0.26 : underMouse() ? 0.18
																	 : 0.11));
		const auto box = QRectF{ rect() }.adjusted(1.0, 1.5, -1.0, -1.5);
		painter.drawRoundedRect(box, box.height() / 2.0, box.height() / 2.0);
		if (hasFocus()) {
			painter.setBrush(Qt::NoBrush);
			painter.setPen(QPen{ palette().color(QPalette::Active, QPalette::Highlight), 1.5 });
			painter.drawRoundedRect(box, box.height() / 2.0, box.height() / 2.0);
		}
		// The chevron: two strokes meeting above the middle and two below.
		const auto quiet  = underMouse() || open ? ink : mixed(base, ink, 0.7);
		const auto middle = QPointF{ width() - chevron_right - chevron_width / 2.0, height() / 2.0 };
		const auto half   = chevron_width / 2.0;
		painter.setPen(QPen{ quiet, 1.4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin });
		painter.drawPolyline(std::array{ middle + QPointF{ -half, -1.5 }, middle + QPointF{ 0.0, -1.5 - half }, middle + QPointF{ half, -1.5 } }.data(), 3);
		painter.drawPolyline(std::array{ middle + QPointF{ -half, 1.5 }, middle + QPointF{ 0.0, 1.5 + half }, middle + QPointF{ half, 1.5 } }.data(), 3);
		// [[BPR-2051]]. Setup missing: an outline and the words in the failed
		// check's colour, so the colour is never the only sign (the words
		// say what is missing).
		auto wordsInk = ink;
		if (!Attention.isEmpty()) {
			// Owner note "Why is it red?": an agent not yet checked needs a
			// step, not a repair; the quiet ink says so, and only a failed
			// check takes the failed check's colour.
			wordsInk = AttentionFailed ? setup_failed_colour(palette()) : mixed(base, ink, 0.72);
			painter.setBrush(Qt::NoBrush);
			painter.setPen(QPen{ wordsInk, 1.0, AttentionFailed ? Qt::SolidLine : Qt::DashLine });
			painter.drawRoundedRect(box, box.height() / 2.0, box.height() / 2.0);
		}
		painter.setPen(wordsInk);
		const auto words = rect().adjusted(text_left, 0, -(chrome_width - text_left), 0);
		painter.drawText(words, Qt::AlignVCenter | Qt::AlignLeft, fontMetrics().elidedText(text(), Qt::ElideRight, std::max(0, words.width())));
	}

	void agent_run_settings_picker::enterEvent(QEnterEvent* aEvent)
	{
		QToolButton::enterEvent(aEvent);
		update();
	}

	void agent_run_settings_picker::leaveEvent(QEvent* aEvent)
	{
		QToolButton::leaveEvent(aEvent);
		update();
	}

}
