#include "fake_card.h"
#include "testing.h"

#include "cams/error.h"
#include "cams/piv.h"

#include <string>

namespace cams_test {

using cams::Bytes;

namespace {

// Default card management key (section 3) and the block ciphertexts computed with the
// openssl command-line tool, e.g. `openssl enc -des-ede3 -K <key> -nopad`.
const Bytes kDefaultKey24 = h("010203040506070801020304050607080102030405060708");
const Bytes kDefaultKey16 = h("01020304050607080102030405060708");
const Bytes kPlain8 = h("0011223344556677");
const Bytes kPlain16 = h("00112233445566778899AABBCCDDEEFF");
const Bytes kCipher3Des = h("26604d88e55bd3e7");
const Bytes kCipherAes128 = h("748a7cd2c60f936f20f5a1fc1c1e36e3");
const Bytes kCipherAes192 = h("c53c74bb02939c2fd3d923078f3e757d");

cams::RandomSource fixedRandom(const Bytes& value)
{
    return [value](std::size_t) { return value; };
}

// Witness W = E(K, P) so that the decrypted witness is P; challenge C = P so that R = E(K, P) = W.
std::vector<FakeCard::Step> mutualAuthSteps(const std::string& alg, const std::string& lc2, const std::string& inner2,
                                            const std::string& b, const Bytes& plain, const Bytes& cipher,
                                            const Bytes& response)
{
    const Bytes witnessReply = concat(concat(h("7C"), h(b == "08" ? "0A" : "12")), concat(h("80" + b), cipher));
    const Bytes step2 = concat(concat(h("00 87 " + alg + " 9B " + lc2 + " 7C " + inner2 + " 80 " + b), plain),
                               concat(concat(h("81 " + b), plain), h("00")));
    const Bytes responseReply = concat(concat(h("7C"), h(b == "08" ? "0A" : "12")), concat(h("82" + b), response));
    return {
        {h("00 87 " + alg + " 9B 04 7C 02 80 00 00"), concat(witnessReply, h("90 00"))},
        {step2, concat(responseReply, h("90 00"))},
    };
}

} // namespace

void addPivOpsTests(Runner& runner)
{
    runner.add("mgmt key: 3DES mutual authentication with the default key", [] {
        FakeCard card(mutualAuthSteps("03", "16", "14", "08", kPlain8, kCipher3Des, kCipher3Des));
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel, fixedRandom(kPlain8));
        piv.authenticateManagementKey(cams::kAlg3Des, kDefaultKey24);
        CHECK(card.allConsumed());
    });

