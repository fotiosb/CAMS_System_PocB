#pragma once

#include "cams/bytes.h"
#include "cams/log.h"
#include "cams/paths.h"
#include "cams/proto.h"

#include <chrono>
#include <ctime>
#include <functional>
#include <map>
#include <mutex>
#include <string>
#include <string_view>

namespace cams {

// One login attempt as the verifier decided it.
struct VerifierEvent {
    std::string time; // ISO-8601 UTC
    std::string peer; // "127.0.0.1:50123"
    bool ok = false;
    std::string reason;        // refusals: the reason code
    proto::Clinician clinician; // successes; for refusals, the card ID once it is known
};

using VerifierEventFn = std::function<void(const VerifierEvent& event)>;

// Clocks used by the verifier; empty members mean the system clocks. Tests move time forward.
struct VerifierClock {
    std::function<std::chrono::steady_clock::time_point()> steady; // nonce lifetime
    std::function<std::time_t()> wall;                             // certificate validity
};

// The Data Center side of the login protocol, without the network: one request line in, one reply
// line out. Reads root-cert.pem and the clinician records for every login. Thread-safe.
class VerifierService {
public:
    // `onEvent` is called after every login attempt (not after challenges), on the calling thread.
    VerifierService(DataLayout layout, Logger& logger, VerifierEventFn onEvent = {}, VerifierClock clock = {});

    // Never throws; every request and its outcome is logged.
    std::string handle(std::string_view line, const std::string& peer);

private:
    enum class NonceState { Unknown, Expired, Valid };

    std::string challenge(const std::string& peer);
    std::string login(const proto::ParsedRequest& request, const std::string& peer);
    // Removes the nonce (single use) and reports what it was.
    NonceState consumeNonce(const Bytes& nonce);
    std::string refuse(const std::string& peer, const char* reason, const std::string& detail,
                       const std::string& cardId = {});
    std::chrono::steady_clock::time_point steadyNow() const;
    std::time_t wallNow() const;

    DataLayout layout_;
    Logger& logger_;
    VerifierEventFn onEvent_;
    VerifierClock clock_;
    std::mutex mutex_;
    std::map<Bytes, std::chrono::steady_clock::time_point> nonces_; // nonce -> expiry
};

} // namespace cams
