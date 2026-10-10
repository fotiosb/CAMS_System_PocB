#pragma once

#include "cams/paths.h"

#include <QGroupBox>

#include <memory>

class QLabel;
class QTreeWidget;

namespace cams {
class Logger;
class VerifierServer;
class VerifierService;
struct VerifierEvent;
} // namespace cams

namespace datacenter {

// The login verifier: listening status, counters of successful and refused logins, and each attempt.
// Owns the verifier service and its TCP server, which run on the GUI thread.
class VerifierGroup : public QGroupBox {
    Q_OBJECT

public:
    VerifierGroup(cams::DataLayout layout, cams::Logger& logger, QWidget* parent = nullptr);
    ~VerifierGroup() override;

    // Starts listening on 127.0.0.1:5050; a failure is shown in the panel.
    void start();

private:
    void addAttempt(const cams::VerifierEvent& event);
    void updateCounters();

    cams::Logger& logger_;
    std::unique_ptr<cams::VerifierService> service_;
    std::unique_ptr<cams::VerifierServer> server_;
    QLabel* status_;
    QLabel* counters_;
    QTreeWidget* attempts_;
    int succeeded_ = 0;
    int refused_ = 0;
};

} // namespace datacenter
