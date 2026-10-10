#include "card_watcher.h"

namespace station {

CardWatcher::CardWatcher(const std::string& reader, QObject* parent)
    : QObject(parent), watch_(reader), thread_([this] { run(); })
{
}

CardWatcher::~CardWatcher()
{
    watch_.cancel();
    thread_.join();
}

void CardWatcher::run()
{
    emit started(watch_.cardPresent());
    for (;;) {
        switch (watch_.next()) {
        case cams::pcsc::CardEvent::Inserted: emit cardInserted(); break;
        case cams::pcsc::CardEvent::Removed: emit cardRemoved(); break;
        case cams::pcsc::CardEvent::Cancelled: return;
        }
    }
}

} // namespace station
