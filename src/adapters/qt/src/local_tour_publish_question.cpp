#include "bpr/qt/local_tour_publish_question.hpp"

#include <QAbstractButton>
#include <QMessageBox>
#include <QPushButton>
#include <QStringList>
#include <QVariant>

#include <algorithm>

namespace bpr::qt {
	namespace {
		/// The stops a warning lists by name; the rest are counted.
		constexpr std::size_t listed_stops = 8U;

		[[nodiscard]] auto reason_text(const core::local_stop_unpushed aReason) -> QString
		{
			switch (aReason) {
			case core::local_stop_unpushed::uncommitted:      return QStringLiteral("uncommitted changes");
			case core::local_stop_unpushed::not_pushed:       return QStringLiteral("commits not pushed");
			case core::local_stop_unpushed::head_unavailable: return QStringLiteral("not matched to the pull request");
			}
			return QStringLiteral("commits not pushed");
		}

		[[nodiscard]] auto title_of(const core::local_tour_kept_stop& aStop) -> QString
		{
			const auto title = QString::fromStdString(aStop.Title).simplified();
			return title.isEmpty() ? QStringLiteral("Untitled stop") : title;
		}

		[[nodiscard]] auto stops(const std::size_t aCount) -> QString
		{
			return aCount == 1U ? QStringLiteral("1 stop") : QStringLiteral("%1 stops").arg(aCount);
		}

		[[nodiscard]] auto any(const local_tour_publish_question& aQuestion, const core::local_stop_unpushed aReason) -> bool
		{
			return std::ranges::any_of(aQuestion.Kept, [aReason](const core::local_tour_kept_stop& aStop) { return aStop.Reason == aReason; });
		}

		constexpr auto answer_property = "bprLocalTourPublishAnswer";
	}

	auto local_tour_push_first_offered(const local_tour_publish_question& aQuestion) -> bool
	{
		return aQuestion.PushOffered && any(aQuestion, core::local_stop_unpushed::not_pushed);
	}

	auto make_local_tour_publish_box(QWidget* aParent, const local_tour_publish_question& aQuestion) -> std::unique_ptr<QMessageBox>
	{
		auto box = std::make_unique<QMessageBox>(aParent);
		box->setObjectName(QStringLiteral("localTourPublishQuestion"));
		box->setIcon(QMessageBox::Warning);
		box->setWindowTitle(QStringLiteral("Publish Tour"));
		const auto kept   = aQuestion.Kept.size();
		const auto number = QStringLiteral("#%1").arg(aQuestion.Number);
		if (aQuestion.Publishing == 0U) {
			box->setText(QStringLiteral("No stop is on code pull request %1 has yet").arg(number));
		} else {
			box->setText(QStringLiteral("%1 of %2 %3 on code pull request %4 doesn’t have yet")
							 .arg(kept)
							 .arg(kept + aQuestion.Publishing)
							 .arg(kept == 1U ? QStringLiteral("stops is") : QStringLiteral("stops are"), number));
		}
		auto lines = QStringList{ };
		if (aQuestion.Publishing == 0U) {
			lines << QStringLiteral("Nothing would be published. These stay in your local tour:");
		} else {
			lines << QStringLiteral("Publish puts %1 on the pull request’s tour. %2 in your local tour, not published:")
						 .arg(aQuestion.Publishing == 1U ? QStringLiteral("the other stop") : QStringLiteral("the other %1 stops").arg(aQuestion.Publishing),
							  kept == 1U ? QStringLiteral("This one stays") : QStringLiteral("These stay"));
		}
		for (std::size_t index = 0U; index < kept && index < listed_stops; ++index) {
			const auto& stop = aQuestion.Kept[index];
			lines << QStringLiteral("•  %1 (%2)").arg(title_of(stop), reason_text(stop.Reason));
		}
		if (kept > listed_stops) {
			lines << QStringLiteral("•  and %1 more").arg(kept - listed_stops);
		}
		auto advice = QStringList{ };
		if (local_tour_push_first_offered(aQuestion)) {
			advice << QStringLiteral("Push First sends your commits, so their stops can be published too.");
		}
		if (any(aQuestion, core::local_stop_unpushed::uncommitted)) {
			advice << QStringLiteral("Stops on uncommitted changes need a commit and a push first.");
		}
		if (any(aQuestion, core::local_stop_unpushed::head_unavailable)) {
			advice << QStringLiteral("Pull request %1 has commits this worktree doesn’t. Fetch them, then try again.").arg(number);
		}
		if (aQuestion.Replaced > 0U && aQuestion.Publishing > 0U) {
			advice << QStringLiteral("The pull request’s unpublished tour has %1 now; Publish replaces %2.")
						  .arg(stops(aQuestion.Replaced), aQuestion.Replaced == 1U ? QStringLiteral("it") : QStringLiteral("them"));
		}
		if (!advice.isEmpty()) {
			lines << QString{ } << advice.join(QLatin1Char{ ' ' });
		}
		box->setInformativeText(lines.join(QLatin1Char{ '\n' }));
		box->setTextFormat(Qt::PlainText);
		QPushButton* push = nullptr;
		if (local_tour_push_first_offered(aQuestion)) {
			push = box->addButton(QStringLiteral("Push First"), QMessageBox::AcceptRole);
			push->setObjectName(QStringLiteral("localTourPublishPushFirst"));
			push->setProperty(answer_property, static_cast<int>(local_tour_publish_answer::push_first));
		}
		QPushButton* publish = nullptr;
		if (aQuestion.Publishing > 0U) {
			publish = box->addButton(QStringLiteral("Publish %1").arg(aQuestion.Publishing == 1U ? QStringLiteral("1 Stop") : QStringLiteral("%1 Stops").arg(aQuestion.Publishing)),
									 push != nullptr ? QMessageBox::ActionRole : QMessageBox::AcceptRole);
			publish->setObjectName(QStringLiteral("localTourPublishPublish"));
			publish->setProperty(answer_property, static_cast<int>(local_tour_publish_answer::publish));
		}
		auto* const cancel = box->addButton(push == nullptr && publish == nullptr ? QStringLiteral("Close") : QStringLiteral("Cancel"), QMessageBox::RejectRole);
		cancel->setObjectName(QStringLiteral("localTourPublishCancel"));
		cancel->setProperty(answer_property, static_cast<int>(local_tour_publish_answer::cancel));
		// Pushing is what the warning recommends when it can; otherwise publishing.
		box->setDefaultButton(push != nullptr ? push : publish != nullptr ? publish
																		  : cancel);
		box->setEscapeButton(cancel);
		return box;
	}

