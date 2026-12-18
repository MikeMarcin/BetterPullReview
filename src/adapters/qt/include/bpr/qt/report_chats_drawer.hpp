#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_REPORT_CHATS_DRAWER_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_REPORT_CHATS_DRAWER_HPP

#include "bpr/core/report_chats.hpp"

#include <QString>
#include <QWidget>

#include <cstddef>
#include <functional>
#include <string>
#include <vector>

class QAbstractButton;
class QLabel;
class QStackedWidget;
class QVBoxLayout;

/// \file
/// \brief The Comments drawer beside a report in front: the report's side
/// chats (owner, 2026-11-30: "Actually I'm thinking now that when a report is
/// open maybe the drawer should just contain the side chat sessions").
///
/// \details Three pages, as `core::decide_report_chats_page` says: how to
/// start a chat when the report has none, a row for each finding whose chat
/// has said something (`core::plan_report_chats`, in the report's order), or
/// the one item chat (`item_side_chat`), which the window stands in
/// `chat_holder()` while it belongs to the report. A row opens its chat; the
/// chat's own Close comes back to the list. It runs nothing: a press leaves
/// as an intent.
namespace bpr::qt {
	/// \brief What a press asks for.
	struct report_chats_intents
	{
		/// Open the chat about the finding whose follow-up key is `aKey`.
		std::function<void(const std::string& aKey)> Open;
	};

	/// \brief RFC-BPR-0133 ([[BPR-2447]]). What the drawer says where a
	/// report's chats and a tour's differ: the tour's chats stand in the same
	/// three pages, beside the tour's tab.
	struct report_chats_words
	{
		/// The drawer's accessible name and the list's heading.
		QString Heading;
		/// The empty page: how to start a chat.
		QString Empty;
		/// What a row without a path says where its place stands; empty
		/// says nothing there.
		QString NoPlace;
		/// What a row whose proposal waits says.
		QString ProposalWaiting;

		auto operator==(const report_chats_words&) const -> bool = default;
	};

	class report_chats_drawer final : public QWidget
	{
	public:
		explicit report_chats_drawer(QWidget* aParent = nullptr);

		/// \brief A report's words: the default.
		[[nodiscard]] static auto report_words() -> report_chats_words;
		/// \brief [[BPR-2634]]. The words beside Feedback's report, whose
		/// items' chats these are.
		[[nodiscard]] static auto feedback_words() -> report_chats_words;
		/// \brief RFC-BPR-0133. A tour's words.
		[[nodiscard]] static auto tour_words() -> report_chats_words;
		void                      set_words(report_chats_words aWords);
		[[nodiscard]] auto        words() const noexcept -> const report_chats_words& { return Words; }

		void set_intents(report_chats_intents aIntents);
		/// \brief The report's chats, as the core planned them. A row whose
		/// key stays keeps its widget (and the keyboard on it).
		void present(std::vector<core::report_chat_row> aRows);
		/// \brief Shows `aPage`.
		void               show_page(core::report_chats_page aPage);
		[[nodiscard]] auto page() const noexcept -> core::report_chats_page { return Page; }
		/// \brief Where the item chat stands while it is the drawer's: the
		/// chat page's one widget.
		[[nodiscard]] auto chat_holder() const noexcept -> QWidget* { return ChatHolder; }
		/// \brief Stands `aChat` in the chat page.
		void hold_chat(QWidget& aChat);

		[[nodiscard]] auto rows() const noexcept -> const std::vector<core::report_chat_row>& { return Rows; }
		/// \brief The row of `rows()` at `aIndex`; null past them.
		[[nodiscard]] auto row_button(std::size_t aIndex) const -> QAbstractButton*;
		/// \brief The list's heading and the empty page's words.
		[[nodiscard]] auto heading() const noexcept -> QLabel* { return Heading; }
		[[nodiscard]] auto empty_label() const noexcept -> QLabel* { return Empty; }
		/// \brief What a row says of its chat ("Answering…", "New answer");
		/// empty for one read.
		[[nodiscard]] static auto activity_words(core::item_chat_activity aActivity) -> QString;
		[[nodiscard]] static auto activity_words(core::item_chat_activity aActivity, const report_chats_words& aWords) -> QString;
		/// \brief [[BPR-2663]]. What the Changes session's row
		/// (`core::report_chat_kind::changes`) says of its runs: "Changing
		/// files…" while one goes, "Run finished" for one not read yet.
		[[nodiscard]] static auto session_activity_words(core::item_chat_activity aActivity) -> QString;
		/// \brief The finding's place: "renderer.cpp:12–13", and how many
		/// questions its chat holds. The Changes session says its runs: "2 runs".
		[[nodiscard]] static auto place_words(const core::report_chat_row& aRow) -> QString;
		[[nodiscard]] static auto place_words(const core::report_chat_row& aRow, const report_chats_words& aWords) -> QString;

	private:
		report_chats_intents               Intents;
		report_chats_words                 Words;
		std::vector<core::report_chat_row> Rows;
		std::vector<QAbstractButton*>      RowButtons;
		core::report_chats_page            Page       = core::report_chats_page::empty;
		QStackedWidget*                    Pages      = nullptr;
		QWidget*                           ListPage   = nullptr;
		QLabel*                            Heading    = nullptr;
		QLabel*                            Empty      = nullptr;
		QVBoxLayout*                       RowColumn  = nullptr;
		QWidget*                           ChatHolder = nullptr;
	};
} // namespace bpr::qt

#endif
