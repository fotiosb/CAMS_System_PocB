#pragma once

#include <QMainWindow>

namespace cams {
class Logger;
}

namespace datacenter {

class IssueGroup;
class RootGroup;
class TaskRunner;
class VerifierGroup;

// The Data Center window: trust root, card issuance, the login verifier and the log pane.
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
    VerifierGroup* verifier_;
};

} // namespace datacenter
