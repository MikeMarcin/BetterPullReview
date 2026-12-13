#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_PROMPTS_PAGE_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_PROMPTS_PAGE_HPP

#include "bpr/application/prompt_macro_host.hpp"
#include "bpr/application/skill_guidance.hpp"
#include "bpr/core/prompt_editor.hpp"
#include "bpr/core/prompt_request.hpp"
#include "bpr/core/prompt_surfaces.hpp"

#include <QLineEdit>
#include <QPointer>
#include <QSet>
#include <QString>
#include <QStringList>
#include <QWidget>

#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

class QBoxLayout;
class QButtonGroup;
class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QListWidgetItem;
class QMenu;
class QPlainTextEdit;
class QPushButton;
class QStackedWidget;
class QTimer;
class QToolButton;
class QVBoxLayout;

/// \file
/// \brief [[BPR-2179]] (docs/design/prompts-settings-v4/SPEC.md, with the
/// owner's answers on the card). Settings › Prompts: Surfaces above, the
/// Prompt library below, one page that scrolls in a short window.
///
/// \details Surfaces are where prompts appear: the pull request, file and
/// thread Ask menus and their suggested chips, and the tour's three chats.
/// The library holds every prompt, the system prompts included. A prompt is
/// placed by dragging it up from the library or by Add to; a placement is
/// reordered by dragging it or with Option-Up and Option-Down, and removed
/// with Delete. Every change saves as it is made. [[BPR-2185]]: the page
/// holds a `core::prompt_editor` and every edit, undo, save and projection is
/// one of its transitions; the core decides which surfaces may take a prompt,
/// what each surface shows, what differs and what a save's outcome does. The
/// page presents, translates gestures, and sends the save the core makes.
namespace bpr::qt {
	class skill_completer;
	class writing_hooks_panel;

	/// \brief The library's filter.
	enum class prompt_library_filter : std::uint8_t {
		all,
		built_in,
		yours,
		not_on_a_surface,
		system,
	};

	class prompts_page final : public QWidget
	{
	public:
		explicit prompts_page(QWidget* aParent = nullptr);
		~prompts_page() override;
		prompts_page(const prompts_page&)                    = delete;
		auto operator=(const prompts_page&) -> prompts_page& = delete;

		/// \brief The profile's prompts and surfaces, and whether edits can
		/// be made.
		void present(const application::prompt_macro_projection& aProjection);
		/// \brief Sends a save: the differences from the shipped set and the
		/// revision they were derived from. Its outcome comes back through
		/// `settle_save`, before the projection that reads it back.
		using save_dispatch = std::function<void(core::prompt_save_request)>;
		void set_save_dispatch(save_dispatch aDispatch);
		/// \brief How the save sent last ended.
		void settle_save(core::prompt_save_outcome aOutcome);
		/// \brief Where a new prompt's identity comes from: the host mints it.
		using identity_source = std::function<std::string()>;
		void set_identity_source(identity_source aSource);
		/// \brief The system prompts' editor (today's Built-in prompts): its
		/// rows join the library under System, and it edits the one chosen.
		void adopt_system_prompts(writing_hooks_panel* aPanel);
		/// \brief Ask › Edit Quick Asks…: the page brought into view, the
		/// library's filter field focused.
		void reveal();

		/// \brief [[BPR-2179]] (spec section 11). The repositories Prompts for
		/// lists besides All repositories and those with a layer.
		void set_repositories(const QStringList& aRepositories);
		/// \brief Prompts for: a repository's layer, or all repositories
		/// (empty). Both Surfaces and the library switch.
		void               choose_repository(const std::string& aRepository);
		[[nodiscard]] auto repository() const noexcept -> const std::string& { return Editor.Repository; }
		/// \brief In a repository: Use app-wide for this prompt, every field.
		void use_app_wide(const std::string& aId);
		/// \brief In a repository: one field back to the app-wide value
		/// (`name`, `text`, `answer`, `conditions`, `on`).
		void use_app_wide_field(const std::string& aId, const QString& aField);
		/// \brief In a repository: a placement added or removed here back as
		/// it is app-wide.
		void revert_placement(const std::string& aId, core::prompt_surface aSurface);
		/// \brief In a repository: the surface's app-wide order again.
		void revert_order(core::prompt_surface aSurface);
		/// \brief Shows only the prompts that differ here.
		void set_changed_here(bool aOnly);
		/// \brief The layer this repository has, as it would be saved.
		[[nodiscard]] auto layers() const noexcept -> const std::vector<core::prompt_repository_layer>& { return Editor.Document.Layers; }

