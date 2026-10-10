#include "cams/pcsc_watch.h"

#include "cams/text.h"

#include <chrono>

namespace cams::pcsc {

namespace {

// Each wait is bounded so that a cancel() racing the start of a wait is still seen promptly.
constexpr DWORD kWaitMs = 1000;
// Delay before retrying an unavailable reader or service.
constexpr DWORD kRetryMs = 1000;

constexpr DWORD kReaderGone = SCARD_STATE_UNAVAILABLE | SCARD_STATE_UNKNOWN | SCARD_STATE_IGNORE;

bool cardIn(DWORD state)
{
    return (state & kReaderGone) == 0 && (state & SCARD_STATE_PRESENT) != 0;
}

} // namespace

ReaderWatch::ReaderWatch(const std::string& reader) : reader_(toWide(reader))
{
}

bool ReaderWatch::cardPresent()
{
    present_ = poll(0) == Poll::Changed && cardIn(known_);
    return present_;
}

CardEvent ReaderWatch::next()
{
    for (;;) {
        if (cancelled_) return CardEvent::Cancelled;
        const Poll result = poll(kWaitMs);
        if (result == Poll::Unchanged) continue;
        // Only presence matters: other state bits (in use, exclusive, mute) change when a program connects.
        const bool present = result == Poll::Changed && cardIn(known_);
        if (present != present_) {
            present_ = present;
            return present ? CardEvent::Inserted : CardEvent::Removed;
        }
        if (result == Poll::Unavailable) pause(kRetryMs);
    }
}

void ReaderWatch::cancel()
{
    cancelled_ = true;
    const std::lock_guard lock(mutex_);
    if (context_) SCardCancel(context_->handle());
    wake_.notify_all();
}

ReaderWatch::Poll ReaderWatch::poll(DWORD timeoutMs)
{
    SCARDCONTEXT context = 0;
    {
        const std::lock_guard lock(mutex_);
        if (!context_) {
            try {
                context_.emplace();
            } catch (const PcscError&) {
                return Poll::Unavailable; // e.g. the service stopped after the last reader was unplugged
            }
        }
        context = context_->handle();
    }

    SCARD_READERSTATEW state{};
    state.szReader = reader_.c_str();
    state.dwCurrentState = known_;
    const LONG rc = SCardGetStatusChangeW(context, timeoutMs, &state, 1);
    if (rc == SCARD_S_SUCCESS) {
        known_ = state.dwEventState & ~SCARD_STATE_CHANGED;
        if ((known_ & kReaderGone) != 0) {
            known_ = SCARD_STATE_UNAWARE; // ask afresh once the reader is back
            return Poll::Unavailable;
        }
        return Poll::Changed;
    }
    if (rc == SCARD_E_TIMEOUT || rc == SCARD_E_CANCELLED) return Poll::Unchanged;
    // Unknown reader, no readers, service stopped, invalid context: start again with a new context.
    dropContext();
    known_ = SCARD_STATE_UNAWARE;
    return Poll::Unavailable;
}

void ReaderWatch::dropContext()
{
    const std::lock_guard lock(mutex_);
    context_.reset();
}

void ReaderWatch::pause(DWORD ms)
{
    std::unique_lock lock(mutex_);
    wake_.wait_for(lock, std::chrono::milliseconds(ms), [this] { return cancelled_.load(); });
}

} // namespace cams::pcsc
