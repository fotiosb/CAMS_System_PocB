#include "task_runner.h"

#include <QMetaObject>

namespace datacenter {

void TaskRunner::reportProgress(const QString& text)
{
    QMetaObject::invokeMethod(this, [this, text] { emit activityChanged(text); }, Qt::QueuedConnection);
}

void TaskRunner::begin(const QString& activity)
{
    if (running_++ == 0) emit busyChanged(true);
    emit activityChanged(activity);
}

void TaskRunner::end()
{
    if (--running_ == 0) {
        emit activityChanged({});
        emit busyChanged(false);
    }
}

} // namespace datacenter
