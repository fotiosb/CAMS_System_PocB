#include "cams/piv.h"

#include "cams/error.h"
#include "cams/tlv.h"

namespace cams {

namespace {

constexpr std::size_t kMinPinLength = 6;
constexpr std::size_t kPinBlockLength = 8;

constexpr std::uint8_t kInsSelect = 0xA4;
constexpr std::uint8_t kInsVerify = 0x20;
constexpr std::uint8_t kInsGetData = 0xCB;

constexpr std::uint32_t kTagTagList = 0x5C;
constexpr std::uint32_t kTagDataObject = 0x53;
constexpr std::uint32_t kTagCertificate = 0x70;

Bytes certificateTagList()
{
    const Bytes tag{static_cast<std::uint8_t>(kTagCert9A >> 16), static_cast<std::uint8_t>(kTagCert9A >> 8),
                    static_cast<std::uint8_t>(kTagCert9A & 0xFF)};
    return encodeTlv(kTagTagList, tag);
}

} // namespace

Bytes padPin(std::string_view pin)
{
    if (pin.size() < kMinPinLength || pin.size() > kPinBlockLength) throw Error("PIN must be 6 to 8 digits");
    Bytes out;
    for (char c : pin) {
        if (c < '0' || c > '9') throw Error("PIN must be 6 to 8 digits");
        out.push_back(static_cast<std::uint8_t>(c));
    }
    out.resize(kPinBlockLength, 0xFF);
    return out;
}

PivCard::PivCard(ApduChannel& channel) : channel_(channel)
{
}

void PivCard::select()
{
    const Response r = channel_.transmit({0x00, kInsSelect, 0x04, 0x00, Bytes(kPivAid.begin(), kPivAid.end()), kLeMax});
    if (!r.ok()) throw CardError("SELECT PIV applet failed", r.sw);
}

PinStatus PivCard::pinStatus()
{
    const Response r = channel_.transmit({0x00, kInsVerify, 0x00, kKeyPin, {}, std::nullopt});
    if (r.sw == 0x9000) return {PinState::Verified, 0};
    if ((r.sw & 0xFFF0) == 0x63C0) return {PinState::TriesLeft, r.sw & 0x0F};
    if (r.sw == 0x6983) return {PinState::Blocked, 0};
    throw CardError("PIN tries query failed", r.sw);
}

std::optional<Bytes> PivCard::readCertificate9A()
{
    const Response r = channel_.transmit({0x00, kInsGetData, 0x3F, 0xFF, certificateTagList(), kLeMax});
    if (r.sw == 0x6A82) return std::nullopt;
    if (!r.ok()) throw CardError("GET DATA certificate failed", r.sw);
    if (r.data.empty()) return std::nullopt;

    const std::vector<Tlv> outer = parseTlv(r.data);
    const Tlv* object = findTlv(outer, kTagDataObject);
    if (!object) throw Error("GET DATA certificate: response has no tag 53");
    if (object->value.empty()) return std::nullopt;

    const std::vector<Tlv> inner = parseTlv(object->value);
    const Tlv* certificate = findTlv(inner, kTagCertificate);
    if (!certificate) throw Error("GET DATA certificate: object has no tag 70");
    if (certificate->value.empty()) return std::nullopt;
    return certificate->value;
}

} // namespace cams
