#pragma once

#include "cams/bytes.h"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

// Data Center login protocol (M4): plain TCP, UTF-8, one JSON object per line in each direction.
// Encoded lines are returned without the terminating '\n'; the transport adds it.

namespace cams::reason {

// Verifier refusals, in the order the verifier checks them.
inline constexpr char kMalformed[] = "malformed";
inline constexpr char kUnknownNonce[] = "unknown_nonce";
inline constexpr char kExpiredNonce[] = "expired_nonce";
inline constexpr char kCertNotTrusted[] = "cert_not_trusted";
inline constexpr char kUnknownCard[] = "unknown_card";
inline constexpr char kCardNotActive[] = "card_not_active";
inline constexpr char kBadSignature[] = "bad_signature";
// The verifier could not complete the checks (e.g. a corrupt record file).
inline constexpr char kInternalError[] = "internal_error";

// Clinician station failures.
inline constexpr char kNoCard[] = "no_card";
inline constexpr char kNoCertificate[] = "no_certificate";
inline constexpr char kDatacenterUnreachable[] = "datacenter_unreachable";
inline constexpr char kWrongPin[] = "wrong_pin";
inline constexpr char kPinBlocked[] = "pin_blocked";
inline constexpr char kCardError[] = "card_error";
// The PIN given is not 6 to 8 digits; nothing was sent to the card.
inline constexpr char kInvalidPin[] = "invalid_pin";
// The Data Center address typed at the station is malformed; nothing was sent to the card.
inline constexpr char kInvalidAddress[] = "invalid_address";

} // namespace cams::reason

namespace cams::proto {

inline constexpr int kVersion = 1;
// Where the Data Center verifier listens by default.
inline constexpr char kDefaultHost[] = "127.0.0.1";
inline constexpr std::uint16_t kDefaultPort = 5050;
inline constexpr std::size_t kNonceBytes = 32;
inline constexpr int kNonceLifetimeSeconds = 60;
// Longest accepted line, in bytes, without the '\n'.
inline constexpr std::size_t kMaxLineBytes = 64 * 1024;

struct LoginRequest {
    Bytes certificate; // DER
    Bytes nonce;
    Bytes signature;
};

enum class Op { Challenge, Login };

// A request line as the verifier sees it.
struct ParsedRequest {
    std::optional<Op> op;       // nullopt: not JSON, wrong version or unknown op
    std::optional<Bytes> nonce; // login: the nonce field, whenever it is valid base64
    LoginRequest login;         // login: complete only when `problem` is empty
    std::string problem;        // why the request is malformed; empty when well-formed
};

ParsedRequest parseRequest(std::string_view line);

std::string encodeChallengeRequest();
std::string encodeLoginRequest(const LoginRequest& request);

struct Clinician {
    std::string name;
    std::string username;
    std::string clinic;
    std::string cardId;
};

struct ChallengeReply {
    Bytes nonce;
    int expiresIn = kNonceLifetimeSeconds;
};

struct LoginReply {
    bool ok = false;
    Clinician clinician; // when ok
    std::string reason;  // when not ok
};

std::string encodeChallengeReply(const ChallengeReply& reply);
std::string encodeLoginReply(const LoginReply& reply);
// {"v":1,"ok":false,"reason":"<reason>"}
std::string encodeRefusal(std::string_view reason);

// Client side. Throw cams::Error on a malformed reply; parseChallengeReply also throws on a refusal
// and on a nonce that is not 32 bytes.
ChallengeReply parseChallengeReply(std::string_view line);
LoginReply parseLoginReply(std::string_view line);

// Splits a byte stream into lines. A trailing '\r' is removed.
class LineReader {
public:
    void append(std::string_view data);
    // The next complete line, or nullopt if none is complete yet (or the reader overflowed).
    std::optional<std::string> next();
    // A line longer than kMaxLineBytes arrived; the stream cannot be read further.
    bool overflow() const noexcept { return overflow_; }

private:
    std::string buffer_;
    bool overflow_ = false;
};

} // namespace cams::proto
