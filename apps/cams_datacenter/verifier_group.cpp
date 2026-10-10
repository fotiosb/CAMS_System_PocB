#include "verifier_group.h"

#include "qt_text.h"

#include "cams/error.h"
#include "cams/log.h"
#include "cams/proto.h"
#include "cams/verifier.h"
#include "cams/verifier_server.h"

#include <QColor>
#include <QHeaderView>
#include <QLabel>
#include <QMetaObject>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace datacenter {

namespace {

constexpr char kComponent[] = "datacenter";
constexpr int kMaxRows = 500;

enum Column { Time, Result, Who, Peer };

} // namespace

VerifierGroup::VerifierGroup(cams::DataLayout layout, cams::Logger& logger, QWidget* parent)
    : QGroupBox(tr("Verifier"), parent), logger_(logger), status_(new QLabel(tr("Not started"), this)),
      counters_(new QLabel(this)), attempts_(new QTreeWidget(this))
{
    // Events arrive on the GUI thread, from inside the server's socket handling; show them afterwards.
    service_ = std::make_unique<cams::VerifierService>(std::move(layout), logger_, [this](const cams::VerifierEvent& event) {
        QMetaObject::invokeMethod(this, [this, event] { addAttempt(event); }, Qt::QueuedConnection);
    });
    server_ = std::make_unique<cams::VerifierServer>(*service_, logger_);

    status_->setTextFormat(Qt::PlainText);
    status_->setTextInteractionFlags(Qt::TextSelectableByMouse);
    status_->setWordWrap(true);
    attempts_->setColumnCount(4);
    attempts_->setHeaderLabels({tr("Time (UTC)"), tr("Result"), tr("Clinician or reason"), tr("From")});
    attempts_->setRootIsDecorated(false);
    attempts_->setUniformRowHeights(true);
    attempts_->setSelectionMode(QAbstractItemView::NoSelection);
    attempts_->header()->setSectionResizeMode(QHeaderView::ResizeToContents);
    attempts_->header()->setStretchLastSection(true);
    attempts_->setMinimumHeight(120);

    auto* column = new QVBoxLayout(this);
    column->addWidget(status_);
    column->addWidget(counters_);
    column->addWidget(attempts_, 1);
    updateCounters();
}

VerifierGroup::~VerifierGroup() = default;

void VerifierGroup::start()
{
    try {
        server_->listen(cams::proto::kDefaultHost, cams::proto::kDefaultPort);
        status_->setText(tr("Listening on %1").arg(qs(server_->endpoint())));
    } catch (const cams::Error& e) {
        logger_.error(kComponent, std::string("verifier not started: ") + e.what());
        status_->setText(tr("Not listening: %1").arg(qs(std::string(e.what()))));
    }
}

void VerifierGroup::addAttempt(const cams::VerifierEvent& event)
{
    auto* item = new QTreeWidgetItem;
    item->setText(Time, qs(event.time));
    item->setText(Peer, qs(event.peer));
    if (event.ok) {
        ++succeeded_;
        item->setText(Result, tr("OK"));
        item->setText(Who, tr("%1 (%2)").arg(qs(event.clinician.name), qs(event.clinician.username)));
        item->setForeground(Result, QColor(0x1b, 0x7f, 0x2a));
    } else {
        ++refused_;
        item->setText(Result, tr("Refused"));
        item->setText(Who, qs(event.reason));
        item->setForeground(Result, QColor(0xb0, 0x1c, 0x1c));
        if (!event.clinician.cardId.empty()) item->setToolTip(Who, tr("Card ID %1").arg(qs(event.clinician.cardId)));
    }
    attempts_->insertTopLevelItem(0, item);
    while (attempts_->topLevelItemCount() > kMaxRows) delete attempts_->takeTopLevelItem(kMaxRows);
    updateCounters();
}

void VerifierGroup::updateCounters()
{
    counters_->setText(tr("Successful logins: %1    Refused logins: %2").arg(succeeded_).arg(refused_));
}

} // namespace datacenter
