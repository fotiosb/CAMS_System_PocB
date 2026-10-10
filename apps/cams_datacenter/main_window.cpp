#include "main_window.h"

#include "issue_group.h"
#include "log_pane.h"
#include "root_group.h"
#include "task_runner.h"
#include "verifier_group.h"

#include "cams/log.h"
#include "cams/paths.h"

#include <QCloseEvent>
#include <QGroupBox>
#include <QMessageBox>
#include <QSplitter>
#include <QVBoxLayout>

namespace datacenter {

MainWindow::MainWindow(cams::Logger& logger, QWidget* parent)
    : QMainWindow(parent), runner_(new TaskRunner(this))
{
    setWindowTitle(tr("CAMS Data Center"));

    const cams::DataLayout layout = cams::DataLayout::standard();
    auto* splitter = new QSplitter(Qt::Vertical, this);

    auto* top = new QWidget(splitter);
    root_ = new RootGroup(layout, logger, *runner_, top);
    issue_ = new IssueGroup(layout, logger, *runner_, top);
    verifier_ = new VerifierGroup(layout, logger, top);
    auto* topColumn = new QVBoxLayout(top);
    topColumn->addWidget(root_);
    topColumn->addWidget(issue_);
    topColumn->addWidget(verifier_, 1);

    auto* logBox = new QGroupBox(tr("Log"), splitter);
    auto* logColumn = new QVBoxLayout(logBox);
    logColumn->addWidget(new LogPane(logger, logBox));

    splitter->addWidget(top);
    splitter->addWidget(logBox);
    splitter->setStretchFactor(0, 0);
    splitter->setStretchFactor(1, 1);
    setCentralWidget(splitter);
    resize(960, 1000);

    connect(root_, &RootGroup::rootReadyChanged, issue_, &IssueGroup::setRootReady);

    logger.info("datacenter", "window started");
    root_->refresh();
    issue_->refreshReaders();
    verifier_->start();
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (runner_->busy()) {
        QMessageBox::information(this, windowTitle(), tr("Card work is in progress. Close the window when it has finished."));
        event->ignore();
        return;
    }
    event->accept();
}

} // namespace datacenter