		/// \brief Selects a prompt, as clicking its library row does.
		void select(const std::string& aId);
		/// \brief [[BPR-2148]], RFC-BPR-0125 AC22. Edit this prompt…: the
		/// library unfiltered, `aId` chosen in the editor and brought into
		/// view; false when there is no such prompt.
		auto reveal_prompt(const std::string& aId) -> bool;
		/// \brief Selects a system prompt by its key.
		void               select_system(int aKey);
		[[nodiscard]] auto selected() const -> std::optional<std::string>;
		/// \brief Places a prompt, as a drop or Add to does; a prompt already
		/// on the surface moves.
		auto place(const std::string& aId, core::prompt_surface aSurface, std::optional<std::size_t> aAt = std::nullopt) -> core::placement_refusal;
		void remove(const std::string& aId, core::prompt_surface aSurface);
		void move(const std::string& aId, core::prompt_surface aSurface, int aBy);
		void set_on(const std::string& aId, bool aOn);
		/// \brief New prompt: one of the reviewer's own, on no surface,
		/// selected, its name focused; empty when the library is full or no
		/// identity is at hand.
		auto new_prompt() -> std::string;
		/// \brief Duplicate: the reviewer's own copy, on no surface; none for
		/// a system prompt.
		auto duplicate(const std::string& aId) -> std::optional<std::string>;
		/// \brief Reset to default: a built-in's shipped name, text, Answer
		/// as and conditions; On and placements are untouched.
		void reset_to_default(const std::string& aId);
		/// \brief Deletes one of the reviewer's own prompts and its
		/// placements; `aConfirm` asks first, as the menu does.
		auto delete_prompt(const std::string& aId, bool aConfirm = false) -> bool;
		/// \brief [[BPR-2146]]'s Restore built-ins…: every built-in's shipped
		/// text and On, and the shipped surfaces, the reviewer's own prompts
		/// kept where they are; `aConfirm` asks first, as the button does.
		auto restore_built_ins(bool aConfirm = false) -> bool;
		void set_filter(prompt_library_filter aFilter);
		/// \brief [[BPR-2219]] (owner, 2026-11-16). The report format the
		/// application always adds to a review prompt and reads the answer
		/// by: the Findings report Result's contract, shown verbatim in the
		/// prompt's "Also sent" section ([[BPR-2223]]).
		void set_review_result(const QString& aFormat);
		/// \brief [[BPR-2223]], RFC-BPR-0129 ("Nothing the agent is told is
		/// hidden"). Under the prompt's own controls, closed behind a
		/// disclosure and drawn as something read (look review-report-v001):
		/// classes 2 to 7 of what its run is told, verbatim, from
		/// `application::preview_prompt_request` (agent addenda under their
		/// agent kind, grant addenda under their condition, each skill by name
		/// with its text one press away), class 8 by field name, where class 9
		/// is documented, and the assembled size against both bounds.
		[[nodiscard]] auto review_result_box() const noexcept -> QWidget* { return ResultBox; }
		[[nodiscard]] auto sent_request() const noexcept -> const core::prompt_request& { return Sent; }
		/// \brief [[BPR-2223]]. The Result field (AC02): the Results that open
		/// where the prompt asks; disabled, showing its flow's, for an action.
		[[nodiscard]] auto result_field() const noexcept -> QComboBox* { return ResultChoice; }
		/// \brief Chooses a Result, as the field does; false when refused.
		auto choose_result(core::prompt_result aResult) -> bool;
		/// \brief [[BPR-2223]]. The prompt text's `/` completion: skills and Features.
		[[nodiscard]] auto skill_completion() const noexcept -> skill_completer* { return Completer; }
		/// \brief What the editor says about the text's `/bpr:` references.
		[[nodiscard]] auto feature_note() const noexcept -> QLabel* { return FeatureNote; }
		/// \brief Undo and Redo, every edit of the layer shown; false with
		/// nothing to do.
		auto undo() -> bool;
		/// \brief The list's own Add menu, as its button opens it.
		void fill_condition_menu_for_test(QMenu& aMenu) { fill_condition_menu(aMenu, { }); }
		auto redo() -> bool;
		/// \brief Edits the selected prompt as typing in its fields does.
		void edit_selected(const std::function<void(core::prompt_macro&)>& aEdit);

