#pragma once

#include "cams/paths.h"
#include "cams/root_store.h"

#include <QGroupBox>

class QLabel;
class QPushButton;

namespace cams {
class Logger;
}

namespace datacenter {

class TaskRunner;

// Trust root: its status and a "Create root" button (enabled only when no root files exist).
class RootGroup : public QGroupBox {
    Q_OBJECT

public:
    RootGroup(cams::DataLayout layout, cams::Logger& logger, TaskRunner& runner, QWidget* parent = nullptr);

    // Reads the root status in the background.
    void refresh();

signals:
    // A usable root is present (or not).
    void rootReadyChanged(bool ready);

private:
    void createRoot();
    void showStatus(const cams::RootStatus& status);
    void updateEnabled();

    cams::DataLayout layout_;
    cams::Logger& logger_;
    TaskRunner& runner_;
    QLabel* status_;
    QPushButton* create_;
    bool present_ = true; // until the first status arrives
};

} // namespace datacenter
