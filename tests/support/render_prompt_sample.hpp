#ifndef BPR_TESTS_SUPPORT_RENDER_PROMPT_SAMPLE_HPP
#define BPR_TESTS_SUPPORT_RENDER_PROMPT_SAMPLE_HPP

/// \file
/// \brief Optional offscreen evidence for the prompt editor and answers
/// under RFC-BPR-0129. Only the widget in the fixture is rendered.

#include <QDir>
#include <QPixmap>
#include <QWidget>

#include <stdexcept>

namespace bpr::tests {
	inline void render_prompt_sample(QWidget& aWidget, const QString& aName)
	{
		const auto root = qEnvironmentVariable("BPR_PROMPT_RENDER_ROOT");
		if (!root.isEmpty() && !aWidget.grab().save(QDir{ root }.filePath(aName + QStringLiteral(".png")))) {
			throw std::runtime_error{ "Could not render " + aName.toStdString() };
		}
	}
}

#endif
