#pragma once

#include "cams/apdu.h"
#include "cams/bytes.h"

#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>

namespace cams {

inline constexpr std::array<std::uint8_t, 11> kPivAid = {
    0xA0, 0x00, 0x00, 0x03, 0x08, 0x00, 0x00, 0x10, 0x00, 0x01, 0x00};

// Key references.
inline constexpr std::uint8_t kKeyPivAuth = 0x9A;
inline constexpr std::uint8_t kKeyCardManagement = 0x9B;
inline constexpr std::uint8_t kKeyPin = 0x80;
inline constexpr std::uint8_t kKeyPuk = 0x81;

// Algorithm identifiers.
inline constexpr std::uint8_t kAlg3Des = 0x03;
inline constexpr std::uint8_t kAlgAes128 = 0x08;
inline constexpr std::uint8_t kAlgAes192 = 0x0A;
inline constexpr std::uint8_t kAlgRsa2048 = 0x07;

inline constexpr std::uint32_t kTagCert9A = 0x5FC105;

// PIN as ASCII padded with FF to 8 bytes. Throws cams::Error unless the PIN is 6 to 8 digits.
Bytes padPin(std::string_view pin);

enum class PinState { Verified, TriesLeft, Blocked };

struct PinStatus {
    PinState state = PinState::TriesLeft;
    int triesLeft = 0; // meaningful for PinState::TriesLeft
};

// The RSA public key returned by GENERATE (big-endian, no leading zero bytes in the modulus).
struct RsaPublicKey {
    Bytes modulus;
    Bytes exponent;
};

inline constexpr std::size_t kRsa2048Bytes = 256;

// Source of random bytes; the default is RAND_bytes. Tests inject fixed values.
using RandomSource = std::function<Bytes(std::size_t)>;

// PIV operations (NIST SP 800-73-4). The caller owns the transaction.
// Every operation sends its command once; a refusal throws cams::CardError and is never retried.
class PivCard {
public:
    explicit PivCard(ApduChannel& channel, RandomSource random = {});

    void select();
    // VERIFY without data: reports the PIN state and never sends a PIN.
    PinStatus pinStatus();
    // The DER certificate in slot 9A, or nullopt if there is none.
    std::optional<Bytes> readCertificate9A();

    // VERIFY the PIN. On 63 CX the CardError message carries the tries left.
    void verifyPin(std::string_view pin);
    // CHANGE REFERENCE DATA for the PIN.
    void changePin(std::string_view currentPin, std::string_view newPin);
    // Mutual authentication with the card management key (9B). One attempt; throws on any failure,
    // including a card response that does not match our challenge.
    void authenticateManagementKey(std::uint8_t algorithm, const Bytes& key);
    // GENERATE ASYMMETRIC KEY PAIR, RSA-2048, in slot 9A. Requires management key authentication.
    RsaPublicKey generateRsa2048In9A();
    // PUT DATA of the 9A certificate object. Requires management key authentication.
    void writeCertificate9A(const Bytes& der);
    // GENERAL AUTHENTICATE with key 9A over a 256-byte encoded message (raw RSA on the card).
    // Requires PIN verification in the same transaction. Returns the 256-byte signature.
    Bytes sign9A(const Bytes& encodedMessage);

private:
    ApduChannel& channel_;
    RandomSource random_;
};

} // namespace cams
