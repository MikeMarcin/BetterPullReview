#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_LOCAL_TOUR_PUBLISH_QUESTION_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_LOCAL_TOUR_PUBLISH_QUESTION_HPP

#include "bpr/core/local_tour_view.hpp"

#include <QString>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

class QMessageBox;
class QWidget;

/// \file
/// \brief [[BPR-2591]]. Publish… on a local tour whose draft is associated
/// with the pull request open behind it. The owner, 2026-12-09: publish the
/// stops on pushed code and keep the rest local, listed as not published;
/// "Warn first and offer to push." The question is asked only when a stop
/// would stay local; the core decided which (`plan_local_tour_publication`).
namespace bpr::qt {
	struct local_tour_publish_question
	{
		std::uint64_t Number = 0U;
		/// The stops that go onto the pull request's tour.
		std::size_t Publishing = 0U;
		/// The stops that stay in the local tour, with why.
		std::vector<core::local_tour_kept_stop> Kept;
		/// The author's push can run now (Author's Push is offered).
		bool PushOffered = false;
		/// The stops the pull request's unpublished tour holds now, which the
		/// published ones replace.
		std::size_t Replaced = 0U;
	};

	enum class local_tour_publish_answer : std::uint8_t {
		cancel,
		/// Publish the stops on pushed code; the rest stay local.
		publish,
		/// Push the branch first, and publish afterwards.
		push_first,
	};

	/// \brief Whether Push First is among the answers: the push is offered
	/// and a stop stays local because its commits are not pushed.
	[[nodiscard]] auto local_tour_push_first_offered(const local_tour_publish_question& aQuestion) -> bool;

	/// \brief The warning, built and not shown. Its buttons are named
	/// `localTourPublishPushFirst`, `localTourPublishPublish` and
	/// `localTourPublishCancel`; `local_tour_publish_answer_of` reads which
	/// one was pressed.
	[[nodiscard]] auto make_local_tour_publish_box(QWidget* aParent, const local_tour_publish_question& aQuestion) -> std::unique_ptr<QMessageBox>;
	[[nodiscard]] auto local_tour_publish_answer_of(const QMessageBox& aBox) -> local_tour_publish_answer;
	/// \brief Shows the warning and waits for the answer.
	[[nodiscard]] auto ask_local_tour_publication(QWidget* aParent, const local_tour_publish_question& aQuestion) -> local_tour_publish_answer;

	/// \brief What the pull request's tour says of the stops left in the
	/// local tour once the others are on it: "Not published, kept in your
	/// local tour: “Fields” (uncommitted changes)." Empty when none.
	[[nodiscard]] auto local_tour_kept_notice(const std::vector<core::local_tour_kept_stop>& aKept) -> QString;
	/// \brief Why Publish… carries nothing at all (`aBlock`), for the tour's notice.
	[[nodiscard]] auto local_tour_publish_block_text(core::local_tour_publish_block aBlock, std::uint64_t aNumber) -> QString;
}

#endif
