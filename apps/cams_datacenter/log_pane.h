#pragma once

#include <QPlainTextEdit>

namespace cams {
class Logger;
}

namespace datacenter {

// Read-only view of the log lines written during this session (the same lines go to datacenter.log).
class LogPane : public QPlainTextEdit {
    Q_OBJECT

public:
    // Attaches itself as the logger's sink; detaches on destruction.
    explicit LogPane(cams::Logger& logger, QWidget* parent = nullptr);
    ~LogPane() override;

private:
    void appendLine(const QString& line);

    cams::Logger& logger_;
};

} // namespace datacenter
