#pragma once

#include "cams/bytes.h"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <vector>

namespace cams {

inline constexpr std::size_t kMaxLc = 255;
inline constexpr std::uint16_t kLeMax = 256; // encoded as Le 00

struct Command {
    std::uint8_t cla = 0;
    std::uint8_t ins = 0;
    std::uint8_t p1 = 0;
    std::uint8_t p2 = 0;
    Bytes data;
    std::optional<std::uint16_t> le; // 1..256; nullopt = no Le
};

struct Response {
    Bytes data;
    std::uint16_t sw = 0;

    std::uint8_t sw1() const noexcept { return static_cast<std::uint8_t>(sw >> 8); }
    std::uint8_t sw2() const noexcept { return static_cast<std::uint8_t>(sw & 0xFF); }
    bool ok() const noexcept { return sw == 0x9000; }
};

// Short APDU encoding. Throws cams::Error if data exceeds 255 bytes or Le is out of range.
Bytes encodeCommand(const Command& command, bool includeLe = true);

// ISO 7816 command chaining: 255-byte chunks with CLA bit 0x10 on all but the last chunk,
// Le only on the last chunk. Commands with <= 255 data bytes come back unchanged.
std::vector<Command> splitForChaining(const Command& command);

// One log line per APDU: header, Lc and SW. The data of INS 20 and 24 is shown as <redacted>;
// other data is never logged.
std::string describeExchange(const Command& command, const Response& response);

// Raw APDU transport, implemented by pcsc::Card and by test fakes.
class Transport {
public:
    virtual ~Transport() = default;
    // Sends one encoded APDU and returns the response including SW1 SW2.
    virtual Bytes transmitRaw(const Bytes& apdu) = 0;
    virtual bool isT0() const = 0;
};

using ApduLogger = std::function<void(const std::string& line)>;

// Sends commands with chaining, GET RESPONSE (61xx) and Le correction (6Cxx).
class ApduChannel {
public:
    explicit ApduChannel(Transport& transport, ApduLogger logger = {});

    // Returns the final response. A chained command stops at the first intermediate
    // response that is not 90 00, and that response is returned.
    Response transmit(const Command& command);

private:
    Response transmitSingle(const Command& command);
    Response exchangeFixingLe(const Command& command);
    Response exchange(const Command& command);

    Transport& transport_;
    ApduLogger logger_;
};

} // namespace cams