    runner.add("mgmt key: AES-128 mutual authentication", [] {
        FakeCard card(mutualAuthSteps("08", "26", "24", "10", kPlain16, kCipherAes128, kCipherAes128));
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel, fixedRandom(kPlain16));
        piv.authenticateManagementKey(cams::kAlgAes128, kDefaultKey16);
        CHECK(card.allConsumed());
    });

    runner.add("mgmt key: AES-192 mutual authentication", [] {
        FakeCard card(mutualAuthSteps("0A", "26", "24", "10", kPlain16, kCipherAes192, kCipherAes192));
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel, fixedRandom(kPlain16));
        piv.authenticateManagementKey(cams::kAlgAes192, kDefaultKey24);
        CHECK(card.allConsumed());
    });

    runner.add("mgmt key: a card response that does not match the challenge fails", [] {
        FakeCard card(mutualAuthSteps("03", "16", "14", "08", kPlain8, kCipher3Des, h("0000000000000000")));
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel, fixedRandom(kPlain8));
        CHECK_THROWS(piv.authenticateManagementKey(cams::kAlg3Des, kDefaultKey24), cams::Error);
        CHECK(card.allConsumed());
    });

    runner.add("mgmt key: a refusal stops after one attempt", [] {
        std::vector<FakeCard::Step> steps = mutualAuthSteps("03", "16", "14", "08", kPlain8, kCipher3Des, kCipher3Des);
        steps[1].reply = h("69 82");
        FakeCard card(steps); // a retry would be an unexpected extra APDU
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel, fixedRandom(kPlain8));
        try {
            piv.authenticateManagementKey(cams::kAlg3Des, kDefaultKey24);
            CHECK(false);
        } catch (const cams::CardError& e) {
            CHECK_EQ(e.sw(), 0x6982);
        }
        CHECK(card.allConsumed());
    });

    runner.add("mgmt key: wrong key length or algorithm is rejected before any APDU", [] {
        FakeCard card({});
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel, fixedRandom(kPlain8));
        CHECK_THROWS(piv.authenticateManagementKey(cams::kAlg3Des, kDefaultKey16), cams::Error);
        CHECK_THROWS(piv.authenticateManagementKey(cams::kAlgAes128, kDefaultKey24), cams::Error);
        CHECK_THROWS(piv.authenticateManagementKey(0x07, kDefaultKey24), cams::Error);
    });

    runner.add("piv: GENERATE RSA-2048 parses 7F49 / 81 / 82 through GET RESPONSE", [] {
        Bytes modulus = sequence(256);
        modulus[0] = 0xC1;
        const Bytes reply = concat(concat(h("7F 49 82 01 09 81 82 01 00"), modulus), h("82 03 01 00 01"));
        CHECK_EQ(reply.size(), 270);
        const Bytes first(reply.begin(), reply.begin() + 256);
        const Bytes rest(reply.begin() + 256, reply.end());
        FakeCard card({
            {h("00 47 00 9A 05 AC 03 80 01 07 00"), h("61 00")},
            {h("00 C0 00 00 00"), concat(first, h("61 0E"))},
            {h("00 C0 00 00 0E"), concat(rest, h("90 00"))},
        });
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel);
        const cams::RsaPublicKey key = piv.generateRsa2048In9A();
        CHECK_EQ(key.modulus, modulus);
        CHECK_EQ(key.exponent, h("01 00 01"));
        CHECK(card.allConsumed());
    });

    runner.add("piv: GENERATE refusal throws CardError", [] {
        FakeCard card({{h("00 47 00 9A 05 AC 03 80 01 07 00"), h("69 82")}});
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel);
        CHECK_THROWS(piv.generateRsa2048In9A(), cams::CardError);
    });

    runner.add("piv: PUT DATA certificate is chained in 255-byte chunks without Le", [] {
        const Bytes der = sequence(600);
        // 5C 03 5F C1 05 53 82 02 61 [70 82 02 58 <600> 71 01 00 FE 00]: 618 bytes.
        const Bytes data =
            concat(concat(h("5C 03 5F C1 05 53 82 02 61 70 82 02 58"), der), h("71 01 00 FE 00"));
        CHECK_EQ(data.size(), 618);
        const auto part = [&](std::size_t from, std::size_t size) {
            return Bytes(data.begin() + static_cast<std::ptrdiff_t>(from),
                         data.begin() + static_cast<std::ptrdiff_t>(from + size));
        };
        FakeCard card({
            {concat(h("10 DB 3F FF FF"), part(0, 255)), h("90 00")},
            {concat(h("10 DB 3F FF FF"), part(255, 255)), h("90 00")},
            {concat(h("00 DB 3F FF 6C"), part(510, 108)), h("90 00")},
        });
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel);
        piv.writeCertificate9A(der);
        CHECK(card.allConsumed());
    });

    runner.add("piv: PUT DATA refusal in a middle chunk throws CardError", [] {
        const Bytes der = sequence(600);
        const Bytes data = concat(concat(h("5C 03 5F C1 05 53 82 02 61 70 82 02 58"), der), h("71 01 00 FE 00"));
        FakeCard card({{concat(h("10 DB 3F FF FF"), Bytes(data.begin(), data.begin() + 255)), h("69 82")}});
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel);
        CHECK_THROWS(piv.writeCertificate9A(der), cams::CardError);
        CHECK(card.allConsumed());
    });

    runner.add("piv: SIGN with 9A chains the request and collects the signature", [] {
        const Bytes em = sequence(256);
        const Bytes data = concat(h("7C 82 01 06 82 00 81 82 01 00"), em);
        CHECK_EQ(data.size(), 266);
        Bytes signature = sequence(256);
        signature[0] = 0x5A;
        const Bytes reply = concat(h("7C 82 01 04 82 82 01 00"), signature);
        FakeCard card({
            {concat(h("10 87 07 9A FF"), Bytes(data.begin(), data.begin() + 255)), h("90 00")},
            {concat(concat(h("00 87 07 9A 0B"), Bytes(data.begin() + 255, data.end())), h("00")), h("61 00")},
            {h("00 C0 00 00 00"), concat(Bytes(reply.begin(), reply.begin() + 256), h("61 08"))},
            {h("00 C0 00 00 08"), concat(Bytes(reply.begin() + 256, reply.end()), h("90 00"))},
        });
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel);
        CHECK_EQ(piv.sign9A(em), signature);
        CHECK(card.allConsumed());
    });

    runner.add("piv: SIGN without a verified PIN throws CardError", [] {
        const Bytes data = concat(h("7C 82 01 06 82 00 81 82 01 00"), sequence(256));
        FakeCard card({
            {concat(h("10 87 07 9A FF"), Bytes(data.begin(), data.begin() + 255)), h("90 00")},
            {concat(concat(h("00 87 07 9A 0B"), Bytes(data.begin() + 255, data.end())), h("00")), h("69 82")},
        });
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel);
        CHECK_THROWS(piv.sign9A(sequence(256)), cams::CardError);
    });

    runner.add("piv: VERIFY sends the padded PIN once and reports tries left", [] {
        FakeCard card({
            {h("00 20 00 80 08 31 32 33 34 35 36 FF FF"), h("90 00")},
            {h("00 20 00 80 08 31 32 33 34 35 36 FF FF"), h("63 C2")},
        });
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel);
        piv.verifyPin("123456");
        try {
            piv.verifyPin("123456");
            CHECK(false);
        } catch (const cams::CardError& e) {
            CHECK_EQ(e.sw(), 0x63C2);
            CHECK(std::string(e.what()).find("2 tries left") != std::string::npos);
        }
        CHECK(card.allConsumed());
    });

    runner.add("piv: CHANGE PIN sends old and new PIN padded to 8 bytes each", [] {
        FakeCard card({
            {h("00 24 00 80 10 31 32 33 34 35 36 FF FF 38 37 36 35 34 33 32 31"), h("90 00")},
            {h("00 24 00 80 10 31 32 33 34 35 36 FF FF 38 37 36 35 34 33 32 31"), h("69 83")},
        });
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel);
        piv.changePin("123456", "87654321");
        CHECK_THROWS(piv.changePin("123456", "87654321"), cams::CardError);
        CHECK_THROWS(piv.changePin("123456", "1234"), cams::Error);
        CHECK(card.allConsumed());
    });

    runner.add("apdu: VERIFY and CHANGE PIN data are redacted in the log", [] {
        std::vector<std::string> lines;
        FakeCard card({
            {h("00 20 00 80 08 31 32 33 34 35 36 FF FF"), h("90 00")},
            {h("00 24 00 80 10 31 32 33 34 35 36 FF FF 38 37 36 35 34 33 32 31"), h("90 00")},
        });
        cams::ApduChannel channel(card, [&lines](const std::string& line) { lines.push_back(line); });
        cams::PivCard piv(channel);
        piv.verifyPin("123456");
        piv.changePin("123456", "87654321");
        CHECK_EQ(lines.size(), 2);
        for (const std::string& line : lines) {
            CHECK(line.find("<redacted>") != std::string::npos);
            CHECK(line.find("31") == std::string::npos);
        }
    });
}

} // namespace cams_test
