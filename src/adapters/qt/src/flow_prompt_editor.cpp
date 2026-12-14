#include "bpr/qt/flow_prompt_editor.hpp"

#include "bpr/core/prompt_results.hpp"
#include "bpr/core/prompt_text_revision.hpp"

#include "bpr/core/review_skill.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/skill_completer.hpp"

#include "bpr/core/prompt_features.hpp"

#include <QApplication>
#include <QButtonGroup>
#include <QEvent>
#include <QFontDatabase>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStyledItemDelegate>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <array>

namespace bpr::qt {
	namespace {
		[[nodiscard]] auto text_of(const std::string_view aText) -> QString { return QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size())); }

		[[nodiscard]] auto make_label(QWidget* aParent, const QString& aName, const bool aWrap = true) -> QLabel*
		{
			auto* const label = new QLabel{ aParent };
			label->setObjectName(aName);
			label->setTextFormat(Qt::PlainText);
			label->setWordWrap(aWrap);
			return label;
		}

		[[nodiscard]] auto feature_at(const std::size_t aIndex) -> core::writing_hook
		{
			return aIndex == core::flow_prompt_count ? core::writing_hook::writing_style : core::writing_hook::comment_labels;
		}
		[[nodiscard]] auto id_at(const std::size_t aIndex) -> std::string_view
		{
			return aIndex < core::flow_prompt_count ? core::flow_definitions()[aIndex].Id : application::writing_hook_purpose(feature_at(aIndex));
		}
		[[nodiscard]] auto name_at(const std::size_t aIndex) -> QString
		{
			if (aIndex < core::flow_prompt_count) {
				return text_of(core::flow_definitions()[aIndex].Name);
			}
			return aIndex == core::flow_prompt_count ? QObject::tr("Writing style") : QObject::tr("Comment labels");
		}
		[[nodiscard]] auto bound(const std::size_t aIndex) -> std::size_t
		{
			return id_at(aIndex) == "flow.agent-tab.question" ? core::maximum_review_skill_bytes : core::maximum_writing_instruction_bytes;
		}
	}
	flow_prompt_editor::flow_prompt_editor(QWidget* aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("flowPromptEditor"));
		auto* const page = new QVBoxLayout{ this };
		page->setContentsMargins(0, 0, 0, 0);
		page->setSpacing(6);
		Title = make_label(this, QStringLiteral("writingHookTitle"));
		page->addWidget(Title);
		Purpose = make_label(this, QStringLiteral("writingHookPurpose"));
		page->addWidget(Purpose);
		// [[BPR-2223]], RFC-BPR-0129 (owner, Q3). A shipped flow prompt's
		// Result is fixed, because its flow reads that answer: shown, not
		// chosen.
		ResultLine = make_label(this, QStringLiteral("writingHookResult"));
		ResultLine->setTextFormat(Qt::PlainText);
		page->addWidget(ResultLine);
		Scope = make_label(this, QStringLiteral("writingHookScope"));
		page->addWidget(Scope);
		// Edit or Preview, and whether this prompt is the built-in one.
		auto* const modeRow = new QHBoxLayout{ };
		EditMode            = new quiet_push_button{ tr("Edit"), this };
		EditMode->setObjectName(QStringLiteral("writingHookEditMode"));
		EditMode->setCheckable(true);
		EditMode->setChecked(true);
		PreviewMode = new quiet_push_button{ tr("Preview"), this };
		PreviewMode->setObjectName(QStringLiteral("writingHookPreviewMode"));
		PreviewMode->setCheckable(true);
		PreviewMode->setToolTip(tr("What a run receives, with the skills it names brought in"));
		auto* const modes = new QButtonGroup{ this };
		modes->setExclusive(true);
		modes->addButton(EditMode);
		modes->addButton(PreviewMode);
		modeRow->addWidget(EditMode);
		modeRow->addWidget(PreviewMode);
		Compare = new quiet_push_button{ tr("Compare"), this };
		Compare->setObjectName(QStringLiteral("writingHookCompare"));
		Compare->setCheckable(true);
		modes->addButton(Compare);
		modeRow->addWidget(Compare);
		connect(Compare, &QPushButton::clicked, this, &flow_prompt_editor::compare_text);
		modeRow->addStretch(1);
		Badge = make_label(this, QStringLiteral("writingHookBadge"), false);
		modeRow->addWidget(Badge);
		page->addLayout(modeRow);

		Views        = new QStackedWidget{ this };
		Instructions = new QPlainTextEdit{ Views };
		Instructions->setObjectName(QStringLiteral("writingHookInstructions"));
		Instructions->setAccessibleName(tr("Prompt text"));
		Instructions->setLineWrapMode(QPlainTextEdit::WidgetWidth);
		Instructions->setMinimumHeight(170);
		Instructions->setTabChangesFocus(true);
		Views->addWidget(Instructions);
		Preview = new QPlainTextEdit{ Views };
		Preview->setObjectName(QStringLiteral("writingHookPreview"));
		Preview->setAccessibleName(tr("What the run receives"));
		Preview->setReadOnly(true);
		Preview->setLineWrapMode(QPlainTextEdit::WidgetWidth);
		Preview->setMinimumHeight(170);
		Views->addWidget(Preview);
		Comparison       = new QWidget{ Views };
		auto* const pair = new QVBoxLayout{ Comparison };
		pair->setContentsMargins(0, 0, 0, 0);
		const auto copy = [&](const QString& aName, const QString& aLabel) {
			auto* const label = make_label(Comparison, aName + QStringLiteral("Label"));
			label->setText(aLabel);
			pair->addWidget(label);
			auto* const edit = new QPlainTextEdit{ Comparison };
			edit->setObjectName(aName);
			edit->setReadOnly(true);
			edit->setTabChangesFocus(true);
			edit->setAccessibleName(aLabel);
			label->setBuddy(edit);
			pair->addWidget(edit, 1);
			return edit;
		};
		SavedCopy   = copy(QStringLiteral("writingHookSavedCopy"), tr("Your saved text"));
		BuiltInCopy = copy(QStringLiteral("writingHookBuiltInCopy"), tr("Current built-in text"));
		Views->addWidget(Comparison);
		page->addWidget(Views, 1);
		Completer = new skill_completer{ Instructions };

		SkillLine = make_label(this, QStringLiteral("writingHookSkills"));
		SkillLine->setForegroundRole(QPalette::PlaceholderText);
		page->addWidget(SkillLine);

		// Two rows: what is unsaved and what to do with it, then what to do
		// with the prompt as saved.
		auto* const editRow = new QHBoxLayout{ };
		SaveState           = make_label(this, QStringLiteral("writingHookSaveState"));
		editRow->addWidget(SaveState, 1);
		Count = make_label(this, QStringLiteral("writingHookCount"), false);
		Count->setForegroundRole(QPalette::PlaceholderText);
		editRow->addWidget(Count, 0, Qt::AlignTop);
		page->addLayout(editRow);
		auto* const buttonRow = new QHBoxLayout{ };
		const auto  quiet     = [&](const QString& aText, const QString& aName) {
			auto* const value = new quiet_push_button{ aText, this };
			value->setObjectName(aName);
			buttonRow->addWidget(value);
			return value;
		};
		ResetButton = quiet(tr("Reset to built-in"), QStringLiteral("writingHookReset"));
		UndoButton  = quiet(tr("Undo reset"), QStringLiteral("writingHookUndo"));
		TestButton  = quiet(tr("Test saved prompt"), QStringLiteral("writingHookTest"));
		buttonRow->addStretch(1);
		page->addLayout(buttonRow);
		DiscardButton = new quiet_push_button{ tr("Discard changes"), this };
		DiscardButton->setObjectName(QStringLiteral("writingHookDiscard"));
		editRow->addWidget(DiscardButton, 0, Qt::AlignTop);
		SaveButton = new QPushButton{ tr("Save"), this };
		SaveButton->setObjectName(QStringLiteral("writingHookSave"));
		editRow->addWidget(SaveButton, 0, Qt::AlignTop);
		Source = make_label(this, QStringLiteral("writingHookSource"));
		Source->setForegroundRole(QPalette::PlaceholderText);
		page->addWidget(Source);
		Status = make_label(this, QStringLiteral("writingHookStatus"));
		Status->setTextInteractionFlags(Qt::TextSelectableByMouse);
		page->addWidget(Status);

		SaveButton->hide();
		DiscardButton->hide();
		AutoSave = new QTimer{ this };
		AutoSave->setInterval(450);
		AutoSave->setSingleShot(true);
		connect(AutoSave, &QTimer::timeout, this, [this] { store(Current); });
		connect(SaveButton, &QPushButton::clicked, this, [this] {
			AutoSave->stop();
			store(Current);
		});
		connect(ResetButton, &QPushButton::clicked, this, [this] {
			AutoSave->stop();
			auto       prior    = Unsaved[Current].value_or(saved_text(Current));
			const auto previous = Submitted[Current];
			const auto builtin  = Current < core::flow_prompt_count ? application::default_flow_prompt(core::flow_definitions()[Current].Key) : application::default_writing_hook(feature_at(Current));
			Submitted[Current]  = std::string{ builtin };
			if (!Save || !Save(selected_id(), { })) {
				Submitted[Current] = previous;
				show_notice("Could not reset this prompt.");
				return;
			}
			Undo             = std::pair{ Current, std::move(prior) };
			Unsaved[Current] = Submitted[Current];
			display();
			if (RowsChanged) {
				RowsChanged();
			}
		});
		connect(UndoButton, &QPushButton::clicked, this, [this] {
			if (!Undo || Undo->first != Current) {
				return;
			}
			Unsaved[Current] = std::move(Undo->second);
			Undo.reset();
			display();
			AutoSave->start();
			if (RowsChanged) {
				RowsChanged();
			}
		});
		connect(DiscardButton, &QPushButton::clicked, this, [this] {
			AutoSave->stop();
			Unsaved[Current] = Submitted[Current];
			display();
			if (RowsChanged) {
				RowsChanged();
			}
		});
		connect(TestButton, &QPushButton::clicked, this, [this] {
			if (const auto hook = selected_hook(); hook && Test && TestButton->isEnabled()) {
				Test(*hook);
			}
		});
		connect(Instructions, &QPlainTextEdit::textChanged, this, [this] {
			if (Loading) {
				return;
			}
			const auto text = Instructions->toPlainText().toStdString();
			if (!Submitted[Current] && text == saved_text(Current)) {
				Unsaved[Current].reset();
			} else {
				Unsaved[Current] = text;
			}
			Undo.reset();
			refresh_state();
			refresh_preview();
			AutoSave->start();
			if (RowsChanged) {
				RowsChanged();
			}
		});
		connect(EditMode, &QPushButton::clicked, this, [this] { show_preview(false); });
		connect(PreviewMode, &QPushButton::clicked, this, [this] { show_preview(true); });
		apply_fonts();
		display();
	}
	void flow_prompt_editor::set_dispatch(save_prompt aSave, std::function<void(core::writing_hook)> aTest)
	{
		Save = std::move(aSave);
		Test = std::move(aTest);
		refresh_state();
	}
	void flow_prompt_editor::store(const std::size_t aIndex)
	{
		if (!Unsaved[aIndex] || !Save) {
			return;
		}
		auto text = *Unsaved[aIndex];
		if (text.empty() && aIndex >= core::flow_prompt_count && feature_at(aIndex) == core::writing_hook::comment_labels) {
			text = core::blank_feature_override;
		}
		if (text.empty() || text.size() > bound(aIndex)) {
			return;
		}
		const auto previous = Submitted[aIndex];
		Submitted[aIndex]   = Unsaved[aIndex];
		if (!Save(id_at(aIndex), std::move(text))) {
			Submitted[aIndex] = previous;
			show_notice("Could not save this prompt. Your edit is still here.");
		}
	}
	auto flow_prompt_editor::selected_hook() const -> std::optional<core::writing_hook>
	{
		if (Current >= core::flow_prompt_count) {
			return feature_at(Current);
		}
		const auto& row = core::flow_definitions()[Current];
		return row.Key == core::flow_prompt::workshop_labels ? std::optional{ core::writing_hook::feedback } : row.Action;
	}
	auto flow_prompt_editor::selected_id() const -> std::string_view { return id_at(Current); }
	auto flow_prompt_editor::unsaved_ids() const -> std::vector<std::string>
	{
		auto result = std::vector<std::string>{ };
		for (std::size_t i = 0; i < count; ++i) {
			if (Unsaved[i]) {
				result.emplace_back(id_at(i));
			}
		}
		return result;
	}
	void flow_prompt_editor::select_hook(const core::writing_hook aHook)
	{
		if (core::feature_hook(aHook)) {
			select_row(static_cast<int>(core::flow_prompt_count) + (aHook == core::writing_hook::comment_labels ? 1 : 0));
		} else if (aHook == core::writing_hook::feedback && LabelHelper == application::review_label_helper::on) {
			select_row(static_cast<int>(core::flow_prompt::workshop_labels));
		} else if (const auto key = core::flow_of_hook(aHook)) {
			select_row(static_cast<int>(*key));
		}
	}
	void flow_prompt_editor::select_row(const int aKey)
	{
		if (aKey < 0 || static_cast<std::size_t>(aKey) >= count || static_cast<std::size_t>(aKey) == Current) {
			return;
		}
		if (AutoSave->isActive()) {
			AutoSave->stop();
			store(Current);
		}
		Current = static_cast<std::size_t>(aKey);
		show_preview(false);
		display();
	}
	void flow_prompt_editor::present(const core::writing_hook_settings& aSettings)
	{
		if (Settings == aSettings) {
			return;
		}
		for (std::size_t index = 0; index < FeatureVersions.size(); ++index) {
			const auto hook = static_cast<std::size_t>(feature_at(core::flow_prompt_count + index));
			if (Settings.Overrides[hook] != aSettings.Overrides[hook]) {
				FeatureVersions[index].reset();
			}
		}
		Settings = aSettings;
		for (std::size_t i = 0; i < count; ++i) {
			if (!Submitted[i] && !Unsaved[i]) {
				continue;
			}
			const auto accepted = saved_text(i);
			if (Submitted[i] && *Submitted[i] == accepted) {
				Submitted[i].reset();
			}
			if (!Submitted[i] && Unsaved[i] && *Unsaved[i] == accepted) {
				Unsaved[i].reset();
			}
		}
		display();
		if (RowsChanged) {
			RowsChanged();
		}
		if (RequestProvenance) {
			RequestProvenance();
		}
	}
	void flow_prompt_editor::set_provenance_request(std::function<void()> aRequest)
	{
		RequestProvenance = std::move(aRequest);
		if (RequestProvenance) {
			RequestProvenance();
		}
	}
	void flow_prompt_editor::showEvent(QShowEvent* const aEvent)
	{
		QWidget::showEvent(aEvent);
		if (RequestProvenance) {
			RequestProvenance();
		}
	}
	void flow_prompt_editor::present_provenance(const core::writing_hook aFeature, const std::string_view aText, std::optional<std::string> aVersion)
	{
		if (!core::feature_hook(aFeature) || Settings.Overrides[static_cast<std::size_t>(aFeature)] != aText) {
			return;
		}
		const auto index = aFeature == core::writing_hook::writing_style ? 0U : 1U;
		if (FeatureVersions[index] == aVersion) {
			return;
		}
		FeatureVersions[index] = std::move(aVersion);
		refresh_state();
		if (RowsChanged) {
			RowsChanged();
		}
	}
	void flow_prompt_editor::present_label_helper(const application::review_label_helper aHelper)
	{
		if (LabelHelper != aHelper) {
			LabelHelper = aHelper;
			if (selected_id() == "flow.workshop" || selected_id() == "flow.workshop.labels") {
				display();
			}
		}
	}
	void flow_prompt_editor::present_skill_agent(const application::skill_preview_agent& aAgent)
	{
		if (SkillAgent == aAgent) {
			return;
		}
		SkillAgent = aAgent;
		refresh_preview();
	}

	void flow_prompt_editor::present_skills(const application::skill_library& aLibrary)
	{
		if (Skills == aLibrary) {
			return;
		}
		Skills = aLibrary;
		Completer->present(Skills.Catalog);
		if (ShareSkills) {
			ShareSkills(Skills);
		}
		refresh_preview();
	}

	void flow_prompt_editor::show_notice(std::string_view aText) { Status->setText(text_of(aText)); }

	void flow_prompt_editor::show_preview(const bool aPreview)
	{
		const auto blocker = QSignalBlocker{ PreviewMode };
		PreviewMode->setChecked(aPreview);
		EditMode->setChecked(!aPreview);
		Views->setCurrentWidget(aPreview ? static_cast<QWidget*>(Preview) : Instructions);
		refresh_preview();
	}

	auto flow_prompt_editor::unsaved_count() const -> std::size_t
	{
		return static_cast<std::size_t>(std::ranges::count_if(Unsaved, [](const std::optional<std::string>& aText) { return aText.has_value(); }));
	}

	auto flow_prompt_editor::preview_text() const -> QString { return Preview->toPlainText(); }

	void flow_prompt_editor::changeEvent(QEvent* const aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (aEvent->type() == QEvent::FontChange || aEvent->type() == QEvent::ApplicationFontChange) {
			apply_fonts();
		}
	}

	void flow_prompt_editor::apply_fonts()
	{
		auto title = QApplication::font(this);
		title.setWeight(QFont::DemiBold);
		title.setPointSizeF(title.pointSizeF() * 1.3);
		Title->setFont(title);
		// Prompts are text an agent reads: a fixed-pitch face keeps lists,
		// indentation and Markdown readable, at the body size.
		auto fixed = QFontDatabase::systemFont(QFontDatabase::FixedFont);
		fixed.setPointSizeF(QApplication::font(this).pointSizeF());
		Instructions->setFont(fixed);
		Preview->setFont(fixed);
		SavedCopy->setFont(fixed);
		BuiltInCopy->setFont(fixed);
	}
	auto flow_prompt_editor::saved_text(const std::size_t aIndex) const -> std::string
	{
		if (aIndex < core::flow_prompt_count) {
			return std::string{ application::effective_flow_prompt(Settings, core::flow_definitions()[aIndex].Key) };
		}
		const auto text = application::effective_writing_hook(Settings, feature_at(aIndex));
		return text == core::blank_feature_override ? std::string{ } : std::string{ text };
	}
	auto flow_prompt_editor::changed(const std::size_t aIndex) const -> bool
	{
		if (aIndex < core::flow_prompt_count) {
			return !Settings.flow(core::flow_definitions()[aIndex].Key).Text.empty();
		}
		return !Settings.Overrides[static_cast<std::size_t>(feature_at(aIndex))].empty();
	}
	auto flow_prompt_editor::outdated(const std::size_t aIndex) const -> bool
	{
		if (!changed(aIndex)) {
			return false;
		}
		if (aIndex < core::flow_prompt_count) {
			const auto key = core::flow_definitions()[aIndex].Key;
			return core::newer_prompt_text(Settings.flow(key).WrittenAgainst, application::flow_version(key));
		}
		const auto& recorded = FeatureVersions[aIndex - core::flow_prompt_count];
		return recorded && core::newer_prompt_text(*recorded, application::writing_hook_version_of(feature_at(aIndex)));
	}

	void flow_prompt_editor::compare_text()
	{
		if (!outdated(Current) || Unsaved[Current]) {
			return;
		}
		const auto builtIn = Current < core::flow_prompt_count ? application::default_flow_prompt(core::flow_definitions()[Current].Key) : application::default_writing_hook(feature_at(Current));
		SavedCopy->setPlainText(text_of(saved_text(Current)));
		SavedCopy->setPlaceholderText(tr("Blank for this profile"));
		SavedCopy->setAccessibleDescription(SavedCopy->toPlainText().isEmpty() ? tr("Blank for this profile") : QString{ });
		BuiltInCopy->setPlainText(text_of(builtIn));
		Views->setCurrentWidget(Comparison);
		SavedCopy->setFocus(Qt::OtherFocusReason);
	}

	auto flow_prompt_editor::library_rows() const -> std::vector<library_row>
	{
		auto rows = std::vector<library_row>{ };
		for (std::size_t index = 0; index < count; ++index) {
			rows.push_back({ .Group = index < core::flow_prompt_count ? tr("Flows") : tr("Features"), .Name = name_at(index), .Usage = text_of(id_at(index)), .Marker = Unsaved[index] ? tr("Unsaved") : outdated(index) ? tr("New version")
								 : changed(index)                                                                                                                                                                        ? tr("Changed")
																																																						 : QString{ },
							 .Key = static_cast<int>(index) });
		}
		return rows;
	}
	void flow_prompt_editor::display()
	{
		Loading = true;
		Title->setText(name_at(Current));
		Purpose->setText(text_of(selected_id()));
		const auto flow = Current < core::flow_prompt_count;
		ResultLine->setVisible(flow);
		Completer->set_result(flow ? std::optional{ core::flow_definitions()[Current].Result } : std::nullopt);
		if (flow) {
			const auto& row   = core::flow_definitions()[Current];
			const auto  label = text_of(core::result_entry(row.Result).Label);
			ResultLine->setText(tr("Result: %1. Fixed for this flow.").arg(label));
			ResultLine->setAccessibleName(tr("Result: %1, fixed, read-only").arg(label));
		}
		const auto labels   = selected_id() == "flow.workshop.labels";
		const auto workshop = labels || selected_id() == "flow.workshop";
		Scope->setVisible(workshop || !flow);
		if (workshop) {
			const auto active = labels == (LabelHelper == application::review_label_helper::on);
			Scope->setText(active ? tr("The comment workshop uses this prompt now.") : labels ? tr("Used when the comment workshop’s label helper is on.")
																							  : tr("Used when the comment workshop’s label helper is off."));
		} else if (!flow) {
			Scope->setText(Current == core::flow_prompt_count ? tr("Sent when an agent writes for a person.") : tr("Sent when an agent writes a comment you can post. Leave blank to turn labels off."));
		}
		const auto text = text_of(Unsaved[Current].value_or(saved_text(Current)));
		if (Instructions->toPlainText() != text) {
			Instructions->setPlainText(text);
		}
		Loading = false;
		Status->clear();
		refresh_state();
		refresh_preview();
	}
	void flow_prompt_editor::refresh_state()
	{
		const auto dirty   = Unsaved[Current].has_value();
		const auto size    = Instructions->toPlainText().toUtf8().size();
		const auto limit   = bound(Current);
		const auto fits    = static_cast<std::size_t>(size) <= limit;
		const auto allowed = fits && (size > 0 || selected_id() == "feature.comment-labels");
		const auto custom  = changed(Current);
		Count->setText(tr("%1 / %2 bytes").arg(size).arg(limit));
		const auto newer = !dirty && outdated(Current);
		Compare->setVisible(newer);
		ResetButton->setText(newer ? tr("Use built-in") : tr("Reset to built-in"));
		if (Views->currentWidget() == Comparison) {
			if (!newer) {
				show_preview(false);
			} else if (SavedCopy->toPlainText() != text_of(saved_text(Current))) {
				SavedCopy->setPlainText(text_of(saved_text(Current)));
			}
		}
		Badge->setText(dirty ? tr("Unsaved") : newer ? tr("New version")
						   : custom                  ? tr("Changed from built-in")
													 : tr("Built-in"));
		SaveState->setText(!fits ? tr("Shorten the text to save it.") : !allowed ? tr("Enter guidance or reset to the built-in prompt.")
							   : dirty                                           ? tr("Not saved yet")
							   : custom && size == 0                             ? tr("Blank for this profile")
							   : custom                                          ? tr("Saved for this profile")
																				 : tr("Using the built-in text"));
		SaveButton->setEnabled(dirty && allowed);
		SaveButton->setVisible(dirty && allowed);
		ResetButton->setEnabled(custom || dirty);
		UndoButton->setVisible(Undo && Undo->first == Current);
		DiscardButton->setVisible(dirty && !allowed);
		const auto hook = selected_hook();
		const auto test = hook == core::writing_hook::comment || hook == core::writing_hook::outline;
		TestButton->setVisible(test);
		TestButton->setEnabled(test && Test && !dirty);
		Source->setText(newer ? tr("A newer built-in version exists") : custom ? tr("This profile’s text is used on the next request.")
																			   : tr("The built-in text follows application updates."));
	}
	void flow_prompt_editor::refresh_preview()
	{
		const auto text    = Instructions->toPlainText().toUtf8().toStdString();
		const auto preview = Current < core::flow_prompt_count ? application::preview_flow_prompt(Settings, core::flow_definitions()[Current].Key, text, Skills, SkillAgent) : application::preview_writing_hook(feature_at(Current), text, Skills, SkillAgent);
		if (Views->currentWidget() == Preview) {
			Preview->setPlainText(text_of(preview.Text));
			// Open on the person's own part: the contract above it is the
			// application's, the same for every prompt.
			if (const auto found = Preview->document()->find(QStringLiteral("Selected writing instructions:")); !found.isNull()) {
				Preview->setTextCursor(found);
				Preview->ensureCursorVisible();
			}
		}
		auto line = QString{ };
		if (!preview.Guidance.Skills.empty()) {
			auto names = QStringList{ };
			for (const auto index : preview.Guidance.Skills) {
				const auto& entry = Skills.Catalog[index];
				names.push_back(QStringLiteral("/%1 (%2, %3)").arg(text_of(entry.Name), entry.Source == core::skill_source::personal ? tr("personal") : tr("repository"), text_of(entry.Origin)));
			}
			line = tr("Brings in %1. %2 Only skills a prompt names reach a run.").arg(names.join(QStringLiteral(", ")), text_of(preview.Delivery));
		} else if (Skills.Catalog.empty()) {
			line = tr("No skills found in ~/.claude/skills, ~/.agents/skills or ~/.codex/skills.");
		} else {
			line = tr("Type / to bring in one of %n skills; Tab or Return inserts the highlighted one.", nullptr, static_cast<int>(Skills.Catalog.size()));
		}
		if (preview.Guidance.Note) {
			line += QStringLiteral(" ") + text_of(*preview.Guidance.Note);
		}
		if (Skills.RepositoryNote) {
			line += QStringLiteral(" ") + text_of(*Skills.RepositoryNote);
		}
		SkillLine->setText(line);
	}
}