	auto local_tour_publish_answer_of(const QMessageBox& aBox) -> local_tour_publish_answer
	{
		const auto* const clicked = aBox.clickedButton();
		if (clicked == nullptr) {
			return local_tour_publish_answer::cancel;
		}
		const auto value = clicked->property(answer_property);
		return value.isValid() ? static_cast<local_tour_publish_answer>(value.toInt()) : local_tour_publish_answer::cancel;
	}

	auto ask_local_tour_publication(QWidget* aParent, const local_tour_publish_question& aQuestion) -> local_tour_publish_answer
	{
		const auto box = make_local_tour_publish_box(aParent, aQuestion);
		box->exec();
		return local_tour_publish_answer_of(*box);
	}

	auto local_tour_kept_notice(const std::vector<core::local_tour_kept_stop>& aKept) -> QString
	{
		if (aKept.empty()) {
			return { };
		}
		auto names = QStringList{ };
		for (std::size_t index = 0U; index < aKept.size() && index < listed_stops; ++index) {
			names << QStringLiteral("“%1” (%2)").arg(title_of(aKept[index]), reason_text(aKept[index].Reason));
		}
		if (aKept.size() > listed_stops) {
			names << QStringLiteral("and %1 more").arg(aKept.size() - listed_stops);
		}
		return QStringLiteral("Not published, kept in your local tour: %1.").arg(names.join(QStringLiteral(", ")));
	}

	auto local_tour_publish_block_text(const core::local_tour_publish_block aBlock, const std::uint64_t aNumber) -> QString
	{
		switch (aBlock) {
		case core::local_tour_publish_block::none:      return { };
		case core::local_tour_publish_block::no_stops:  return QStringLiteral("The tour has no stops to publish.");
		case core::local_tour_publish_block::read_only: return QStringLiteral("Pull request #%1’s tour isn’t yours to write, so nothing was published.").arg(aNumber);
		case core::local_tour_publish_block::published:
			return QStringLiteral("Pull request #%1’s tour is already on GitHub. Change it from the pull request’s own tour; your local tour is unchanged.").arg(aNumber);
		}
		return { };
	}
}
