#include "root_group.h"

#include "qt_text.h"
#include "task_runner.h"

#include "cams/log.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>

namespace datacenter {

namespace {

constexpr char kComponent[] = "datacenter";

} // namespace

RootGroup::RootGroup(cams::DataLayout layout, cams::Logger& logger, TaskRunner& runner, QWidget* parent)
    : QGroupBox(tr("Trust root"), parent), layout_(std::move(layout)), logger_(logger), runner_(runner),
      status_(new QLabel(tr("Checking..."), this)), create_(new QPushButton(tr("Create root"), this))
{
    status_->setTextFormat(Qt::PlainText);
    status_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    status_->setWordWrap(true);
    create_->setToolTip(tr("Generate the RSA-3072 root key and self-signed certificate in %1.\n"
                           "Disabled while a root exists; replace one with 'cams_cardtool rootinit --force'.")
                            .arg(qs(layout_.rootDir)));

    auto* row = new QHBoxLayout(this);
    row->addWidget(status_, 1);
    row->addWidget(create_, 0, Qt::AlignTop);

    connect(create_, &QPushButton::clicked, this, &RootGroup::createRoot);
    connect(&runner_, &TaskRunner::busyChanged, this, &RootGroup::updateEnabled);
    updateEnabled();
}

void RootGroup::refresh()
{
    runner_.run(tr("Checking the root..."), [layout = layout_] { return cams::rootStatus(layout); },
                [this](Outcome<cams::RootStatus> outcome) {
                    if (outcome.value) {
                        showStatus(*outcome.value);
                    } else {
                        logger_.error(kComponent, "root status failed: " + outcome.error);
                        status_->setText(tr("Cannot read the root: %1").arg(qs(outcome.error)));
                        emit rootReadyChanged(false);
                    }
                });
}

void RootGroup::createRoot()
{
    logger_.info(kComponent, "create root requested");
    runner_.run(tr("Generating the RSA-3072 root key..."),
                [layout = layout_] {
                    cams::createRoot(layout, false);
                    return cams::rootStatus(layout);
                },
                [this](Outcome<cams::RootStatus> outcome) {
                    if (outcome.value) {
                        showStatus(*outcome.value);
                        if (outcome.value->certificate) {
                            logger_.info(kComponent, "root created serial=" + outcome.value->certificate->serialHex);
                        }
                        return;
                    }
                    logger_.error(kComponent, "create root failed: " + outcome.error);
                    QMessageBox::critical(this, tr("Create root"), tr("The root was not created.\n\n%1").arg(qs(outcome.error)));
                    refresh();
                });
}

void RootGroup::showStatus(const cams::RootStatus& status)
{
    present_ = status.present;
    if (!status.present) {
        status_->setText(tr("No root. Create one before issuing cards (files go to %1).").arg(qs(layout_.rootDir)));
    } else if (status.certificate) {
        const cams::CertSummary& c = *status.certificate;
        status_->setText(tr("Present: %1\nSerial %2\nValid %3 to %4\n%5")
                             .arg(qs(c.subject), qs(c.serialHex), qs(c.notBefore), qs(c.notAfter),
                                  qs(layout_.rootCertFile())));
    } else {
        status_->setText(tr("Root files present but unusable: %1").arg(qs(status.problem)));
    }
    updateEnabled();
    emit rootReadyChanged(status.certificate.has_value());
}

void RootGroup::updateEnabled()
{
    create_->setEnabled(!runner_.busy() && !present_);
}

} // namespace datacenter
