#pragma once

#include "cams/pcsc.h"

#include <atomic>
#include <condition_variable>
#include <mutex>
#include <optional>
#include <string>

namespace cams::pcsc {

enum class CardEvent { Inserted, Removed, Cancelled };

// Watches one reader for card insertion and removal (SCardGetStatusChange). Never connects to the card.
// A reader that is unplugged, or a smart card service that stops, counts as no card; the watch keeps
// retrying until the reader is back. Owned by one thread; cancel() may be called from any thread.
class ReaderWatch {
public:
    explicit ReaderWatch(const std::string& reader);
    ReaderWatch(const ReaderWatch&) = delete;
    ReaderWatch& operator=(const ReaderWatch&) = delete;

    // Whether a card is in the reader now. next() reports changes from this state.
    bool cardPresent();

    // Blocks until the card is inserted or removed, or cancel() is called.
    CardEvent next();

    void cancel();

private:
    enum class Poll { Changed, Unchanged, Unavailable };

    Poll poll(DWORD timeoutMs);
    void dropContext();
    void pause(DWORD ms);

    std::wstring reader_;
    DWORD known_ = SCARD_STATE_UNAWARE;
    bool present_ = false;
    std::atomic<bool> cancelled_{false};
    std::mutex mutex_; // guards context_ against cancel(), and the pause
    std::condition_variable wake_;
    std::optional<Context> context_;
};

} // namespace cams::pcsc
