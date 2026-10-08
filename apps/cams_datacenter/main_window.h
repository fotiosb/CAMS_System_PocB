#pragma once

#include <QMainWindow>

namespace cams {
class Logger;
}

namespace datacenter {

class IssueGroup;
class RootGroup;
class TaskRunner;

// The Data Center window: trust root, card issuance and the log pane.
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(cams::Logger& logger, QWidget* parent = nullptr);

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    TaskRunner* runner_;
    RootGroup* root_;
    IssueGroup* issue_;
};

} // namespace datacenter
