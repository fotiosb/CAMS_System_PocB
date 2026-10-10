#pragma once

// A PIV card in software for LoginService tests: SELECT, GET DATA 9A, VERIFY and GENERAL AUTHENTICATE
// (chained, raw RSA with a software key), with 61xx / GET RESPONSE for long replies.

#include "fake_card.h"
#include "soft_key.h"
#include "testing.h"

#include "cams/apdu.h"
#include "cams/piv.h"
#include "cams/tlv.h"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string>

namespace cams_test {

class SoftPivCard : public cams::Transport {
public:
    // `certDer` nullopt: slot 9A holds no certificate.
    SoftPivCard(EVP_PKEY* key, std::optional<cams::Bytes> certDer, std::string pin, int tries = 3)
        : key_(key), certDer_(std::move(certDer)), pin_(std::move(pin)), tries_(tries)
    {
    }

    // Replies to SELECT with this status word instead of 90 00.
    void failSelectWith(std::uint16_t sw) { selectSw_ = sw; }

    int verifyCount() const { return verifyCount_; }
    int signCount() const { return signCount_; }
    int apduCount() const { return apduCount_; }

    cams::Bytes transmitRaw(const cams::Bytes& apdu) override
    {
        ++apduCount_;
        if (apdu.size() < 4) throw Failure{"short APDU"};
        const std::uint8_t cla = apdu[0];
        const std::uint8_t ins = apdu[1];
        cams::Bytes data;
        if (apdu.size() > 5) data.assign(apdu.begin() + 5, apdu.begin() + 5 + apdu[4]);

        if (ins != 0xC0) pending_.clear();
        switch (ins) {
        case 0xA4: return sw(selectSw_);
        case 0xC0: return nextChunk();
        case 0xCB: {
            if (!certDer_) return sw(0x6A82);
            const cams::Bytes object = cams::encodeTlv(
                0x53, concat(concat(cams::encodeTlv(0x70, *certDer_), cams::encodeTlv(0x71, h("00"))),
                             cams::encodeTlv(0xFE, cams::Bytes{})));
            pending_ = object;
            return nextChunk();
        }
        case 0x20: return verify(data);
        case 0x87: {
            chained_.insert(chained_.end(), data.begin(), data.end());
            if (cla & 0x10) return sw(0x9000);
            const cams::Bytes request = std::move(chained_);
            chained_.clear();
            return sign(request);
        }
        default: return sw(0x6D00);
        }
    }

    bool isT0() const override { return false; }

private:
    static cams::Bytes sw(std::uint16_t value)
    {
        return {static_cast<std::uint8_t>(value >> 8), static_cast<std::uint8_t>(value & 0xFF)};
    }

    cams::Bytes nextChunk()
    {
        const std::size_t size = std::min<std::size_t>(pending_.size(), 256);
        cams::Bytes out(pending_.begin(), pending_.begin() + static_cast<std::ptrdiff_t>(size));
        pending_.erase(pending_.begin(), pending_.begin() + static_cast<std::ptrdiff_t>(size));
        if (pending_.empty()) return concat(out, sw(0x9000));
        return concat(out, sw(static_cast<std::uint16_t>(0x6100 | (std::min<std::size_t>(pending_.size(), 256) & 0xFF))));
    }

    cams::Bytes verify(const cams::Bytes& data)
    {
        if (data.empty()) {
            if (tries_ == 0) return sw(0x6983);
            return sw(verified_ ? 0x9000 : static_cast<std::uint16_t>(0x63C0 | tries_));
        }
        ++verifyCount_;
        if (tries_ == 0) return sw(0x6983);
        if (data == cams::padPin(pin_)) {
            verified_ = true;
            return sw(0x9000);
        }
        verified_ = false;
        --tries_;
        return sw(static_cast<std::uint16_t>(0x63C0 | tries_));
    }

    cams::Bytes sign(const cams::Bytes& request)
    {
        if (!verified_) return sw(0x6982);
        const auto outer = cams::parseTlv(request);
        const cams::Tlv* auth = cams::findTlv(outer, 0x7C);
        if (!auth) return sw(0x6A80);
        const auto inner = cams::parseTlv(auth->value);
        const cams::Tlv* challenge = cams::findTlv(inner, 0x81);
        if (!challenge || challenge->value.size() != 256) return sw(0x6A80);
        ++signCount_;
        pending_ = cams::encodeTlv(0x7C, cams::encodeTlv(0x82, rawRsaSign(key_, challenge->value)));
        return nextChunk();
    }

    EVP_PKEY* key_;
    std::optional<cams::Bytes> certDer_;
    std::string pin_;
    int tries_;
    bool verified_ = false;
    std::uint16_t selectSw_ = 0x9000;
    cams::Bytes pending_;
    cams::Bytes chained_;
    int verifyCount_ = 0;
    int signCount_ = 0;
    int apduCount_ = 0;
};

} // namespace cams_test
