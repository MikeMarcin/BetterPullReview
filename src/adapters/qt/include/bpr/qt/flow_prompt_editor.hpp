#ifndef BPR_QT_FLOW_PROMPT_EDITOR_HPP
#define BPR_QT_FLOW_PROMPT_EDITOR_HPP
#include "bpr/application/skill_guidance.hpp"
#include "bpr/application/workbench_runtime_ports.hpp"
#include "bpr/application/writing_hooks.hpp"
#include <QWidget>
#include <array>
#include <functional>
#include <optional>
#include <vector>
class QButtonGroup;
class QLabel;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;
class QTimer;
namespace bpr::qt {
	class skill_completer;
	/// [[BPR-2224]]. The Prompts library owns navigation. This editor only
	/// shows the selected flow or editable Feature. The stable ID owns its edit.
	class flow_prompt_editor final : public QWidget
	{
	public:
		explicit flow_prompt_editor(QWidget* aParent = nullptr);
		using save_prompt = std::function<bool(std::string_view, std::string)>;
		void set_dispatch(save_prompt aSave, std::function<void(core::writing_hook)> aTest);
		void present(const core::writing_hook_settings& aSettings);
		/// The two Feature provenance records are digest-checked by the store.
		/// Only display a record while the editor still has that exact override.
		void               set_provenance_request(std::function<void()> aRequest);
		void               present_provenance(core::writing_hook aFeature, std::string_view aText, std::optional<std::string> aVersion);
		void               present_label_helper(application::review_label_helper aHelper);
		void               present_skills(const application::skill_library& aLibrary);
		void               present_skill_agent(const application::skill_preview_agent& aAgent);
		void               show_notice(std::string_view aText);
		void               select_hook(core::writing_hook aHook);
		[[nodiscard]] auto selected_hook() const -> std::optional<core::writing_hook>;
		[[nodiscard]] auto selected_id() const -> std::string_view;
		[[nodiscard]] auto unsaved_ids() const -> std::vector<std::string>;
		/// \brief Edit or preview what the run receives.
		void show_preview(bool aPreview);
		/// \brief Prompts with edits not saved yet.
		[[nodiscard]] auto unsaved_count() const -> std::size_t;
		[[nodiscard]] auto preview_text() const -> QString;
		[[nodiscard]] auto skill_completion() const noexcept -> skill_completer* { return Completer; }
		/// \brief [[BPR-2223]]. The skills presented last, and who else wants
		/// them as they come (the Prompts page's own `/` list and preview).
		[[nodiscard]] auto skills() const noexcept -> const application::skill_library& { return Skills; }
		/// \brief [[BPR-2223]]. The profile's prompt texts as presented: the
		/// editable Features' texts the Prompts page shows as sent.
		[[nodiscard]] auto settings() const noexcept -> const core::writing_hook_settings& { return Settings; }
		void               on_skills(std::function<void(const application::skill_library&)> aShare) { ShareSkills = std::move(aShare); }
		/// \brief [[BPR-2223]]. The shown prompt's fixed Result, read-only.
		[[nodiscard]] auto result_label() const noexcept -> QLabel* { return ResultLine; }

		struct library_row
		{
			QString Group;
			QString Name;
			QString Usage;
			QString Marker;
			int     Key = 0;
		};
		[[nodiscard]] auto library_rows() const -> std::vector<library_row>;
		void               select_row(int aKey);
		void               set_rows_changed(std::function<void()> aChanged) { RowsChanged = std::move(aChanged); }

	protected:
		void changeEvent(QEvent* aEvent) override;
		void showEvent(QShowEvent* aEvent) override;

	private:
		static constexpr std::size_t                           count   = core::flow_prompt_count + 2U;
		std::size_t                                            Current = 0U;
		std::function<void()>                                  RequestProvenance;
		std::array<std::optional<std::string>, 2U>             FeatureVersions;
		[[nodiscard]] auto                                     outdated(std::size_t aIndex) const -> bool;
		void                                                   compare_text();
		QPushButton*                                           Compare     = nullptr;
		QWidget*                                               Comparison  = nullptr;
		QPlainTextEdit*                                        SavedCopy   = nullptr;
		QPlainTextEdit*                                        BuiltInCopy = nullptr;
		void                                                   display();
		void                                                   refresh_state();
		void                                                   refresh_preview();
		void                                                   apply_fonts();
		void                                                   store(std::size_t aIndex);
		[[nodiscard]] auto                                     saved_text(std::size_t aIndex) const -> std::string;
		[[nodiscard]] auto                                     changed(std::size_t aIndex) const -> bool;
		core::writing_hook_settings                            Settings;
		application::review_label_helper                       LabelHelper = application::review_label_helper::off;
		application::skill_library                             Skills;
		std::function<void(const application::skill_library&)> ShareSkills;
		application::skill_preview_agent                       SkillAgent;
		std::array<std::optional<std::string>, count>          Unsaved;
		// An edit equal to the accepted text can still supersede a pending write.
		std::array<std::optional<std::string>, count>      Submitted;
		std::optional<std::pair<std::size_t, std::string>> Undo;
		save_prompt                                        Save;
		std::function<void(core::writing_hook)>            Test;
		std::function<void()>                              RowsChanged;
		QTimer*                                            AutoSave = nullptr;
		bool                                               Loading  = false;
		QLabel*                                            Title;
		QLabel*                                            Badge;
		QLabel*                                            Purpose;
		QLabel*                                            ResultLine = nullptr;
		QPushButton*                                       EditMode;
		QPushButton*                                       PreviewMode;
		QStackedWidget*                                    Views;
		QPlainTextEdit*                                    Instructions;
		QPlainTextEdit*                                    Preview;
		QLabel*                                            SkillLine;
		QLabel*                                            Source;
		QLabel*                                            Scope;
		QLabel*                                            Count;
		QLabel*                                            SaveState;
		QPushButton*                                       SaveButton;
		QPushButton*                                       DiscardButton;
		QPushButton*                                       ResetButton;
		QPushButton*                                       UndoButton;
		QPushButton*                                       TestButton = nullptr;
		QLabel*                                            Status;
		skill_completer*                                   Completer = nullptr;
	};
}
#endif
