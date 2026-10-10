#pragma once

#include "cams/apdu.h"
#include "cams/log.h"
#include "cams/proto.h"

#include <chrono>
#include <cstdint>
#include <optional>
#include <string>

namespace cams {

struct LoginParams {
    std::string reader; // exact PC/SC reader name
    std::string pin;
    std::string host = proto::kDefaultHost;
    std::uint16_t port = proto::kDefaultPort;
    std::chrono::milliseconds timeout{10000}; // Data Center connect, and each reply
};

struct LoginResult {
    bool ok = false;
    proto::Clinician clinician;  // when ok
    std::string reason;          // when not ok: a cams::reason code, or the verifier's reason unchanged
    std::optional<int> triesLeft; // reason wrong_pin
    std::string detail;          // one line for logs and the command line, with any status word
};

// The clinician station side of a login (M4): card, PIN, nonce signature and the Data Center's verdict.
// Every attempt and its outcome is logged.
class LoginService {
public:
    explicit LoginService(Logger& logger);

    // One login on the card in `params.reader`, in one PC/SC transaction. Never throws.
    LoginResult login(const LoginParams& params) const;

    // The same, on an already connected card (the caller owns any transaction); `params.reader` is
    // only used in the log. For tests.
    LoginResult loginWithTransport(Transport& card, const LoginParams& params) const;

private:
    LoginResult connectAndRun(const LoginParams& params) const;
    LoginResult run(Transport& card, const LoginParams& params) const;
    LoginResult logged(const LoginParams& params, LoginResult result) const;

    Logger& logger_;
};

} // namespace cams
