/// \file
/// \brief RFC-BPR-0124 as amended by A8 ([[BPR-2112]]). Push and post replies
/// on Feedback's result page: the page shows the exact plan (the commit with
/// its editable message and its files, what is left out, the push, each reply
/// as it will be posted, the resolutions and the review requests, each a tick
/// box), and one press carries it out in order. Each step reads as waiting,
/// running, done, failed or not run (RFC-BPR-0099).
///
/// \details The core plans and decides every step (`feedback_response.hpp`);
/// the window performs the next one through the worktree's host (commit,
/// push, Check Again) or the pull request's GitHub paths (observe, reply,
/// resolve, request, read), and settles it on the answer. Nothing waits on a
/// step: each answer comes back on the window's own turn, so a review of
/// another pull request goes on meanwhile.

#include "bpr/core/epoch_model.hpp"
#include "bpr/core/feedback_fix.hpp"
#include "bpr/core/feedback_response.hpp"
#include "bpr/core/local_changes.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "feedback_parts.hpp"

#include <QCheckBox>
#include <QDateTime>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace bpr::qt {
	namespace {
		[[nodiscard]] auto plain_label(const QString& aText, QWidget* aParent, const QString& aName, const bool aQuiet) -> QLabel*
		{
			auto* const label = new QLabel{ aText, aParent };
			label->setObjectName(aName);
			label->setTextFormat(Qt::PlainText);
			label->setWordWrap(true);
			if (aQuiet) {
				label->setForegroundRole(QPalette::PlaceholderText);
			}
			return label;
		}

		/// A tick box's words: wrapped, and a press on them ticks the box.
		class tick_words final : public QLabel
		{
		public:
			tick_words(const QString& aWords, QCheckBox& aBox, QWidget* aParent)
				: QLabel{ aWords, aParent }
				, Box{ &aBox }
			{
				setObjectName(QStringLiteral("workbenchFeedbackResponseTickWords"));
				setTextFormat(Qt::PlainText);
				setWordWrap(true);
				setBuddy(&aBox);
			}

		protected:
			void mouseReleaseEvent(QMouseEvent* aEvent) override
			{
				QLabel::mouseReleaseEvent(aEvent);
				if (Box != nullptr && Box->isEnabled() && aEvent->button() == Qt::LeftButton && rect().contains(aEvent->position().toPoint())) {
					Box->toggle();
				}
			}

		private:
			QPointer<QCheckBox> Box;
		};

		[[nodiscard]] auto hex(const core::git_commit_oid& aOid) -> std::string { return std::string{ core::canonical_hex(aOid).view() }; }

		[[nodiscard]] auto pushed_now(const application::local_changes_projection& aLocal) -> bool
		{
			return aLocal.Push.State == core::local_push_state::up_to_date && aLocal.HeadOnHost && aLocal.Status.Head.has_value();
		}

		[[nodiscard]] auto first_line(const std::string& aText) -> QString
		{
			auto line = QString::fromStdString(aText).trimmed();
			if (const auto end = line.indexOf(QLatin1Char('\n')); end >= 0) {
				line = line.left(end).trimmed() + QStringLiteral(" …");
			}
			return line.size() > 120 ? line.left(119) + QStringLiteral("…") : line;
		}
	} // namespace

	void workbench_window::set_feedback_response_local(feedback_response_local aDispatch) { FeedbackResponseLocal = std::move(aDispatch); }

	void workbench_window::follow_feedback_replies(const std::string_view aHead, const std::span<const core::thread_reply_carry> aCarried)
	{
		if (FeedbackResponse) {
			core::follow_response_replies(*FeedbackResponse, aHead, aCarried);
		}
	}

	void workbench_window::set_feedback_response_github(feedback_response_github aDispatch) { FeedbackResponseGitHub = std::move(aDispatch); }

	auto workbench_window::feedback_response_tick(const std::string& aName) const -> QCheckBox*
	{
		if (FeedbackResponseLines == nullptr) {
			return nullptr;
		}
		for (auto* const box : FeedbackResponseLines->findChildren<QCheckBox*>(QStringLiteral("workbenchFeedbackResponseTick"))) {
			if (box->property("bprTick").toString().toStdString() == aName) {
				return box;
			}
		}
		return nullptr;
	}

	void workbench_window::build_feedback_response(QVBoxLayout& aList, QWidget& aContent)
	{
		// One part above the items, in the Not done part's manner: a heading,
		// then what the press sends, quiet; the commit's words are the only
		// fields, and every choice is a tick box on its own line.
		FeedbackResponsePart = new QWidget{ &aContent };
		FeedbackResponsePart->setObjectName(QStringLiteral("workbenchFeedbackResponse"));
		auto* const column = new QVBoxLayout{ FeedbackResponsePart };
		column->setContentsMargins(10, 9, 10, 9);
		column->setSpacing(4);
		FeedbackResponseHeading = plain_label(tr("What Push and post replies sends"), FeedbackResponsePart, QStringLiteral("workbenchFeedbackResponseHeading"), false);
		auto font               = FeedbackResponseHeading->font();
		font.setWeight(QFont::DemiBold);
		FeedbackResponseHeading->setFont(font);
		column->addWidget(FeedbackResponseHeading);

		FeedbackResponseCommit = new QWidget{ FeedbackResponsePart };
		FeedbackResponseCommit->setObjectName(QStringLiteral("workbenchFeedbackResponseCommit"));
		auto* const commit = new QVBoxLayout{ FeedbackResponseCommit };
		commit->setContentsMargins(0, 2, 0, 2);
		commit->setSpacing(3);
		FeedbackResponseSubject = new QLineEdit{ FeedbackResponseCommit };
		FeedbackResponseSubject->setObjectName(QStringLiteral("workbenchFeedbackResponseSubject"));
		FeedbackResponseSubject->setAccessibleName(tr("Commit subject"));
		FeedbackResponseSubject->setPlaceholderText(tr("Commit subject"));
		connect(FeedbackResponseSubject, &QLineEdit::textEdited, this, [this] {
			FeedbackResponseWordsEdited = true;
			present_feedback_response();
		});
		commit->addWidget(FeedbackResponseSubject);
		FeedbackResponseDescription = new QPlainTextEdit{ FeedbackResponseCommit };
		FeedbackResponseDescription->setObjectName(QStringLiteral("workbenchFeedbackResponseDescription"));
		FeedbackResponseDescription->setAccessibleName(tr("Commit description"));
		FeedbackResponseDescription->setPlaceholderText(tr("Description"));
		FeedbackResponseDescription->setTabChangesFocus(true);
		FeedbackResponseDescription->setFixedHeight(FeedbackResponseDescription->fontMetrics().lineSpacing() * 3 + 12);
		connect(FeedbackResponseDescription, &QPlainTextEdit::textChanged, this, [this] {
			if (FeedbackResponseDescription->hasFocus()) {
				FeedbackResponseWordsEdited = true;
			}
		});
		commit->addWidget(FeedbackResponseDescription);
		FeedbackResponseFiles = plain_label({ }, FeedbackResponseCommit, QStringLiteral("workbenchFeedbackResponseFiles"), true);
		commit->addWidget(FeedbackResponseFiles);
		column->addWidget(FeedbackResponseCommit);

		FeedbackResponsePush = plain_label({ }, FeedbackResponsePart, QStringLiteral("workbenchFeedbackResponsePush"), true);
		column->addWidget(FeedbackResponsePush);
		FeedbackResponseLines = new QWidget{ FeedbackResponsePart };
		FeedbackResponseLines->setObjectName(QStringLiteral("workbenchFeedbackResponseLines"));
		auto* const lines = new QVBoxLayout{ FeedbackResponseLines };
		lines->setContentsMargins(0, 0, 0, 0);
		lines->setSpacing(2);
		column->addWidget(FeedbackResponseLines);
		FeedbackResponseNote = plain_label({ }, FeedbackResponsePart, QStringLiteral("workbenchFeedbackResponseNote"), false);
		FeedbackResponseNote->hide();
		column->addWidget(FeedbackResponseNote);
		aList.addWidget(FeedbackResponsePart);
		FeedbackResponsePart->hide();
	}

	auto workbench_window::feedback_manual_files() const -> bool
	{
		if (LocalDraft == nullptr || !LocalDraft->projection().Draft) {
			return false;
		}
		const auto& draft = *LocalDraft->projection().Draft;
		const auto& head  = LocalDraft->local_projection().Status.Head;
		return head && (!LocalDraft->feedback_agent_ready() || (!draft.Evaluation && !draft.FeedbackFix))
			&& core::feedback_files_on_head(draft.FeedbackFix, hex(*head)).empty();
	}

	auto workbench_window::feedback_response_plan() const -> std::optional<core::response_plan>
	{
		if (LocalDraft == nullptr || !LocalDraft->projection().Draft || !FeedbackSource || !FeedbackOurs) {
			return std::nullopt;
		}
		const auto& local   = LocalDraft->local_projection();
		auto        replies = std::vector<core::response_reply_input>{ };
		for (const auto& entry : RepliesShown.Entries) {
			replies.push_back({ .Thread = entry.Thread, .Draft = entry.Id.value(), .Revision = entry.Revision, .Body = entry.Body, .HeldBack = entry.HeldBack });
		}
		const auto subject     = FeedbackResponseSubject != nullptr ? FeedbackResponseSubject->text().toStdString() : std::string{ };
		const auto description = FeedbackResponseDescription != nullptr ? FeedbackResponseDescription->toPlainText().toStdString() : std::string{ };
		const auto head        = local.Status.Head ? hex(*local.Status.Head) : std::string{ };
		const auto manual      = feedback_manual_files();
		auto       files       = core::feedback_files_on_head(LocalDraft->projection().Draft->FeedbackFix, head);
		if (manual && FeedbackResponseDraft == LocalDraft->projection().Draft->Id.Value && FeedbackManualHead == head) {
			files = FeedbackManualFiles;
		}
		const auto run         = core::include_rename_sources(local.Status, std::move(files));
		const auto uncommitted = core::uncommitted_paths(local.Status);
		const auto branch      = local.Subject.HostedBranch.empty() ? local.Subject.Branch : local.Subject.HostedBranch;
		const auto ahead       = local.Push.State == core::local_push_state::ahead || local.Push.State == core::local_push_state::missing ? local.Hosted.Ahead : 0U;
		return core::plan_feedback_response({ .Source      = &*FeedbackSource,
											  .List        = &FeedbackShown,
											  .Draft       = &*LocalDraft->projection().Draft,
											  .Replies     = replies,
											  .Subject     = subject,
											  .Description = description,
											  .RunFiles    = run,
											  .Manual      = manual,
											  .Uncommitted = uncommitted,
											  .Branch      = branch,
											  .Unpushed    = ahead,
											  .Head        = head,
											  .Resolve     = FeedbackResolveTicked,
											  .Rerequest   = FeedbackRerequestTicked ? &*FeedbackRerequestTicked : nullptr });
	}

	void workbench_window::present_feedback_response()
	{
		if (FeedbackResponsePart == nullptr || LocalDraft == nullptr) {
			return;
		}
		const auto* const draft = LocalDraft->projection().Draft ? &*LocalDraft->projection().Draft : nullptr;
		// The response kept on the draft is taken once per draft: while a
		// response runs here, the window's own is the newer.
		const auto draftId = draft != nullptr ? draft->Id.Value : std::string{ };
		if (draftId != FeedbackResponseDraft) {
			FeedbackResponseDraft = draftId;
			FeedbackManualFiles.clear();
			FeedbackResponseSuggestion = 0U;
			FeedbackResponseSubject->clear();
			FeedbackResponseDescription->clear();
			FeedbackResponse      = draft != nullptr ? draft->FeedbackResponse : std::nullopt;
			FeedbackResponsePhase = feedback_response_phase::none;
			FeedbackResolveTicked.clear();
			FeedbackRerequestTicked.reset();
			FeedbackResponseWordsEdited = false;
			FeedbackResponseNewPress    = false;
			FeedbackResponseWords.clear();
		}
		const auto standing = FeedbackResponse ? core::response_standing_of(*FeedbackResponse) : core::response_standing::none;
		const auto onResult = FeedbackOurs && FeedbackStageShown == core::feedback_stage::changes_and_replies;
		const auto shown    = FeedbackOurs && (onResult || standing != core::response_standing::none);
		FeedbackResponsePart->setVisible(shown);
		const auto pressed = standing != core::response_standing::none && !(FeedbackResponseNewPress && standing == core::response_standing::stopped)
			&& !(onResult && standing == core::response_standing::published);
		const auto& status = LocalDraft->local_projection().Status;
		const auto  manual = shown && !pressed && feedback_manual_files();
		const auto  hand   = manual ? core::manual_commit_choices(status) : std::vector<std::string>{ };
		const auto  head   = manual && status.Head ? hex(*status.Head) : std::string{ };
		if (FeedbackManualHead != head) {
			FeedbackManualFiles.clear();
			FeedbackManualHead = head;
		}
		std::erase_if(FeedbackManualFiles, [&hand](const auto& aPath) { return !std::ranges::binary_search(hand, aPath); });
		if (!shown) {
			FeedbackRespondButton->hide();
			return;
		}

		// The commit's words: what Implement drafted, until the author edits them.
		const auto& local = LocalDraft->local_projection();
		if (local.Suggestion && local.SuggestionRevision != FeedbackResponseSuggestion && !FeedbackResponseWordsEdited) {
			FeedbackResponseSuggestion = local.SuggestionRevision;
			FeedbackResponseSubject->setText(QString::fromStdString(local.Suggestion->Subject));
			FeedbackResponseDescription->setPlainText(QString::fromStdString(local.Suggestion->Description));
		}
		const auto plan = pressed ? std::optional<core::response_plan>{ } : feedback_response_plan();

		// What is shown: before the press the plan, after it each step.
		auto signature = std::string{ };
		// A held-back reply can keep the next preview on screen after a
		// successful press. Its choices belong to the next response. Keep
		// a separate, read-only list of what the last one actually sent.
		const auto  previous = !pressed && standing == core::response_standing::published;
		auto* const layout   = static_cast<QVBoxLayout*>(FeedbackResponseLines->layout());
		const auto  wordsOf  = [this](const core::response_step& aStep, const core::feedback_response_record& aRecord) -> QString {
			switch (aStep.Kind) {
			case core::response_step_kind::commit:
				return aRecord.Commit ? (aRecord.Commit->Files.size() == 1U ? tr("Commit 1 file: %1") : tr("Commit %1 files: %2").arg(aRecord.Commit->Files.size())).arg(QString::fromStdString(aRecord.Commit->Subject))
									  : tr("Commit");
			case core::response_step_kind::push:           return tr("Push to %1").arg(QString::fromStdString(aRecord.Branch));
			case core::response_step_kind::observe:        return tr("GitHub has the pushed commit");
			case core::response_step_kind::reply:          return tr("Reply to %1").arg(feedback_item_words(aStep.Subject));
			case core::response_step_kind::resolve:        return tr("Resolve %1").arg(feedback_item_words("thread:" + aStep.Subject));
			case core::response_step_kind::request_review: return tr("Ask @%1 to review again").arg(QString::fromStdString(aStep.Subject));
			}
			return { };
		};
		const auto stateWords = [](const core::response_step& aStep) -> QString {
			switch (aStep.State) {
			case core::response_step_state::waiting: return tr("waiting");
			case core::response_step_state::running: return tr("running");
			case core::response_step_state::done:    return tr("done");
			case core::response_step_state::failed:
				return aStep.Unknown    ? tr("no answer; GitHub is read before it is sent again")
					: aStep.Why.empty() ? tr("failed")
										: tr("failed: %1").arg(QString::fromStdString(aStep.Why));
			case core::response_step_state::not_run: return tr("not run");
			}
			return { };
		};
		if (pressed) {
			signature = "pressed:" + core::encode_feedback_response(*FeedbackResponse);
		} else if (plan) {
			signature = "plan:" + core::feedback_response_identity(*plan);
			for (const auto& path : hand) {
				signature += "\nfile:" + std::to_string(path.size()) + ":" + path;
			}
		}
		if (previous) {
			signature += "\nprevious:" + core::encode_feedback_response(*FeedbackResponse);
		}
		if (signature != FeedbackResponseLinesShown) {
			FeedbackResponseLinesShown = signature;
			while (auto* const item = layout->takeAt(0)) {
				if (auto* const widget = item->widget(); widget != nullptr) {
					widget->hide();
					widget->setParent(nullptr);
					widget->deleteLater();
				}
				delete item;
			}
			if (plan) {
				for (const auto& reply : plan->Replies) {
					const auto posted = core::response_reply_text(reply.Body, reply.Fixed, reply.Fixed ? "<this commit>" : "");
					auto       words  = reply.HeldBack ? tr("Held back, not posted: %1").arg(feedback_item_words(reply.Item))
													   : tr("Reply to %1: %2").arg(feedback_item_words(reply.Item), first_line(posted));
					if (!reply.HeldBack && reply.Fixed) {
						words += QStringLiteral(" ") + tr("(ends with the commit this press makes)");
					}
					auto* const line = plain_label(words, FeedbackResponseLines, QStringLiteral("workbenchFeedbackResponseReply"), reply.HeldBack);
					line->setProperty("bprFeedbackItem", QString::fromStdString(reply.Item));
					line->setToolTip(QString::fromStdString(core::response_reply_text(reply.Body, reply.Fixed, reply.Fixed ? "<the commit this press makes>" : "")));
					layout->addWidget(line);
				}
				const auto tick = [this, layout](const QString& aWords, const std::string& aName, const bool aTicked, std::function<void(bool)> aChanged) {
					// The box and its words beside it, which wrap: a check box's own
					// text never does, and a long path would pan the drawer.
					auto* const row  = new QWidget{ FeedbackResponseLines };
					auto* const line = new QHBoxLayout{ row };
					line->setContentsMargins(0, 0, 0, 0);
					line->setSpacing(4);
					auto* const box = new QCheckBox{ row };
					box->setObjectName(QStringLiteral("workbenchFeedbackResponseTick"));
					// Laid out by the macOS style's smaller rect, the words began
					// on the box's own edge.
					box->setAttribute(Qt::WA_LayoutUsesWidgetRect);
					box->setProperty("bprTick", QString::fromStdString(aName));
					box->setAccessibleName(aWords);
					box->setChecked(aTicked);
					auto* const words = new tick_words{ aWords, *box, row };
					line->addWidget(box, 0, Qt::AlignTop);
					line->addWidget(words, 1);
					connect(box, &QCheckBox::toggled, this, [this, changed = std::move(aChanged)](const bool aOn) {
						changed(aOn);
						present_feedback_response();
					});
					layout->addWidget(row);
				};
				for (const auto& path : hand) {
					tick(tr("Include %1 in this commit").arg(QString::fromStdString(path)), "file:" + path, std::ranges::find(FeedbackManualFiles, path) != FeedbackManualFiles.end(), [this, path](const bool aOn) {
						std::erase(FeedbackManualFiles, path);
						if (aOn) {
							FeedbackManualFiles.push_back(path);
						}
					});
				}
				for (const auto& choice : plan->Resolve) {
					tick(tr("Resolve %1").arg(feedback_item_words("thread:" + choice.Name)), "resolve:" + choice.Name, choice.Ticked, [this, name = choice.Name](const bool aOn) {
						std::erase(FeedbackResolveTicked, name);
						if (aOn) {
							FeedbackResolveTicked.push_back(name);
						}
					});
				}
				for (const auto& choice : plan->Rerequest) {
					tick(tr("Ask @%1 to review again").arg(QString::fromStdString(choice.Name)), "request:" + choice.Name, choice.Ticked, [this, name = choice.Name](const bool aOn) {
						if (!FeedbackRerequestTicked) {
							FeedbackRerequestTicked = core::default_rerequest(*FeedbackSource);
						}
						std::erase(*FeedbackRerequestTicked, name);
						if (aOn) {
							FeedbackRerequestTicked->push_back(name);
						}
					});
				}
			}
			if (previous) {
				auto* const heading = plain_label(tr("Last response published"), FeedbackResponseLines, QStringLiteral("workbenchFeedbackResponsePublished"), false);
				heading->setFont(FeedbackResponseHeading->font());
				heading->setContentsMargins(0, 6, 0, 0);
				layout->addWidget(heading);
			}
			if (pressed || previous) {
				for (const auto& step : FeedbackResponse->Steps) {
					auto* const line = plain_label(tr("%1: %2").arg(wordsOf(step, *FeedbackResponse), stateWords(step)), FeedbackResponseLines, QStringLiteral("workbenchFeedbackResponseStep"),
												   step.State != core::response_step_state::failed);
					line->setProperty("bprKind", QString::fromUtf8(core::stable_name(step.Kind).data()));
					line->setProperty("bprState", QString::fromUtf8(core::stable_name(step.State).data()));
					line->setProperty("bprSubject", QString::fromStdString(step.Subject));
					layout->addWidget(line);
				}
			}
		}

		// The commit and the push, from the plan, or from the press.
		const auto* const commit = pressed ? (FeedbackResponse->Commit ? &*FeedbackResponse->Commit : nullptr) : plan && plan->Commit ? &*plan->Commit
																																	  : nullptr;
		FeedbackResponseCommit->setVisible(commit != nullptr);
		FeedbackResponseSubject->setReadOnly(pressed);
		FeedbackResponseDescription->setReadOnly(pressed);
		if (commit != nullptr) {
			auto files = QStringList{ };
			for (const auto& path : commit->Files) {
				files.append(QString::fromStdString(path));
			}
			auto words = (commit->Files.size() == 1U ? tr("Commits 1 file through your own Git: %1.") : tr("Commits %1 files through your own Git: %2.").arg(commit->Files.size())).arg(files.join(QStringLiteral(", ")));
			if (!commit->LeftOut.empty()) {
				auto left = QStringList{ };
				for (const auto& path : commit->LeftOut) {
					left.append(QString::fromStdString(path));
				}
				words += QStringLiteral(" ") + tr("Not included, left as they are: %1.").arg(left.join(QStringLiteral(", ")));
			}
			FeedbackResponseFiles->setText(words);
		}
		const auto pushes = pressed ? std::ranges::any_of(FeedbackResponse->Steps, [](const core::response_step& aStep) { return aStep.Kind == core::response_step_kind::push; })
									: plan && core::response_pushes(*plan);
		const auto branch = QString::fromStdString(pressed ? FeedbackResponse->Branch : plan ? plan->Branch
																							 : std::string{ });
		const auto count  = (plan ? plan->Unpushed : 0U) + (commit != nullptr && !pressed ? 1U : 0U);
		FeedbackResponsePush->setVisible(pushes);
		FeedbackResponsePush->setText(pressed ? tr("Pushes to %1, never forced; the replies are posted once GitHub has the commit.").arg(branch)
											  : (count == 1U ? tr("Pushes 1 commit to %1, never forced; the replies are posted once GitHub has it.").arg(branch)
															 : tr("Pushes %1 commits to %2, never forced; the replies are posted once GitHub has them.").arg(count).arg(branch)));
		FeedbackResponseHeading->setText(standing == core::response_standing::published && pressed ? tr("Published")
											 : pressed                                             ? tr("Publishing the response")
											 : pushes                                              ? tr("What Push and post replies sends")
																								   : tr("What Post replies sends"));

		// The note: what failed and what to do, or what was published.
		auto note = FeedbackResponseWords;
		if (note.isEmpty() && pressed && standing == core::response_standing::stopped) {
			note = core::response_needs_read(*FeedbackResponse) ? tr("An answer from GitHub was lost. Resume reads GitHub first and sends only what it does not have.")
																: tr("Stopped. What was done stays done; Resume sends only the rest.");
		}
		FeedbackResponseNote->setText(note);
		FeedbackResponseNote->setVisible(!note.isEmpty());

		// The press: P26's words, Resume for a stopped response, nothing while one runs.
		const auto running = standing == core::response_standing::running && pressed;
		const auto stopped = standing == core::response_standing::stopped && pressed;
		const auto sends   = plan && core::response_sends(*plan) && (!plan->Commit || !FeedbackResponseSubject->text().trimmed().isEmpty());
		FeedbackRespondButton->setVisible(onResult || running || stopped);
		FeedbackRespondButton->setText(running ? tr("Publishing…") : stopped ? tr("Resume")
										   : pushes                          ? tr("Push and post replies")
																			 : tr("Post replies"));
		FeedbackRespondButton->setEnabled(!running && (stopped || sends));
		FeedbackRespondButton->setToolTip(stopped                                                                           ? tr("Send only what was not sent. GitHub is read first when an answer was lost.")
											  : plan && plan->Commit && FeedbackResponseSubject->text().trimmed().isEmpty() ? tr("Write the commit's subject first.")
											  : pushes                                                                      ? tr("Commit the files shown through your own Git, push them, then post each reply not held back, resolve what you ticked and ask "
																																 "the reviewers you ticked to review again.")
																															: tr("Post each reply not held back, resolve what you ticked and ask the reviewers you ticked to review again."));
	}

	void workbench_window::publish_feedback_response()
	{
		const auto standing = FeedbackResponse ? core::response_standing_of(*FeedbackResponse) : core::response_standing::none;
		if (standing == core::response_standing::running) {
			return;
		}
		FeedbackResponseWords.clear();
		if (standing == core::response_standing::stopped && !FeedbackResponseNewPress) {
			// Resume: what a read of GitHub and the worktree finds done is not sent again.
			auto resume = [self = QPointer<workbench_window>{ this }, draft = FeedbackResponseDraft, pressed = *FeedbackResponse](std::optional<core::response_observed> aRead) {
				if (self.isNull() || self->FeedbackResponseDraft != draft || self->FeedbackResponse != pressed || self->LocalDraft == nullptr) {
					return;
				}
				auto        observed = aRead.value_or(core::response_observed{ });
				const auto& local    = self->LocalDraft->local_projection();
				const auto& record   = *self->FeedbackResponse;
				const auto& branch   = local.Subject.HostedBranch.empty() ? local.Subject.Branch : local.Subject.HostedBranch;
				const auto& expected = record.Made.empty() ? record.Head : record.Made;
				if (record.Branch != branch || (!expected.empty() && (!local.Status.Head || hex(*local.Status.Head) != expected))) {
					self->FeedbackResponseWords    = tr("The branch changed. Review the new plan before sending.");
					self->FeedbackResponseNewPress = true;
					self->present_feedback_response();
					return;
				}
				observed.Drafts.clear();
				for (const auto& entry : self->RepliesShown.Entries) {
					observed.Drafts.push_back({ .Thread = entry.Thread, .Draft = entry.Id.value(), .Revision = entry.Revision, .Body = entry.Body, .HeldBack = entry.HeldBack });
				}
				if (!aRead && self->FeedbackResponseGitHub.Read) {
					self->FeedbackResponseWords = tr("GitHub could not be read. Try Resume again.");
					self->present_feedback_response();
					return;
				}
				const auto read   = aRead.has_value() || !core::response_needs_read(*self->FeedbackResponse);
				auto       result = core::resume_feedback_response(*self->FeedbackResponse, read ? std::optional{ observed } : std::nullopt);
				if (!result) {
					self->FeedbackResponseWords = result.error() == core::response_resume_refusal::changed
						? tr("A reply changed since you pressed. Press again to send what is there now.")
						: tr("GitHub could not be read, so nothing was sent again. Try Resume again.");
					if (result.error() == core::response_resume_refusal::changed) {
						self->FeedbackResponseNewPress = true;
					}
					self->present_feedback_response();
					return;
				}
				self->FeedbackResponse = std::move(*result);
				self->advance_feedback_response();
			};
			if (FeedbackResponseGitHub.Read) {
				FeedbackResponseGitHub.Read(*FeedbackResponse, [self = QPointer<workbench_window>{ this }, then = std::move(resume)](std::optional<core::response_observed> aRead) mutable {
					if (!self.isNull()) {
						QMetaObject::invokeMethod(self.data(), [after = std::move(then), found = std::move(aRead)]() mutable { after(std::move(found)); }, Qt::QueuedConnection);
					}
				});
			} else {
				resume(std::nullopt);
			}
			return;
		}
		const auto plan = feedback_response_plan();
		if (!plan || !core::response_sends(*plan) || (plan->Commit && FeedbackResponseSubject->text().trimmed().isEmpty())) {
			return;
		}
		FeedbackResponseNewPress = false;
		FeedbackManualFiles.clear();
		FeedbackResponse = core::begin_feedback_response(*plan, QDateTime::currentMSecsSinceEpoch());
		advance_feedback_response();
	}

	void workbench_window::advance_feedback_response()
	{
		if (!FeedbackResponse) {
			return;
		}
		if (const auto next = core::next_response_step(*FeedbackResponse)) {
			run_feedback_response_step(*next);
			return;
		}
		if (FeedbackResponseLocal.Record) {
			FeedbackResponseLocal.Record(*FeedbackResponse, { });
		}
		if (core::response_standing_of(*FeedbackResponse) == core::response_standing::published) {
			FeedbackResolveTicked.clear();
			FeedbackRerequestTicked.reset();
			FeedbackResponseWordsEdited = false;
		}
		present_author_feedback();
	}

	auto workbench_window::feedback_response_answer_for(const std::size_t aStep) -> feedback_response_answer
	{
		return [self = QPointer<workbench_window>{ this }, aStep](const core::response_outcome aOutcome, std::string aWhy) {
			if (self.isNull()) {
				return;
			}
			// On the window's own turn, never inside the caller's.
			QMetaObject::invokeMethod(
				self.data(),
				[self, aStep, aOutcome, why = std::move(aWhy)]() mutable {
					if (!self.isNull()) {
						self->settle_feedback_response(aStep, aOutcome, std::move(why));
					}
				},
				Qt::QueuedConnection);
		};
	}

	void workbench_window::run_feedback_response_step(const std::size_t aStep)
	{
		FeedbackResponse = core::start_response_step(std::move(*FeedbackResponse), aStep);
		present_feedback_response();
		if (!FeedbackResponseLocal.Record) {
			settle_feedback_response(aStep, core::response_outcome::failed, tr("The response could not be saved.").toStdString());
			return;
		}
		// Journal the running step before starting any Git or GitHub effect.
		FeedbackResponseLocal.Record(*FeedbackResponse, [self = QPointer<workbench_window>{ this }, aStep, draft = FeedbackResponseDraft, record = *FeedbackResponse](bool aSaved) {
			if (!self || self->FeedbackResponseDraft != draft || self->FeedbackResponse != record) {
				return;
			}
			if (!aSaved) {
				self->settle_feedback_response(aStep, core::response_outcome::failed, tr("The response could not be saved.").toStdString());
				return;
			}
			self->perform_feedback_response_step(aStep, false);
		});
	}

	void workbench_window::perform_feedback_response_step(const std::size_t aStep, const bool aChecked)
	{
		const auto  step  = FeedbackResponse->Steps[aStep];
		const auto& local = LocalDraft->local_projection();
		const auto  fail  = [this, aStep](const QString& aWhy) { settle_feedback_response(aStep, core::response_outcome::failed, aWhy.toStdString()); };
		const auto  begin = [this](const feedback_response_phase aPhase) {
			FeedbackResponsePhase    = aPhase;
			FeedbackResponseLocalRan = false;
		};
		if (step.Kind == core::response_step_kind::push || step.Kind == core::response_step_kind::observe) {
			if (!local.Status.Head || local.Status.Branch != local.Subject.Branch || hex(*local.Status.Head) != core::response_head(*FeedbackResponse)) {
				FeedbackResponseNewPress = true;
				FeedbackResponseWords    = tr("The branch changed. Review the new plan before sending.");
				fail(FeedbackResponseWords);
				return;
			}
		}
		switch (step.Kind) {
		case core::response_step_kind::commit: {
			if (!FeedbackResponse->Head.empty() && (!local.Status.Head || hex(*local.Status.Head) != FeedbackResponse->Head)) {
				FeedbackResponseNewPress = true;
				FeedbackResponseWords    = tr("The branch changed. Review the new plan before sending.");
				fail(FeedbackResponseWords);
				return;
			}
			if (!FeedbackResponseLocal.Commit || !FeedbackResponse->Commit) {
				fail(tr("Your own Git is not set up for this worktree."));
				return;
			}
			auto request = core::local_commit_request{ .Subject = FeedbackResponse->Commit->Subject, .Description = FeedbackResponse->Commit->Description, .Only = FeedbackResponse->Commit->Files };
			if (const auto decided = core::decide_commit(local.Status, request, local.HeadOnHost, local.Subject.Branch); !decided) {
				fail(decided.error() == core::local_commit_refusal::no_subject ? tr("the commit has no subject")
						 : decided.error() == core::local_commit_refusal::not_changed
						 ? tr("a file to commit has no change now")
						 : tr("Git cannot commit here (%1)").arg(QString::fromUtf8(core::name(decided.error()).data())));
				return;
			}
			FeedbackResponseHeadBefore = local.Status.Head;
			begin(feedback_response_phase::committing);
			FeedbackResponseLocal.Commit(std::move(request));
			return;
		}
		case core::response_step_kind::push:
			if (pushed_now(local)) {
				settle_feedback_response(aStep, core::response_outcome::done, { });
			} else if (local.Push.Offered && FeedbackResponseLocal.Push) {
				begin(feedback_response_phase::pushing);
				FeedbackResponseLocal.Push(*local.Status.Head);
			} else if (!aChecked && FeedbackResponseLocal.CheckAgain) {
				// Decided on GitHub's branch as it is now, never on an older read.
				begin(feedback_response_phase::checking);
				FeedbackResponseLocal.CheckAgain();
			} else {
				fail(local.Push.State == core::local_push_state::behind || local.Push.State == core::local_push_state::diverged || local.Push.State == core::local_push_state::unknown_tip
						 ? tr("GitHub has commits this branch does not, so nothing was pushed or posted")
						 : tr("the branch cannot be pushed now"));
			}
			return;
		case core::response_step_kind::observe:
			if (!pushed_now(local)) {
				if (!aChecked && FeedbackResponseLocal.CheckAgain) {
					begin(feedback_response_phase::checking);
					FeedbackResponseLocal.CheckAgain();
				} else {
					FeedbackResponsePhase = feedback_response_phase::none;
					fail(tr("GitHub's branch is not at your commit"));
				}
				return;
			}
			if (FeedbackResponseGitHub.Observe) {
				begin(feedback_response_phase::github);
				FeedbackResponseGitHub.Observe(hex(*local.Status.Head), feedback_response_answer_for(aStep));
			} else {
				fail(tr("The pull request head could not be confirmed."));
			}
			return;
		case core::response_step_kind::reply:
			if (!FeedbackSource || !core::response_thread_current(step, FeedbackSource->Threads)) {
				FeedbackResponseNewPress = true;
				FeedbackResponseWords    = tr("The conversation changed. Review the new comment before sending.");
				fail(FeedbackResponseWords);
				return;
			}
			if (!FeedbackResponseGitHub.Reply) {
				fail(tr("sign in to GitHub to post replies"));
				return;
			}
			begin(feedback_response_phase::github);
			FeedbackResponseGitHub.Reply(step, core::response_reply_text(step.Text, step.Fixed, FeedbackResponse->Made), feedback_response_answer_for(aStep));
			return;
		case core::response_step_kind::resolve:
			if (!FeedbackResponseGitHub.Resolve) {
				fail(tr("sign in to GitHub to resolve conversations"));
				return;
			}
			begin(feedback_response_phase::github);
			FeedbackResponseGitHub.Resolve(step.Subject, feedback_response_answer_for(aStep));
			return;
		case core::response_step_kind::request_review:
			if (!FeedbackResponseGitHub.Request) {
				fail(tr("sign in to GitHub to request reviews"));
				return;
			}
			begin(feedback_response_phase::github);
			FeedbackResponseGitHub.Request(step.Subject, feedback_response_answer_for(aStep));
			return;
		}
	}

	void workbench_window::settle_feedback_response(const std::size_t aStep, const core::response_outcome aOutcome, std::string aWhy, std::string aMade)
	{
		if (!FeedbackResponse || aStep >= FeedbackResponse->Steps.size() || FeedbackResponse->Steps[aStep].State != core::response_step_state::running) {
			return;
		}
		FeedbackResponsePhase = feedback_response_phase::none;
		FeedbackResponse      = core::settle_response_step(std::move(*FeedbackResponse), aStep, aOutcome, std::move(aWhy), std::move(aMade));
		advance_feedback_response();
	}

	void workbench_window::follow_feedback_response_local()
	{
		if (LocalDraft == nullptr || !FeedbackResponse || FeedbackResponsePhase == feedback_response_phase::none || FeedbackResponsePhase == feedback_response_phase::github) {
			return;
		}
		const auto running = std::ranges::find_if(FeedbackResponse->Steps, [](const core::response_step& aStep) { return aStep.State == core::response_step_state::running; });
		if (running == FeedbackResponse->Steps.end()) {
			FeedbackResponsePhase = feedback_response_phase::none;
			return;
		}
		const auto  step  = static_cast<std::size_t>(running - FeedbackResponse->Steps.begin());
		const auto& local = LocalDraft->local_projection();
		if (local.Running != application::local_changes_operation::none) {
			FeedbackResponseLocalRan = true;
			return;
		}
		if (local.Declined) {
			settle_feedback_response(step, core::response_outcome::failed, tr("you chose to run Git yourself; nothing was sent").toStdString());
			return;
		}
		const auto rejected = local.Failure && local.Failure->RefusedBeforeRunning
			&& ((FeedbackResponsePhase == feedback_response_phase::committing && local.Failure->Operation == application::local_changes_operation::committing)
				|| (FeedbackResponsePhase == feedback_response_phase::pushing && local.Failure->Operation == application::local_changes_operation::pushing));
		if (rejected) {
			if (FeedbackResponsePhase == feedback_response_phase::committing) {
				FeedbackResponseNewPress = true;
				FeedbackResponseWords    = QString::fromStdString(local.Failure->Message);
			}
			settle_feedback_response(step, core::response_outcome::failed, local.Failure->Message);
			return;
		}
		if (!FeedbackResponseLocalRan) {
			// The one-time question, or the press not yet taken up.
			return;
		}
		switch (FeedbackResponsePhase) {
		case feedback_response_phase::committing:
			if (local.Failure && local.Failure->Operation == application::local_changes_operation::committing) {
				settle_feedback_response(step, core::response_outcome::failed,
										 local.Failure->Message.empty() ? tr("the commit was refused").toStdString() : tr("the commit was refused: %1").arg(QString::fromStdString(local.Failure->Message)).toStdString());
			} else if (local.Status.Head && local.Status.Head != FeedbackResponseHeadBefore) {
				settle_feedback_response(step, core::response_outcome::done, { }, hex(*local.Status.Head));
			} else {
				settle_feedback_response(step, core::response_outcome::failed, tr("no commit was made").toStdString());
			}
			return;
		case feedback_response_phase::pushing:
			if (local.Status.Head && hex(*local.Status.Head) != core::response_head(*FeedbackResponse)) {
				FeedbackResponseNewPress = true;
				FeedbackResponseWords    = tr("The branch changed. Review the new plan before sending.");
				settle_feedback_response(step, core::response_outcome::failed, FeedbackResponseWords.toStdString());
			} else if (local.Failure && local.Failure->Operation == application::local_changes_operation::pushing) {
				settle_feedback_response(step, core::response_outcome::failed,
										 local.Failure->RefusedBeforeRunning  ? tr("GitHub has commits this branch does not, so nothing was pushed or posted").toStdString()
											 : local.Failure->Message.empty() ? tr("the push failed").toStdString()
																			  : tr("the push failed: %1").arg(QString::fromStdString(local.Failure->Message)).toStdString());
			} else {
				settle_feedback_response(step, core::response_outcome::done, { });
			}
			return;
		case feedback_response_phase::checking:
			// GitHub's branch was read again: the same step decides again.
			perform_feedback_response_step(step, true);
			return;
		case feedback_response_phase::none:
		case feedback_response_phase::github: return;
		}
	}
} // namespace bpr::qt
