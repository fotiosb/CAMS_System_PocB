#pragma once

#include "cams/pcsc_watch.h"

#include <QObject>

#include <string>
#include <thread>

namespace station {

// Watches one reader on a worker thread and reports card insertion and removal as signals, which reach
// receivers on the GUI thread. Stops and joins the thread on destruction.
class CardWatcher : public QObject {
    Q_OBJECT

public:
    explicit CardWatcher(const std::string& reader, QObject* parent = nullptr);
    ~CardWatcher() override;

signals:
    // Emitted once, first: whether a card was already in the reader.
    void started(bool cardPresent);
    void cardInserted();
    void cardRemoved();

private:
    void run();

    cams::pcsc::ReaderWatch watch_;
    std::thread thread_;
};

} // namespace station
