#include "cams/piv.h"

#include "cams/error.h"
#include "cams/mgmt_cipher.h"
#include "cams/random.h"
#include "cams/tlv.h"

#include <format>

namespace cams {

namespace {

constexpr std::size_t kMinPinLength = 6;
constexpr std::size_t kPinBlockLength = 8;

constexpr std::uint8_t kInsSelect = 0xA4;
constexpr std::uint8_t kInsVerify = 0x20;
constexpr std::uint8_t kInsChangeReferenceData = 0x24;
constexpr std::uint8_t kInsGeneralAuthenticate = 0x87;
constexpr std::uint8_t kInsGenerateKeyPair = 0x47;
constexpr std::uint8_t kInsGetData = 0xCB;
constexpr std::uint8_t kInsPutData = 0xDB;

constexpr std::uint32_t kTagTagList = 0x5C;
constexpr std::uint32_t kTagDataObject = 0x53;
constexpr std::uint32_t kTagCertificate = 0x70;
constexpr std::uint32_t kTagCertInfo = 0x71;
constexpr std::uint32_t kTagErrorDetection = 0xFE;

constexpr std::uint32_t kTagDynamicAuth = 0x7C;
constexpr std::uint32_t kTagWitness = 0x80;
constexpr std::uint32_t kTagChallenge = 0x81;
constexpr std::uint32_t kTagResponse = 0x82;

constexpr std::uint32_t kTagKeyTemplate = 0xAC;
constexpr std::uint32_t kTagAlgorithm = 0x80;
constexpr std::uint32_t kTagPublicKey = 0x7F49;
constexpr std::uint32_t kTagModulus = 0x81;
constexpr std::uint32_t kTagExponent = 0x82;

Bytes join(std::initializer_list<Bytes> parts)
{
    Bytes out;
    for (const Bytes& part : parts) out.insert(out.end(), part.begin(), part.end());
    return out;
}

// The value of `innerTag` inside the single outer TLV `outerTag` of a response.
Bytes innerValue(const Bytes& response, std::uint32_t outerTag, std::uint32_t innerTag, const char* what)
{
    const std::vector<Tlv> outer = parseTlv(response);
    const Tlv* container = findTlv(outer, outerTag);
    if (!container) throw Error(std::format("{}: response has no tag {:X}", what, outerTag));
    const std::vector<Tlv> inner = parseTlv(container->value);
    const Tlv* item = findTlv(inner, innerTag);
    if (!item) throw Error(std::format("{}: response has no tag {:X} inside {:X}", what, innerTag, outerTag));
    return item->value;
}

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

PivCard::PivCard(ApduChannel& channel, RandomSource random)
    : channel_(channel), random_(random ? std::move(random) : RandomSource(randomBytes))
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

void PivCard::verifyPin(std::string_view pin)
{
    const Response r = channel_.transmit({0x00, kInsVerify, 0x00, kKeyPin, padPin(pin), std::nullopt});
    if (!r.ok()) throw CardError("VERIFY PIN refused", r.sw);
}

void PivCard::changePin(std::string_view currentPin, std::string_view newPin)
{
    const Response r =
        channel_.transmit({0x00, kInsChangeReferenceData, 0x00, kKeyPin, join({padPin(currentPin), padPin(newPin)}),
                           std::nullopt});
    if (!r.ok()) throw CardError("CHANGE PIN refused", r.sw);
}

void PivCard::authenticateManagementKey(std::uint8_t algorithm, const Bytes& key)
{
    const std::size_t blockSize = mgmtBlockSize(algorithm);
    if (key.size() != mgmtKeySize(algorithm)) {
        throw Error(std::format("card management key for algorithm {:02X} must be {} bytes", algorithm,
                                mgmtKeySize(algorithm)));
    }

    // Step 1: ask for a witness.
    const Bytes request = encodeTlv(kTagDynamicAuth, encodeTlv(kTagWitness, Bytes{}));
    Response r = channel_.transmit({0x00, kInsGeneralAuthenticate, algorithm, kKeyCardManagement, request, kLeMax});
    if (!r.ok()) throw CardError("card management key authentication: witness request refused", r.sw);
    const Bytes witness = innerValue(r.data, kTagDynamicAuth, kTagWitness, "card management key authentication");
    if (witness.size() != blockSize) {
        throw Error(std::format("card management key authentication: witness is {} bytes, expected {} "
                                "(check the algorithm in card-admin-key.txt)",
                                witness.size(), blockSize));
    }

    // Step 2: return the decrypted witness and challenge the card.
    const Bytes decrypted = mgmtDecrypt(algorithm, key, witness);
    const Bytes challenge = random_(blockSize);
    if (challenge.size() != blockSize) throw Error("random source returned the wrong number of bytes");
    const Bytes answer =
        encodeTlv(kTagDynamicAuth, join({encodeTlv(kTagWitness, decrypted), encodeTlv(kTagChallenge, challenge)}));
    r = channel_.transmit({0x00, kInsGeneralAuthenticate, algorithm, kKeyCardManagement, answer, kLeMax});
    if (!r.ok()) throw CardError("card management key authentication refused (wrong key or algorithm?)", r.sw);

    // Step 3: the card must have encrypted our challenge with the same key.
    const Bytes response = innerValue(r.data, kTagDynamicAuth, kTagResponse, "card management key authentication");
    if (response != mgmtEncrypt(algorithm, key, challenge)) {
        throw Error("card management key authentication failed: the card's response does not match the challenge");
    }
}

RsaPublicKey PivCard::generateRsa2048In9A()
{
    const Bytes request = encodeTlv(kTagKeyTemplate, encodeTlv(kTagAlgorithm, Bytes{kAlgRsa2048}));
    const Response r = channel_.transmit({0x00, kInsGenerateKeyPair, 0x00, kKeyPivAuth, request, kLeMax});
    if (!r.ok()) throw CardError("GENERATE RSA-2048 key in 9A refused", r.sw);

    RsaPublicKey key{innerValue(r.data, kTagPublicKey, kTagModulus, "GENERATE"),
                     innerValue(r.data, kTagPublicKey, kTagExponent, "GENERATE")};
    while (!key.modulus.empty() && key.modulus.front() == 0) key.modulus.erase(key.modulus.begin());
    if (key.modulus.size() != kRsa2048Bytes || (key.modulus.back() & 1) == 0) {
        throw Error(std::format("GENERATE: modulus of {} bytes is not an RSA-2048 modulus", key.modulus.size()));
    }
    if (key.exponent.empty() || key.exponent.size() > 8) throw Error("GENERATE: invalid public exponent");
    return key;
}

void PivCard::writeCertificate9A(const Bytes& der)
{
    if (der.empty()) throw Error("PUT DATA: empty certificate");
    const Bytes object = encodeTlv(kTagDataObject, join({encodeTlv(kTagCertificate, der),
                                                         encodeTlv(kTagCertInfo, Bytes{0x00}),
                                                         encodeTlv(kTagErrorDetection, Bytes{})}));
    const Response r =
        channel_.transmit({0x00, kInsPutData, 0x3F, 0xFF, join({certificateTagList(), object}), std::nullopt});
    if (!r.ok()) throw CardError("PUT DATA certificate refused", r.sw);
}

Bytes PivCard::sign9A(const Bytes& encodedMessage)
{
    if (encodedMessage.size() != kRsa2048Bytes) throw Error("SIGN: encoded message must be 256 bytes");
    const Bytes request = encodeTlv(
        kTagDynamicAuth, join({encodeTlv(kTagResponse, Bytes{}), encodeTlv(kTagChallenge, encodedMessage)}));
    const Response r = channel_.transmit({0x00, kInsGeneralAuthenticate, kAlgRsa2048, kKeyPivAuth, request, kLeMax});
    if (!r.ok()) throw CardError("SIGN with 9A refused", r.sw);

    Bytes signature = innerValue(r.data, kTagDynamicAuth, kTagResponse, "SIGN");
    if (signature.size() != kRsa2048Bytes) {
        throw Error(std::format("SIGN: signature is {} bytes, expected 256", signature.size()));
    }
    return signature;
}

} // namespace cams
