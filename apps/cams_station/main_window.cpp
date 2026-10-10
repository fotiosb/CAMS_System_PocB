#include "main_window.h"

#include "card_watcher.h"
#include "pin_dialog.h"
#include "qt_text.h"

#include "cams/log.h"
#include "cams/pcsc.h"

#include <QCloseEvent>
#include <QComboBox>
#include <QFormLayout>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QProgressBar>
#include <QPushButton>
#include <QVBoxLayout>
#include <QtConcurrent/QtConcurrentRun>

namespace station {

namespace {

constexpr char kComponent[] = "station";
constexpr char kPreferredReader[] = "Lenovo";

} // namespace

MainWindow::MainWindow(cams::Logger& logger, QWidget* parent)
    : QMainWindow(parent), logger_(logger), login_(logger), session_(logger), reader_(new QComboBox(this)),
      refresh_(new QPushButton(tr("Refresh"), this)),
      address_(new QLineEdit(QStringLiteral("%1:%2").arg(QString::fromLatin1(cams::proto::kDefaultHost))
                                 .arg(cams::proto::kDefaultPort),
                             this)),
      status_(new QLabel(this)), busy_(new QProgressBar(this))
{
    setWindowTitle(QStringLiteral("CAMS Clinician Login (demo)"));

    reader_->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    status_->setTextFormat(Qt::PlainText);
    status_->setAlignment(Qt::AlignCenter);
    status_->setWordWrap(true);
    status_->setMinimumHeight(120);
    QFont font = status_->font();
    font.setPointSizeF(font.pointSizeF() * 2.2);
    font.setBold(true);
    status_->setFont(font);
    busy_->setRange(0, 0);
    busy_->setTextVisible(false);
    busy_->setVisible(false);

    auto* readerRow = new QHBoxLayout;
    readerRow->addWidget(reader_, 1);
    readerRow->addWidget(refresh_);
    auto* settings = new QFormLayout;
    settings->addRow(tr("Reader:"), readerRow);
    settings->addRow(tr("Data Center:"), address_);

    auto* central = new QWidget(this);
    auto* column = new QVBoxLayout(central);
    column->addLayout(settings);
    column->addWidget(status_, 1);
    column->addWidget(busy_);
    setCentralWidget(central);
    resize(640, 360);

    connect(refresh_, &QPushButton::clicked, this, &MainWindow::refreshReaders);
    connect(reader_, &QComboBox::currentIndexChanged, this, &MainWindow::watchSelectedReader);

    logger_.info(kComponent, "window started");
    refreshReaders(); // starts watching the preselected reader
}

MainWindow::~MainWindow() = default;

void MainWindow::closeEvent(QCloseEvent* event)
{
    if (loginRunning_) {
        QMessageBox::information(this, windowTitle(), tr("A login is in progress. Close the window when it has finished."));
        event->ignore();
        return;
    }
    event->accept();
}

void MainWindow::refreshReaders()
{
    const QString previous = reader_->currentText();
    std::vector<cams::ReaderInfo> readers;
    try {
        readers = cams::pcsc::Context().listReaders();
    } catch (const cams::Error& e) {
        logger_.warn(kComponent, std::string("cannot list readers: ") + e.what());
    }

    {
        const QSignalBlocker blocker(reader_);
        reader_->clear();
        for (const cams::ReaderInfo& reader : readers) reader_->addItem(qs(reader.name));
        int index = reader_->findText(previous);
        if (index < 0) index = reader_->findText(QString::fromLatin1(kPreferredReader), Qt::MatchContains);
        if (index < 0 && reader_->count() > 0) index = 0;
        reader_->setCurrentIndex(index);
    }
    if (reader_->currentText() != previous) watchSelectedReader();
    updateView();
}

void MainWindow::watchSelectedReader()
{
    watcher_.reset();
    watching_ = false;
    const quint64 generation = ++generation_;
    const QString reader = reader_->currentText();
    if (!reader.isEmpty()) {
        watcher_ = std::make_unique<CardWatcher>(utf8(reader));
        connect(watcher_.get(), &CardWatcher::started, this, [this, generation, reader](bool cardPresent) {
            if (generation != generation_) return;
            watching_ = true;
            apply(session_.start(utf8(reader), cardPresent));
        });
        connect(watcher_.get(), &CardWatcher::cardInserted, this, [this, generation] {
            if (generation == generation_) apply(session_.cardInserted());
        });
        connect(watcher_.get(), &CardWatcher::cardRemoved, this, [this, generation] {
            if (generation == generation_) apply(session_.cardRemoved());
        });
    }
    updateView();
}

void MainWindow::apply(const std::vector<cams::StationAction>& actions)
{
    using Kind = cams::StationAction::Kind;
    for (const cams::StationAction& action : actions) {
        switch (action.kind) {
        case Kind::OpenPinDialog: openPinDialog(); break;
        case Kind::ClosePinDialog: closePinDialog(); break;
        case Kind::StartLogin: startLogin(action.address); break;
        case Kind::ShowSuccess:
            showResult(ResultDialog::Tone::Success, QStringLiteral("Successfully logged in"), qs(action.text));
            break;
        case Kind::ShowFailure:
            showResult(ResultDialog::Tone::Failure, QStringLiteral("Failed login Attempt"), qs(action.text));
            break;
        case Kind::ShowLoggedOut:
            showResult(ResultDialog::Tone::Neutral, QStringLiteral("Clinician logged out"), {});
            break;
        }
    }
    updateView();
}

void MainWindow::openPinDialog()
{
    if (resultDialog_) resultDialog_->close();
    closePinDialog();
    auto* dialog = new PinDialog(this);
    pinDialog_ = dialog;
    connect(dialog, &QDialog::finished, this, [this, dialog](int result) {
        dialog->deleteLater();
        if (pinDialog_ != dialog) return; // closed by the session (card removed)
        pinDialog_ = nullptr;
        if (result == QDialog::Accepted) {
            pin_ = dialog->pin();
            apply(session_.pinEntered(utf8(address_->text())));
            pin_.clear();
        } else {
            apply(session_.pinCancelled());
        }
    });
    dialog->open();
}

void MainWindow::closePinDialog()
{
    if (!pinDialog_) return;
    PinDialog* dialog = pinDialog_;
    pinDialog_ = nullptr;
    dialog->reject();
}

void MainWindow::startLogin(const cams::DatacenterAddress& address)
{
    cams::LoginParams params;
    params.reader = utf8(reader_->currentText());
    params.pin = utf8(pin_);
    params.host = address.host;
    params.port = address.port;

    loginRunning_ = true;
    auto* watcher = new QFutureWatcher<cams::LoginResult>(this);
    connect(watcher, &QFutureWatcherBase::finished, this, [this, watcher] {
        const cams::LoginResult result = watcher->result();
        watcher->deleteLater();
        loginRunning_ = false;
        apply(session_.loginFinished(result));
    });
    // LoginService::login never throws.
    watcher->setFuture(QtConcurrent::run([this, params] { return login_.login(params); }));
}

void MainWindow::showResult(ResultDialog::Tone tone, const QString& headline, const QString& detail)
{
    if (resultDialog_) resultDialog_->close();
    auto* dialog = new ResultDialog(tone, headline, detail, this);
    resultDialog_ = dialog;
    dialog->open();
}

void MainWindow::updateView()
{
    const bool editable = session_.settingsEditable() && !loginRunning_;
    reader_->setEnabled(editable);
    refresh_->setEnabled(editable);
    address_->setEnabled(editable);
    busy_->setVisible(loginRunning_);

    if (reader_->count() == 0) {
        status_->setText(tr("No card reader found"));
    } else if (!watching_) {
        status_->setText(tr("Checking the reader…"));
    } else {
        status_->setText(qs(session_.statusText()));
    }
}

} // namespace station
