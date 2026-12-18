#include "bpr/qt/author_source_line.hpp"

#include "bpr/qt/quiet_push_button.hpp"

#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QPushButton>
#include <QSizePolicy>
#include <QStringList>

#include <string>
#include <utility>

namespace bpr::qt {
	namespace {
		[[nodiscard]] auto text_of(const std::string& aText) -> QString
		{
			return QString::fromStdString(aText);
		}

		/// The amber the status bar counts uncommitted files and unpushed
		/// commits in, by the ground it is read on.
		[[nodiscard]] auto attention_ink(const QPalette& aPalette) -> QString
		{
			return aPalette.color(QPalette::Window).lightness() < 128 ? QStringLiteral("#d29922") : QStringLiteral("#9a6700");
		}

		[[nodiscard]] auto whole_commit(const QString& aName, const std::optional<core::git_commit_oid>& aCommit) -> QString
		{
			return aCommit ? QStringLiteral("%1 %2").arg(aName, QString::fromUtf8(core::canonical_hex(*aCommit).view())) : QString{ };
		}
	} // namespace

	author_source_line::author_source_line(QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("authorSourceLine"));
		setAccessibleName(QStringLiteral("What this diff compares"));
		auto* const row = new QHBoxLayout{ this };
		row->setContentsMargins(10, 4, 8, 5);
		row->setSpacing(10);
		Words = new QLabel{ this };
		Words->setObjectName(QStringLiteral("authorSourceWords"));
		Words->setTextFormat(Qt::RichText);
		Words->setWordWrap(true);
		Words->setTextInteractionFlags(Qt::TextSelectableByMouse);
		// A wrapped label is as tall as its words at its width.
		auto policy = QSizePolicy{ QSizePolicy::Expanding, QSizePolicy::Preferred };
		policy.setHeightForWidth(true);
		Words->setSizePolicy(policy);
		row->addWidget(Words, 1);
		Offer = new quiet_push_button{ this };
		Offer->setObjectName(QStringLiteral("authorSourceOffer"));
		Offer->hide();
		row->addWidget(Offer, 0, Qt::AlignTop);
		connect(Offer, &QPushButton::clicked, this, [this] {
			switch (Source.Offer) {
			case core::author_source_offer::none: break;
			case core::author_source_offer::refresh:
				if (Refresh) {
					Refresh();
				}
				break;
			case core::author_source_offer::fetch_and_update:
				if (FetchAndUpdate) {
					FetchAndUpdate();
				}
				break;
			}
		});
		restyle();
	}

	void author_source_line::present(const core::author_source& aSource)
	{
		if (aSource == Source && !Words->text().isEmpty()) {
			return;
		}
		Source = aSource;
		restyle();
	}

	void author_source_line::set_gestures(std::function<void()> aRefresh, std::function<void()> aFetchAndUpdate)
	{
		Refresh        = std::move(aRefresh);
		FetchAndUpdate = std::move(aFetchAndUpdate);
	}

	auto author_source_line::text() const -> QString
	{
		const auto words = core::author_source_words_of(Source);
		return words.Standing.empty() ? text_of(words.Compares) : text_of(words.Compares) + QLatin1Char{ ' ' } + text_of(words.Standing);
	}

	void author_source_line::changeEvent(QEvent* const aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (aEvent->type() == QEvent::PaletteChange || aEvent->type() == QEvent::FontChange || aEvent->type() == QEvent::StyleChange) {
			restyle();
		}
	}

	void author_source_line::paintEvent(QPaintEvent* const aEvent)
	{
		QWidget::paintEvent(aEvent);
		// One hairline between the line and the code under it.
		auto painter = QPainter{ this };
		painter.setPen(palette().color(QPalette::Mid));
		painter.drawLine(0, height() - 1, width(), height() - 1);
	}

	void author_source_line::restyle()
	{
		if (Words == nullptr || Offer == nullptr) {
			return;
		}
		const auto words    = core::author_source_words_of(Source);
		const auto compares = text_of(words.Compares).toHtmlEscaped();
		const auto standing = text_of(words.Standing).toHtmlEscaped();
		// The second sentence is quiet while nothing is asked of the author,
		// and amber where the capture or GitHub's head differs.
		const auto quiet = palette().color(QPalette::PlaceholderText).name(QColor::HexArgb);
		const auto ink   = Source.Attention ? attention_ink(palette()) : quiet;
		Words->setText(standing.isEmpty() ? compares : QStringLiteral("%1 <span style=\"color:%2\">%3</span>").arg(compares, ink, standing));
		Words->setAccessibleName(text());
		// The whole commits, for whoever wants to copy one.
		auto       whole = QStringList{ };
		const auto add   = [&whole](const QString& aLine) {
			if (!aLine.isEmpty()) {
				whole << aLine;
			}
		};
		add(whole_commit(Source.OnDisk ? QStringLiteral("Local branch") : QStringLiteral("Captured at"), Source.Right));
		add(whole_commit(QStringLiteral("Compared with"), Source.Left));
		add(whole_commit(QStringLiteral("GitHub head"), Source.Hosted.PullRequest));
		Words->setToolTip(whole.join(QLatin1Char{ '\n' }));
		const auto offered = Source.Offer != core::author_source_offer::none;
		Offer->setText(text_of(words.Offer));
		Offer->setAccessibleName(text_of(words.Offer));
		switch (Source.Offer) {
		case core::author_source_offer::none: Offer->setToolTip(QString{ }); break;
		case core::author_source_offer::refresh:
			Offer->setToolTip(QStringLiteral("Read the worktree again and show what it holds now."));
			break;
		case core::author_source_offer::fetch_and_update:
			Offer->setToolTip(QStringLiteral("Fetch the pull request's head and fast-forward your branch."));
			break;
		}
		Offer->setAccessibleDescription(Source.Offer == core::author_source_offer::fetch_and_update
											? QStringLiteral("Fetch the pull request's head and fast-forward your branch to it. It needs a clean tree. Nothing is merged, reset, stashed or forced.")
											: Offer->toolTip());
		Offer->setVisible(offered);
		updateGeometry();
		update();
	}
} // namespace bpr::qt
