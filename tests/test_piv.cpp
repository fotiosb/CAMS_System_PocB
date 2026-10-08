#include "fake_card.h"
#include "testing.h"

#include "cams/error.h"
#include "cams/piv.h"
#include "cams/tlv.h"

namespace cams_test {

using cams::Bytes;

namespace {

const Bytes kGetDataCert = h("00 CB 3F FF 05 5C 03 5F C1 05 00");
const Bytes kPinQuery = h("00 20 00 80");

} // namespace

void addPivTests(Runner& runner)
{
    runner.add("piv: PIN padding", [] {
        CHECK_EQ(cams::padPin("123456"), h("31 32 33 34 35 36 FF FF"));
        CHECK_EQ(cams::padPin("1234567"), h("31 32 33 34 35 36 37 FF"));
        CHECK_EQ(cams::padPin("12345678"), h("31 32 33 34 35 36 37 38"));
        CHECK_EQ(cams::padPin("000000"), h("30 30 30 30 30 30 FF FF"));
    });

    runner.add("piv: invalid PINs are rejected", [] {
        CHECK_THROWS(cams::padPin(""), cams::Error);
        CHECK_THROWS(cams::padPin("12345"), cams::Error);
        CHECK_THROWS(cams::padPin("123456789"), cams::Error);
        CHECK_THROWS(cams::padPin("12a456"), cams::Error);
        CHECK_THROWS(cams::padPin("12 456"), cams::Error);
    });

    runner.add("piv: SELECT sends the PIV AID and fails on an error SW", [] {
        FakeCard card({
            {h("00 A4 04 00 0B A0 00 00 03 08 00 00 10 00 01 00 00"), h("61 05")},
            {h("00 C0 00 00 05"), h("61 03 4F 01 00 90 00")},
            {h("00 A4 04 00 0B A0 00 00 03 08 00 00 10 00 01 00 00"), h("6A 82")},
        });
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel);
        piv.select();
        CHECK_THROWS(piv.select(), cams::CardError);
        CHECK(card.allConsumed());
    });

    runner.add("piv: PIN tries query states", [] {
        FakeCard card({
            {kPinQuery, h("63 C3")},
            {kPinQuery, h("63 C0")},
            {kPinQuery, h("90 00")},
            {kPinQuery, h("69 83")},
            {kPinQuery, h("6A 88")},
        });
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel);

        cams::PinStatus s = piv.pinStatus();
        CHECK(s.state == cams::PinState::TriesLeft);
        CHECK_EQ(s.triesLeft, 3);
        s = piv.pinStatus();
        CHECK(s.state == cams::PinState::TriesLeft);
        CHECK_EQ(s.triesLeft, 0);
        CHECK(piv.pinStatus().state == cams::PinState::Verified);
        CHECK(piv.pinStatus().state == cams::PinState::Blocked);
        try {
            piv.pinStatus();
            CHECK(false);
        } catch (const cams::CardError& e) {
            CHECK_EQ(e.sw(), 0x6A88);
        }
        CHECK(card.allConsumed());
    });

    runner.add("piv: GET DATA certificate unwraps 53 / 70", [] {
        const Bytes der = sequence(700);
        const Bytes object = cams::encodeTlv(
            0x53, concat(concat(cams::encodeTlv(0x70, der), cams::encodeTlv(0x71, h("00"))), cams::encodeTlv(0xFE, Bytes{})));
        // 3 x 256 bytes arrive through GET RESPONSE; the rest with 90 00.
        CHECK(object.size() > 512);
        const Bytes a(object.begin(), object.begin() + 256);
        const Bytes b(object.begin() + 256, object.begin() + 512);
        const Bytes c(object.begin() + 512, object.end());
        FakeCard card({
            {kGetDataCert, h("61 00")},
            {h("00 C0 00 00 00"), concat(a, h("61 00"))},
            {h("00 C0 00 00 00"), concat(b, h("61 00"))},
            {h("00 C0 00 00 00"), concat(c, h("90 00"))},
        });
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel);
        const auto cert = piv.readCertificate9A();
        CHECK(cert.has_value());
        CHECK_EQ(*cert, der);
        CHECK(card.allConsumed());
    });

    runner.add("piv: GET DATA certificate absent", [] {
        FakeCard card({
            {kGetDataCert, h("6A 82")},
            {kGetDataCert, h("53 00 90 00")},
            {kGetDataCert, h("69 82")},
            {kGetDataCert, h("54 00 90 00")},
        });
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel);
        CHECK(!piv.readCertificate9A().has_value());
        CHECK(!piv.readCertificate9A().has_value());
        CHECK_THROWS(piv.readCertificate9A(), cams::CardError);
        CHECK_THROWS(piv.readCertificate9A(), cams::Error);
        CHECK(card.allConsumed());
    });
}

} // namespace cams_test
