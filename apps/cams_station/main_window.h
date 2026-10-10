#pragma once

#include "result_dialog.h"

#include "cams/station.h"
#include "cams/station_session.h"

#include <QMainWindow>
#include <QPointer>

#include <memory>
#include <vector>

class QComboBox;
class QLabel;
class QLineEdit;
class QProgressBar;
class QPushButton;

namespace cams {
class Logger;
}

namespace station {

class CardWatcher;
class PinDialog;

// The clinician login window. The flow itself lives in cams::StationSession; this window watches the
// selected reader, shows the dialogs the session asks for and runs LoginService off the GUI thread.
class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(cams::Logger& logger, QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent* event) override;

private:
    void refreshReaders();
    void watchSelectedReader();
    void apply(const std::vector<cams::StationAction>& actions);
    void openPinDialog();
    void closePinDialog();
    void startLogin(const cams::DatacenterAddress& address);
    void showResult(ResultDialog::Tone tone, const QString& headline, const QString& detail);
    void updateView();

    cams::Logger& logger_;
    cams::LoginService login_;
    cams::StationSession session_;
    QComboBox* reader_;
    QPushButton* refresh_;
    QLineEdit* address_;
    QLabel* status_;
    QProgressBar* busy_;
    std::unique_ptr<CardWatcher> watcher_;
    quint64 generation_ = 0; // drops events still queued from a previous watcher
    bool watching_ = false;   // the current watcher has reported the reader's initial state
    bool loginRunning_ = false;
    QPointer<PinDialog> pinDialog_;
    QString pin_; // from the PIN dialog to the login that follows it
    QPointer<ResultDialog> resultDialog_;
};

} // namespace station
