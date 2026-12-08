#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_SKILL_COMPLETER_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_SKILL_COMPLETER_HPP

#include "bpr/core/prompt_results.hpp"
#include "bpr/core/skill_references.hpp"

#include <QObject>
#include <QStringList>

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
		/// `/bpr:NAME (BetterPullReview, unavailable: REASON)`; empty when
		/// closed.
		[[nodiscard]] auto rows() const -> QStringList;
		[[nodiscard]] auto popup() const noexcept -> QListWidget* { return Popup; }
		/// \brief Inserts the chosen row, or the first when none is, as Return
		/// and Tab do.
		void accept_current();

	protected:
		auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override;

	private:
		void               refresh();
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
		bool                                          Inserting = false;
	};
}

#endif