		[[nodiscard]] auto surfaces() const noexcept -> const core::prompt_surfaces& { return View.Surfaces; }
		[[nodiscard]] auto library() const noexcept -> const std::vector<core::prompt_macro>& { return View.Library; }
		/// \brief The editing state, as the core keeps it.
		[[nodiscard]] auto editor() const noexcept -> const core::prompt_editor& { return Editor; }
		[[nodiscard]] auto surface_list(core::prompt_surface aSurface) const noexcept -> QListWidget* { return Lists.at(static_cast<std::size_t>(aSurface)); }
		[[nodiscard]] auto library_list() const noexcept -> QListWidget* { return LibraryList; }
		[[nodiscard]] auto name_field() const noexcept -> QLineEdit* { return Name; }
		[[nodiscard]] auto text_field() const noexcept -> QPlainTextEdit* { return Text; }
		[[nodiscard]] auto add_to_button() const noexcept -> QPushButton* { return AddTo; }
		/// \brief [[BPR-2220]]: the editor beside (or under) the library; hidden
		/// only while the library shows no prompt.
		[[nodiscard]] auto editor_frame() const noexcept -> QWidget* { return EditorFrame; }
		[[nodiscard]] auto filter_field() const noexcept -> QLineEdit* { return Search; }
		[[nodiscard]] auto filter_segments() const noexcept -> QWidget* { return Segments; }
		[[nodiscard]] auto new_prompt_button() const noexcept -> QPushButton* { return NewPrompt; }
		[[nodiscard]] auto restore_button() const noexcept -> QPushButton* { return Restore; }
		[[nodiscard]] auto footer_text() const -> QString;
		[[nodiscard]] auto saved_text() const -> QString;
		/// \brief The Add to menu for `aId`, as the editor, a library row and
		/// a placement show it.
		void fill_add_to(QMenu& aMenu, const std::string& aId);
		/// \brief The library row's context menu for `aId`.
		void fill_library_menu(QMenu& aMenu, const std::string& aId);
		/// \brief The words a placement is named with for assistive
		/// technology: "Thread chips, 1 of 4, Summarize, has conditions".
		[[nodiscard]] auto placement_name(core::prompt_surface aSurface, std::size_t aIndex) const -> QString;
		/// \brief The words a drop that is refused says.
		[[nodiscard]] auto last_refusal() const -> QString;

		/// \brief A drop on a surface: from the library (`aFrom` none) or
		/// from another surface, which moves it unless `aCopy`.
		auto               drop(const std::string& aId, std::optional<core::prompt_surface> aFrom, core::prompt_surface aTo, std::size_t aAt, bool aCopy) -> core::placement_refusal;
		[[nodiscard]] auto refusal(const std::string& aId, core::prompt_surface aSurface) const -> core::placement_refusal;

	private:
		void build_surfaces(QVBoxLayout& aColumn);
		void build_library(QVBoxLayout& aColumn);
		void build_editor(QWidget& aEditor);
		void rebuild_surfaces();
		/// \brief Lists the prompts the filter shows. [[BPR-2220]]: a prompt is
		/// selected while one is shown, the first when the selection is gone
		/// or (`aFiltered`) the filter just hid it; true when the selection
		/// moved, so the surfaces and editor follow.
		auto rebuild_library(bool aFiltered = false) -> bool;
		/// \brief The library listed again after its filter or rows changed.
		void refilter();
		/// \brief [[BPR-2220]] (owner, 2026-11-16): New prompt and Restore
		/// built-ins on the filter's row; the title, then the filter choices,
		/// go above it as the page narrows.
		void arrange_library_tools();
		void refresh_editor();
		void rebuild_conditions();
		/// [[BPR-2223]]. The text's `/bpr:` marks and the "Also sent" section.
		void refresh_request(const core::prompt_macro& aMacro);
		void add_group_rows(QVBoxLayout& aColumn, const core::prompt_macro_body& aBody, const core::prompt_condition_path& aPath);
		void fill_condition_menu(QMenu& aMenu, const core::prompt_condition_path& aPath);
		/// \brief Shows what a transition did, and sends the save it made.
		auto               applied(const core::prompt_edit_outcome& aOutcome, bool aTyping = false, QString aSuccess = { }) -> bool;
		void               refresh_all();
		void               flush();
		void               show_status();
		void               show_system(bool aShown);
		[[nodiscard]] auto find(const std::string& aId) const -> const core::prompt_macro*;
		[[nodiscard]] auto shown_in_library(const core::prompt_macro& aMacro) const -> bool;
		[[nodiscard]] auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override;
		[[nodiscard]] auto minimumSizeHint() const -> QSize override;
		void               resizeEvent(QResizeEvent* aEvent) override;

