#include "fake_card.h"
#include "testing.h"

#include "cams/error.h"
#include "cams/tlv.h"

namespace cams_test {

using cams::Bytes;

void addTlvTests(Runner& runner)
{
    runner.add("tlv: BER length encoding at every boundary", [] {
        CHECK_EQ(cams::encodeBerLength(0), h("00"));
        CHECK_EQ(cams::encodeBerLength(127), h("7F"));
        CHECK_EQ(cams::encodeBerLength(128), h("81 80"));
        CHECK_EQ(cams::encodeBerLength(255), h("81 FF"));
        CHECK_EQ(cams::encodeBerLength(256), h("82 01 00"));
        CHECK_EQ(cams::encodeBerLength(265), h("82 01 09"));
        CHECK_EQ(cams::encodeBerLength(65535), h("82 FF FF"));
        CHECK_THROWS(cams::encodeBerLength(65536), cams::Error);
    });

    runner.add("tlv: BER length decoding round trip", [] {
        for (std::size_t length : {0u, 1u, 127u, 128u, 200u, 255u, 256u, 1000u, 65535u}) {
            const Bytes encoded = cams::encodeBerLength(length);
            const cams::BerLength decoded = cams::decodeBerLength(encoded);
            CHECK_EQ(decoded.length, length);
            CHECK_EQ(decoded.encodedSize, encoded.size());
        }
    });

    runner.add("tlv: malformed BER lengths are rejected", [] {
        CHECK_THROWS(cams::decodeBerLength(Bytes{}), cams::Error);
        CHECK_THROWS(cams::decodeBerLength(h("80")), cams::Error);
        CHECK_THROWS(cams::decodeBerLength(h("83 01 00 00")), cams::Error);
        CHECK_THROWS(cams::decodeBerLength(h("81")), cams::Error);
        CHECK_THROWS(cams::decodeBerLength(h("82 01")), cams::Error);
    });

    runner.add("tlv: encode multi-byte tags", [] {
        CHECK_EQ(cams::encodeTlv(0x5C, h("5F C1 05")), h("5C 03 5F C1 05"));
        CHECK_EQ(cams::encodeTlv(0x5FC105, h("AA")), h("5F C1 05 01 AA"));
        CHECK_EQ(cams::encodeTlv(0x7F49, Bytes{}), h("7F 49 00"));
    });

    runner.add("tlv: parse GENERATE response 7F49 { 81 modulus, 82 exponent }", [] {
        const Bytes modulus = sequence(256);
        const Bytes inner = concat(cams::encodeTlv(0x81, modulus), cams::encodeTlv(0x82, h("01 00 01")));
        const Bytes response = cams::encodeTlv(0x7F49, inner);
        // The header given in the brief, section 7.4 item 6.
        CHECK_EQ(Bytes(response.begin(), response.begin() + 9), h("7F 49 82 01 09 81 82 01 00"));

        const auto outer = cams::parseTlv(response);
        CHECK_EQ(outer.size(), 1u);
        CHECK_EQ(outer[0].tag, 0x7F49u);
        const auto fields = cams::parseTlv(outer[0].value);
        const cams::Tlv* n = cams::findTlv(fields, 0x81);
        const cams::Tlv* e = cams::findTlv(fields, 0x82);
        CHECK(n != nullptr);
        CHECK(e != nullptr);
        CHECK_EQ(n->value, modulus);
        CHECK_EQ(e->value, h("01 00 01"));
        CHECK(cams::findTlv(fields, 0x83) == nullptr);
    });

    runner.add("tlv: parse certificate object 53 { 70, 71, FE }", [] {
        const Bytes der = sequence(300);
        const Bytes body =
            concat(concat(cams::encodeTlv(0x70, der), cams::encodeTlv(0x71, h("00"))), cams::encodeTlv(0xFE, Bytes{}));
        const Bytes object = cams::encodeTlv(0x53, body);

        const auto outer = cams::parseTlv(object);
        CHECK_EQ(outer.size(), 1u);
        CHECK_EQ(outer[0].tag, 0x53u);
        const auto inner = cams::parseTlv(outer[0].value);
        CHECK_EQ(inner.size(), 3u);
        CHECK_EQ(inner[0].tag, 0x70u);
        CHECK_EQ(inner[0].value, der);
        CHECK_EQ(inner[1].tag, 0x71u);
        CHECK_EQ(inner[1].value, h("00"));
        CHECK_EQ(inner[2].tag, 0xFEu);
        CHECK(inner[2].value.empty());
    });

    runner.add("tlv: three-byte tag and sequence of TLVs", [] {
        const auto tlvs = cams::parseTlv(h("5F C1 05 02 AA BB 5C 00"));
        CHECK_EQ(tlvs.size(), 2u);
        CHECK_EQ(tlvs[0].tag, 0x5FC105u);
        CHECK_EQ(tlvs[0].value, h("AA BB"));
        CHECK_EQ(tlvs[1].tag, 0x5Cu);
        CHECK(tlvs[1].value.empty());
    });

    runner.add("tlv: truncated input is rejected", [] {
        CHECK_THROWS(cams::parseTlv(h("53 05 01 02")), cams::Error);
        CHECK_THROWS(cams::parseTlv(h("5F")), cams::Error);
        CHECK_THROWS(cams::parseTlv(h("5F C1")), cams::Error);
        CHECK_THROWS(cams::parseTlv(h("53")), cams::Error);
        CHECK_THROWS(cams::parseTlv(h("53 82 01")), cams::Error);
        CHECK_THROWS(cams::parseTlv(h("5F 81 81 81 01 00")), cams::Error);
    });
}

} // namespace cams_test
