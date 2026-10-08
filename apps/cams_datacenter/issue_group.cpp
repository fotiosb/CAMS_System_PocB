#include "issue_group.h"

#include "busy_indicator.h"
#include "qt_text.h"
#include "task_runner.h"

#include "cams/log.h"
#include "cams/pcsc.h"
#include "cams/records.h"

#include <QCheckBox>
#include <QComboBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QVBoxLayout>

#include <format>

namespace datacenter {

namespace {

constexpr char kComponent[] = "datacenter";
constexpr char kPreferredReader[] = "OMNIKEY";
constexpr int kRoleName = Qt::UserRole;
constexpr int kRoleCardPresent = Qt::UserRole + 1;

QLineEdit* pinField(QWidget* parent, const QString& placeholder)
{
    auto* field = new QLineEdit(parent);
    field->setEchoMode(QLineEdit::Password);
    field->setMaxLength(8);
    field->setValidator(new QRegularExpressionValidator(QRegularExpression(QStringLiteral("[0-9]{6,8}")), field));
    field->setPlaceholderText(placeholder);
    return field;
}

QString trimmed(const QLineEdit* field)
{
    return field->text().trimmed();
}

} // namespace

IssueGroup::IssueGroup(cams::DataLayout layout, cams::Logger& logger, TaskRunner& runner, QWidget* parent)
    : QGroupBox(tr("Issue a card"), parent), layout_(std::move(layout)), logger_(logger), runner_(runner),
      form_(new QWidget(this)), reader_(new QComboBox(form_)), refresh_(new QPushButton(tr("Refresh"), form_)),
      cardStatus_(new QLabel(form_)), name_(new QLineEdit(form_)), username_(new QLineEdit(form_)),
      password_(new QLineEdit(form_)), clinic_(new QLineEdit(QString::fromLatin1(cams::kDefaultClinic), form_)),
      currentPin_(pinField(form_, tr("factory default: 123456"))), newPin_(pinField(form_, tr("6 to 8 digits"))),
      confirmPin_(pinField(form_, tr("repeat the new PIN"))),
      replace_(new QCheckBox(tr("Replace the active card for this username"), form_)),
      issue_(new QPushButton(tr("Issue"), this)), hint_(new QLabel(this))
{
    reader_->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    cardStatus_->setTextFormat(Qt::PlainText);
    cardStatus_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    cardStatus_->setWordWrap(true);
    password_->setEchoMode(QLineEdit::Password);
    replace_->setToolTip(tr("Mark the username's current active record as superseded after a successful issue."));
    hint_->setTextFormat(Qt::PlainText);

    auto* readerRow = new QHBoxLayout;
    readerRow->addWidget(reader_, 1);
    readerRow->addWidget(refresh_);

    auto* fields = new QFormLayout(form_);
    fields->setContentsMargins(0, 0, 0, 0);
    fields->addRow(tr("Reader:"), readerRow);
    fields->addRow(tr("Card:"), cardStatus_);
    fields->addRow(tr("Full name:"), name_);
    fields->addRow(tr("Username:"), username_);
    fields->addRow(tr("Password:"), password_);
    fields->addRow(tr("Clinic:"), clinic_);
    fields->addRow(tr("Current PIN:"), currentPin_);
    fields->addRow(tr("New PIN:"), newPin_);
    fields->addRow(tr("Confirm new PIN:"), confirmPin_);
    fields->addRow(QString(), replace_);

    auto* actionRow = new QHBoxLayout;
    actionRow->addWidget(issue_);
    actionRow->addWidget(new BusyIndicator(runner_, this), 1);

    auto* column = new QVBoxLayout(this);
    column->addWidget(form_);
    column->addLayout(actionRow);
    column->addWidget(hint_);

    connect(refresh_, &QPushButton::clicked, this, &IssueGroup::refreshReaders);
    connect(reader_, &QComboBox::currentIndexChanged, this, &IssueGroup::refreshCardStatus);
    for (QLineEdit* field : {name_, username_, password_, clinic_, currentPin_, newPin_, confirmPin_}) {
        connect(field, &QLineEdit::textChanged, this, &IssueGroup::updateEnabled);
    }
    connect(issue_, &QPushButton::clicked, this, &IssueGroup::issue);
    connect(&runner_, &TaskRunner::busyChanged, this, &IssueGroup::updateEnabled);
    updateEnabled();
}

void IssueGroup::setRootReady(bool ready)
{
    rootReady_ = ready;
    updateEnabled();
}

void IssueGroup::refreshReaders()
{
    runner_.run(tr("Listing readers..."), [] { return cams::pcsc::Context().listReaders(); },
                [this](Outcome<std::vector<cams::ReaderInfo>> outcome) {
                    if (!outcome.value) {
                        logger_.error(kComponent, "listing readers failed: " + outcome.error);
                        populateReaders({});
                        cardStatus_->setText(tr("Cannot list readers: %1").arg(qs(outcome.error)));
                        return;
                    }
                    populateReaders(*outcome.value);
                });
}

void IssueGroup::populateReaders(const std::vector<cams::ReaderInfo>& readers)
{
    const QString previous = reader_->currentData(kRoleName).toString();
    {
        const QSignalBlocker blocker(reader_);
        reader_->clear();
        for (const cams::ReaderInfo& info : readers) {
            const QString name = qs(info.name);
            reader_->addItem(info.cardPresent ? name : tr("%1 (no card)").arg(name));
            reader_->setItemData(reader_->count() - 1, name, kRoleName);
            reader_->setItemData(reader_->count() - 1, info.cardPresent, kRoleCardPresent);
        }
        int index = reader_->findData(previous, kRoleName);
        for (int i = 0; index < 0 && i < reader_->count(); ++i) {
            if (reader_->itemData(i, kRoleName).toString().contains(QLatin1String(kPreferredReader), Qt::CaseInsensitive)) {
                index = i;
            }
        }
        reader_->setCurrentIndex(index >= 0 ? index : 0);
    }
    refreshCardStatus();
}

std::optional<cams::ReaderInfo> IssueGroup::selectedReader() const
{
    if (reader_->currentIndex() < 0) return std::nullopt;
    return cams::ReaderInfo{utf8(reader_->currentData(kRoleName).toString()),
                            reader_->currentData(kRoleCardPresent).toBool()};
}

void IssueGroup::refreshCardStatus()
{
    const std::optional<cams::ReaderInfo> reader = selectedReader();
    updateEnabled();
    if (!reader) {
        cardStatus_->setText(tr("No smart card reader found."));
        return;
    }
    if (!reader->cardPresent) {
        cardStatus_->setText(tr("No card in this reader. Insert one and press Refresh."));
        return;
    }
    cardStatus_->setText(tr("Reading..."));
    runner_.run(tr("Reading the card..."),
                [name = reader->name, logger = &logger_] { return cams::readCardStatus(name, *logger); },
                [this](Outcome<cams::CardStatus> outcome) {
                    if (outcome.value) {
                        showCardStatus(*outcome.value);
                    } else {
                        logger_.warn(kComponent, "card status failed: " + outcome.error);
                        cardStatus_->setText(tr("Cannot read the card: %1").arg(qs(outcome.error)));
                    }
                });
}

void IssueGroup::showCardStatus(const cams::CardStatus& status)
{
    QString certificate;
    if (!status.certificateDer) {
        certificate = tr("none");
    } else if (status.certificate) {
        certificate = tr("%1\n    serial %2, valid until %3")
                          .arg(qs(status.certificate->subject), qs(status.certificate->serialHex),
                               qs(status.certificate->notAfter));
    } else {
        certificate = qs(status.certificateProblem);
    }
    cardStatus_->setText(tr("PIV applet selected, PIN tries left: %1\n9A certificate: %2")
                             .arg(qs(cams::describePin(status.pin)), certificate));
}

QString IssueGroup::missingInput() const
{
    const std::optional<cams::ReaderInfo> reader = selectedReader();
    if (!rootReady_) return tr("Create the trust root first.");
    if (!reader) return tr("Connect a smart card reader and press Refresh.");
    if (!reader->cardPresent) return tr("Insert a card and press Refresh.");
    if (trimmed(name_).isEmpty()) return tr("Enter the clinician's full name.");
    if (trimmed(username_).isEmpty()) return tr("Enter a username.");
    if (password_->text().isEmpty()) return tr("Enter a password.");
    if (trimmed(clinic_).isEmpty()) return tr("Enter the clinic.");
    if (!currentPin_->hasAcceptableInput()) return tr("The current PIN must be 6 to 8 digits.");
    if (!newPin_->hasAcceptableInput()) return tr("The new PIN must be 6 to 8 digits.");
    if (confirmPin_->text() != newPin_->text()) return tr("The new PIN and its confirmation differ.");
    return {};
}

void IssueGroup::updateEnabled()
{
    const bool busy = runner_.busy();
    const QString missing = missingInput();
    form_->setEnabled(!busy);
    issue_->setEnabled(!busy && missing.isEmpty());
    hint_->setText(missing.isEmpty() ? tr("Ready to issue.") : missing);
}

void IssueGroup::issue()
{
    if (!missingInput().isEmpty()) return;

    cams::IssueRequest request;
    request.reader = utf8(reader_->currentData(kRoleName).toString());
    request.name = utf8(trimmed(name_));
    request.username = utf8(trimmed(username_));
    request.password = utf8(password_->text());
    request.clinic = utf8(trimmed(clinic_));
    request.currentPin = utf8(currentPin_->text());
    request.newPin = utf8(newPin_->text());
    request.replace = replace_->isChecked();

    const auto answer = QMessageBox::question(
        this, tr("Issue a card"),
        tr("Issue a card to %1 (%2) in\n%3?\n\nThis generates a new key pair in slot 9A, replacing any key and "
           "certificate there, and changes the card's PIN.")
            .arg(qs(request.name), qs(request.username), qs(request.reader)),
        QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel);
    if (answer != QMessageBox::Yes) return;

    logger_.info(kComponent, std::format("issue requested reader=\"{}\" username={} replace={}", request.reader,
                                         request.username, request.replace));
    runner_.run(
        tr("Issuing..."),
        [request, layout = layout_, logger = &logger_, runner = &runner_] {
            const cams::IssuanceService service(layout, *logger);
            return service.issue(request, [runner](const std::string& step) { runner->reportProgress(qs(step)); });
        },
        [this, request](Outcome<cams::IssueResult> outcome) {
            if (outcome.value) {
                showIssued(request, *outcome.value);
            } else {
                logger_.error(kComponent, "issue failed: " + outcome.error);
                QMessageBox::critical(this, tr("Issuance failed"), qs(outcome.error));
            }
            refreshCardStatus();
        });
}

void IssueGroup::showIssued(const cams::IssueRequest& request, const cams::IssueResult& result)
{
    for (QLineEdit* field : {password_, currentPin_, newPin_, confirmPin_}) field->clear();
    replace_->setChecked(false);

    QString details = tr("Card ID:\n%1\n\nSubject: %2\nSerial: %3\nValid: %4 to %5\n\nCertificate:\n%6\n\nRecord:\n%7")
                          .arg(qs(result.cardId), qs(result.subject), qs(result.serialHex), qs(result.notBefore),
                               qs(result.notAfter), qs(result.certificateFile), qs(result.recordFile));
    if (result.supersededCardId) details += tr("\n\nSuperseded card ID:\n%1").arg(qs(*result.supersededCardId));

    QMessageBox box(QMessageBox::Information, tr("Card issued"),
                    tr("Card issued to %1 (%2).").arg(qs(request.name), qs(request.username)), QMessageBox::Ok, this);
    box.setInformativeText(details);
    box.setTextInteractionFlags(Qt::TextSelectableByMouse);
    box.exec();
}

} // namespace datacenter