		[[nodiscard]] auto here_count() const -> int;

		/// What is edited, its history and its saving: every change is a
		/// core transition. `View` is the layer it shows, kept after each.
		core::prompt_editor                                         Editor;
		core::prompt_layered                                        View;
		identity_source                                             Identities;
		QStringList                                                 Repositories;
		bool                                                        ChangedHereOnly = false;
		QCheckBox*                                                  ChangedHere     = nullptr;
		QLabel*                                                     Differs         = nullptr;
		QLabel*                                                     RepositoryMark  = nullptr;
		std::array<QLabel*, core::prompt_surface_count>             OrderTags{ };
		std::optional<std::string>                                  Selected;
		std::optional<int>                                          SelectedSystem;
		std::optional<std::pair<core::prompt_surface, std::size_t>> SelectedPlacement;
		prompt_library_filter                                       Filter = prompt_library_filter::all;
		save_dispatch                                               Save;
		writing_hooks_panel*                                        System  = nullptr;
		bool                                                        Filling = false;
		QString                                                     Refusal;
		// The next batch may be edited while the previous one is writing.
		QString                                              PendingAnnouncement;
		QString                                              WritingAnnouncement;
		std::array<QListWidget*, core::prompt_surface_count> Lists{ };
		/// Which condition rows are open, by their place in the tree.
		QSet<QString> OpenConditions;
		/// RFC-BPR-0136 ([[BPR-2539]]). Patterns being typed, kept by a
		/// rebuild of the conditions for the same condition.
		std::vector<QPointer<QLineEdit>> KeptPatterns;
		QToolButton*                     UndoButton     = nullptr;
		QToolButton*                     RedoButton     = nullptr;
		QWidget*                         WhenUnmetRow   = nullptr;
		QToolButton*                     UnmetHide      = nullptr;
		QToolButton*                     UnmetDisable   = nullptr;
		QComboBox*                       PromptsFor     = nullptr;
		QLabel*                          Caption        = nullptr;
		QLineEdit*                       Search         = nullptr;
		QButtonGroup*                    Filters        = nullptr;
		QListWidget*                     LibraryList    = nullptr;
		QStackedWidget*                  EditorPages    = nullptr;
		QLineEdit*                       Name           = nullptr;
		QLabel*                          BuiltInTag     = nullptr;
		QComboBox*                       ResultChoice   = nullptr;
		QLabel*                          UnknownFeature = nullptr;
		QLabel*                          FeatureNote    = nullptr;
		skill_completer*                 Completer      = nullptr;
		QWidget*                         SentParts      = nullptr;
		QLabel*                          SentSize       = nullptr;
		QString                          ReviewFormat;
		application::skill_library       Skills;
		core::prompt_request             Sent;
		bool                             SentShown     = false;
		QPlainTextEdit*                  Text          = nullptr;
		QWidget*                         ResultBox     = nullptr;
		QToolButton*                     ResultToggle  = nullptr;
		QWidget*                         ResultBody    = nullptr;
		QLabel*                          ActionNote    = nullptr;
		QWidget*                         InsertRow     = nullptr;
		QLabel*                          Bytes         = nullptr;
		QToolButton*                     MatchAll      = nullptr;
		QToolButton*                     MatchAny      = nullptr;
		QToolButton*                     MatchNone     = nullptr;
		QPushButton*                     AddCondition  = nullptr;
		QVBoxLayout*                     Conditions    = nullptr;
		QLabel*                          Problems      = nullptr;
		QPushButton*                     AddTo         = nullptr;
		QPushButton*                     Duplicate     = nullptr;
		QPushButton*                     Reset         = nullptr;
		QLabel*                          OnSurfaces    = nullptr;
		QLabel*                          SavedLabel    = nullptr;
		QLabel*                          Status        = nullptr;
		QTimer*                          Typing        = nullptr;
		QBoxLayout*                      ToolsRow      = nullptr;
		QBoxLayout*                      FilterLine    = nullptr;
		QBoxLayout*                      SegmentsLine  = nullptr;
		QWidget*                         Segments      = nullptr;
		QLabel*                          LibraryTitle  = nullptr;
		QPushButton*                     NewPrompt     = nullptr;
		QPushButton*                     Restore       = nullptr;
		QWidget*                         EditorFrame   = nullptr;
		QBoxLayout*                      Body          = nullptr;
		QBoxLayout*                      EditorColumns = nullptr;
		QWidget*                         RightBox      = nullptr;
	};
} // namespace bpr::qt

#endif
