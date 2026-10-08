#include "busy_indicator.h"

#include "task_runner.h"

#include <QHBoxLayout>
#include <QLabel>
#include <QProgressBar>

namespace datacenter {

BusyIndicator::BusyIndicator(TaskRunner& runner, QWidget* parent)
    : QWidget(parent), bar_(new QProgressBar(this)), activity_(new QLabel(this))
{
    bar_->setRange(0, 0);
    bar_->setTextVisible(false);
    bar_->setFixedWidth(120);
    bar_->setVisible(false);
    activity_->setTextFormat(Qt::PlainText);

    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(bar_);
    layout->addWidget(activity_, 1);

    connect(&runner, &TaskRunner::busyChanged, bar_, &QWidget::setVisible);
    connect(&runner, &TaskRunner::activityChanged, activity_, &QLabel::setText);
}

} // namespace datacenter
