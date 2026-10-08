#pragma once

#include "cams/apdu.h"
#include "cams/bytes.h"

#include <array>
#include <cstdint>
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

// PIV operations (NIST SP 800-73-4). The caller owns the transaction.
class PivCard {
public:
    explicit PivCard(ApduChannel& channel);

    void select();
    // VERIFY without data: reports the PIN state and never sends a PIN.
    PinStatus pinStatus();
    // The DER certificate in slot 9A, or nullopt if there is none.
    std::optional<Bytes> readCertificate9A();

private:
    ApduChannel& channel_;
};

} // namespace cams
