#include "log_pane.h"

#include "qt_text.h"

#include "cams/log.h"

#include <QFontDatabase>
#include <QMetaObject>
#include <QScrollBar>

namespace datacenter {

namespace {

constexpr int kMaxLines = 5000;

} // namespace

LogPane::LogPane(cams::Logger& logger, QWidget* parent) : QPlainTextEdit(parent), logger_(logger)
{
    setReadOnly(true);
    setLineWrapMode(QPlainTextEdit::NoWrap);
    setMaximumBlockCount(kMaxLines);
    setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));

    // Lines may come from worker threads; append them on the GUI thread.
    logger_.setSink([this](const std::string& line) {
        QMetaObject::invokeMethod(this, [this, text = qs(line)] { appendLine(text); }, Qt::QueuedConnection);
    });
}

LogPane::~LogPane()
{
    logger_.setSink({});
}

void LogPane::appendLine(const QString& line)
{
    QScrollBar* bar = verticalScrollBar();
    const bool atEnd = bar->value() == bar->maximum();
    appendPlainText(line);
    if (atEnd) bar->setValue(bar->maximum());
}

} // namespace datacenter
