#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_SKILL_COMPLETER_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_SKILL_COMPLETER_HPP

#include "bpr/core/prompt_results.hpp"
#include "bpr/core/quick_ask.hpp"
#include "bpr/core/skill_references.hpp"

#include <QObject>
#include <QStringList>

#include <functional>
#include <optional>
#include <vector>

class QListWidget;
class QPlainTextEdit;

namespace bpr::qt {
	/// \brief [[BPR-1916]]. `/skill` completion in a prompt field.
	///
	/// \details Typing `/` at the start of a word lists the skills the host
	/// presented, each with where it came from (personal, or the repository at
	/// the pull request's base); Up and Down choose, Return, Tab or a click
	/// inserts the highlighted row (the first when none is), Escape closes.
	/// Shift+Tab and a Tab with a modifier are left to the field and the
	/// window, as they are with the list closed. A repository skill a
	/// personal one of the same name hides is inserted as `/repo:NAME`. The list never takes focus from the
	/// field, and the field's text is the only thing it changes.
	///
	/// [[BPR-2223]], RFC-BPR-0129 AC05. Beside the skills it lists every
	/// Feature (`core::complete_feature_references`), marked BetterPullReview;
	/// `/bpr:` lists Features only. A Feature the field's Result cannot carry
	/// is listed disabled, its reason (`core::feature_refusal_text`) its
	/// tooltip and accessible description; Up and Down pass over it and it
	/// cannot be inserted.
	///
	/// [[BPR-2148]], RFC-BPR-0125 AC23 (Q6). In a field whose chat offers
	/// suggested prompts (`set_prompt_names`), `/p`, a space and letters list
	/// this place's prompts instead (`core::complete_prompt_names`); choosing
	/// one removes the typed `/p …` and hands the prompt to the chat, which
	/// puts its expansion where it was. Nothing is sent, and a `/p …` never
	/// chosen stays text.
	class skill_completer final : public QObject
	{
	public:
		explicit skill_completer(QPlainTextEdit* aEditor);
		~skill_completer() override;
		skill_completer(const skill_completer&)                    = delete;
		auto operator=(const skill_completer&) -> skill_completer& = delete;

		void present(std::vector<core::skill_entry> aCatalog);
		/// \brief The Result the field's text is sent with, which decides the
		/// Features that may be chosen; none: every Feature may be. Answer
		/// until a host says otherwise.
		void               set_result(std::optional<core::prompt_result> aResult);
		[[nodiscard]] auto result() const noexcept -> std::optional<core::prompt_result> { return Result; }
		/// \brief The rows shown, as `NAME (source, origin)`, a Feature as
		/// `/bpr:NAME (BetterPullReview)` and, when disabled,
		/// `/bpr:NAME (BetterPullReview, unavailable: REASON)`, a prompt after
		/// `/p ` as `NAME (Prompt)`; empty when closed.
		[[nodiscard]] auto rows() const -> QStringList;
		[[nodiscard]] auto popup() const noexcept -> QListWidget* { return Popup; }
		/// \brief Inserts the chosen row, or the first when none is, as Return
		/// and Tab do.
		void accept_current();
		/// \brief The chat's prompts as a press would find them now.
		using prompt_names_source = std::function<std::vector<core::prompt_offer>()>;
		/// \brief A prompt was chosen after `/p `: the typed `/p …` is gone
		/// and the cursor stands where it began.
		using prompt_chosen = std::function<void(const QString& aKey)>;
		/// \brief Lists prompts after `/p `; without a source `/p ` is text.
		void set_prompt_names(prompt_names_source aSource, prompt_chosen aChosen);

	protected:
		auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override;

	private:
		void refresh();
		/// [[BPR-2148]]. Lists the prompts matching the words after `/p `.
		void               refresh_prompts();
		void               place_popup();
		void               close_popup();
		void               accept_row(int aRow);
		[[nodiscard]] auto row_enabled(int aRow) const -> bool;
		/// The next row that may be chosen from `aRow` going `aStep`, or -1.
		[[nodiscard]] auto                            next_enabled(int aRow, int aStep) const -> int;
		QPlainTextEdit*                               Editor = nullptr;
		QListWidget*                                  Popup  = nullptr;
		std::vector<core::skill_entry>                Catalog;
		std::vector<core::skill_completion>           Rows;
		std::vector<core::feature_completion>         Features;
		std::optional<core::prompt_result>            Result = core::prompt_result::answer;
		std::optional<core::skill_completion_context> Context;
		prompt_names_source                           PromptSource;
		prompt_chosen                                 PromptChosen;
		/// The prompts listed after `/p `, and where it was typed.
		std::vector<core::prompt_offer>                     Prompts;
		std::optional<core::prompt_name_completion_context> PromptContext;
		bool                                                Inserting = false;
	};
}

#endif
