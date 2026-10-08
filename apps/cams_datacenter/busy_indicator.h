#pragma once

#include <QWidget>

class QLabel;
class QProgressBar;

namespace datacenter {

class TaskRunner;

// An indeterminate progress bar and the current activity, shown while the runner is busy.
class BusyIndicator : public QWidget {
    Q_OBJECT

public:
    explicit BusyIndicator(TaskRunner& runner, QWidget* parent = nullptr);

private:
    QProgressBar* bar_;
    QLabel* activity_;
};

} // namespace datacenter
