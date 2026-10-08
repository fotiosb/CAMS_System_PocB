#include "fake_card.h"
#include "testing.h"

#include "cams/apdu.h"
#include "cams/error.h"
#include "cams/piv.h"

namespace cams_test {

using cams::Bytes;
using cams::Command;

namespace {

Command putData(std::size_t dataLength, std::optional<std::uint16_t> le)
{
    return {0x00, 0xDB, 0x3F, 0xFF, sequence(dataLength), le};
}

} // namespace

void addApduTests(Runner& runner)
{
    runner.add("apdu: short encoding of the four cases", [] {
        CHECK_EQ(cams::encodeCommand({0x00, 0x20, 0x00, 0x80, {}, std::nullopt}), h("00 20 00 80"));
        CHECK_EQ(cams::encodeCommand({0x00, 0xC0, 0x00, 0x00, {}, 16}), h("00 C0 00 00 10"));
        CHECK_EQ(cams::encodeCommand({0x00, 0xC0, 0x00, 0x00, {}, 256}), h("00 C0 00 00 00"));
        CHECK_EQ(cams::encodeCommand({0x00, 0x20, 0x00, 0x80, h("31 32"), std::nullopt}), h("00 20 00 80 02 31 32"));
        CHECK_EQ(cams::encodeCommand({0x00, 0xCB, 0x3F, 0xFF, h("5C 03 5F C1 05"), 256}),
                 h("00 CB 3F FF 05 5C 03 5F C1 05 00"));
        CHECK_EQ(cams::encodeCommand({0x00, 0xCB, 0x3F, 0xFF, h("5C 03 5F C1 05"), 256}, false),
                 h("00 CB 3F FF 05 5C 03 5F C1 05"));
        CHECK_THROWS(cams::encodeCommand(putData(256, std::nullopt)), cams::Error);
        CHECK_THROWS(cams::encodeCommand({0x00, 0xC0, 0x00, 0x00, {}, 257}), cams::Error);
        CHECK_THROWS(cams::encodeCommand({0x00, 0xC0, 0x00, 0x00, {}, 0}), cams::Error);
    });

    runner.add("apdu: chaining splitter chunk sizes, CLA and Le", [] {
        struct Case {
            std::size_t length;
            std::vector<std::size_t> chunks;
        };
        const std::vector<Case> cases = {
            {0, {0}}, {1, {1}}, {255, {255}}, {256, {255, 1}}, {510, {255, 255}}, {511, {255, 255, 1}},
            {600, {255, 255, 90}},
        };
        for (const Case& c : cases) {
            const Command original = putData(c.length, 256);
            const auto chunks = cams::splitForChaining(original);
            CHECK_EQ(chunks.size(), c.chunks.size());
            Bytes joined;
            for (std::size_t i = 0; i < chunks.size(); ++i) {
                const bool last = i + 1 == chunks.size();
                CHECK_EQ(chunks[i].data.size(), c.chunks[i]);
                CHECK_EQ(chunks[i].cla, last ? 0x00 : 0x10);
                CHECK_EQ(chunks[i].ins, 0xDB);
                CHECK_EQ(chunks[i].p1, 0x3F);
                CHECK_EQ(chunks[i].p2, 0xFF);
                CHECK(chunks[i].le.has_value() == last);
                joined = concat(joined, chunks[i].data);
            }
            CHECK_EQ(joined, original.data);
        }
    });

    runner.add("apdu: chaining preserves a CLA without Le", [] {
        const auto chunks = cams::splitForChaining({0x00, 0xDB, 0x3F, 0xFF, sequence(300), std::nullopt});
        CHECK_EQ(chunks.size(), 2u);
        CHECK(!chunks[0].le.has_value());
        CHECK(!chunks[1].le.has_value());
    });

    runner.add("apdu: chained command goes out as 10 ... then 00 ... with Le only last", [] {
        const Bytes data = sequence(256);
        FakeCard card({
            {concat(h("10 DB 3F FF FF"), Bytes(data.begin(), data.begin() + 255)), h("90 00")},
            {h("00 DB 3F FF 01 FF 00"), h("90 00")},
        });
        cams::ApduChannel channel(card);
        const cams::Response r = channel.transmit({0x00, 0xDB, 0x3F, 0xFF, data, 256});
        CHECK_EQ(r.sw, 0x9000);
        CHECK(card.allConsumed());
    });

    runner.add("apdu: chaining stops at the first intermediate response that is not 9000", [] {
        const Bytes data = sequence(600);
        FakeCard card({
            {concat(h("10 DB 3F FF FF"), Bytes(data.begin(), data.begin() + 255)), h("6A 80")},
        });
        cams::ApduChannel channel(card);
        const cams::Response r = channel.transmit({0x00, 0xDB, 0x3F, 0xFF, data, std::nullopt});
        CHECK_EQ(r.sw, 0x6A80);
        CHECK(card.allConsumed());
    });

    runner.add("apdu: 61xx triggers GET RESPONSE until 9000, 61 00 means 256", [] {
        const Bytes part1 = sequence(16);
        const Bytes part2 = sequence(256);
        const Bytes part3 = sequence(9);
        FakeCard card({
            {h("00 47 00 9A 05 AC 03 80 01 07 00"), h("61 10")},
            {h("00 C0 00 00 10"), concat(part1, h("61 00"))},
            {h("00 C0 00 00 00"), concat(part2, h("61 09"))},
            {h("00 C0 00 00 09"), concat(part3, h("90 00"))},
        });
        cams::ApduChannel channel(card);
        const cams::Response r = channel.transmit({0x00, 0x47, 0x00, 0x9A, h("AC 03 80 01 07"), 256});
        CHECK_EQ(r.sw, 0x9000);
        CHECK_EQ(r.data, concat(concat(part1, part2), part3));
        CHECK(card.allConsumed());
    });

    runner.add("apdu: 6Cxx resends the same command with Le = SW2", [] {
        const Bytes payload = sequence(32);
        FakeCard card({
            {h("00 CA 00 00 00"), h("6C 20")},
            {h("00 CA 00 00 20"), concat(payload, h("90 00"))},
        });
        cams::ApduChannel channel(card);
        const cams::Response r = channel.transmit({0x00, 0xCA, 0x00, 0x00, {}, 256});
        CHECK_EQ(r.sw, 0x9000);
        CHECK_EQ(r.data, payload);
        CHECK(card.allConsumed());
    });

    runner.add("apdu: T=0 omits Le on case-4 commands and relies on 61xx", [] {
        const Bytes fci = sequence(20);
        FakeCard card(
            {
                {h("00 A4 04 00 0B A0 00 00 03 08 00 00 10 00 01 00"), h("61 14")},
                {h("00 C0 00 00 14"), concat(fci, h("90 00"))},
            },
            true);
        cams::ApduChannel channel(card);
        const cams::Response r =
            channel.transmit({0x00, 0xA4, 0x04, 0x00, Bytes(cams::kPivAid.begin(), cams::kPivAid.end()), 256});
        CHECK_EQ(r.sw, 0x9000);
        CHECK_EQ(r.data, fci);
        CHECK(card.allConsumed());
    });

    runner.add("apdu: response without status word is an error", [] {
        FakeCard card({{h("00 20 00 80"), h("90")}});
        cams::ApduChannel channel(card);
        CHECK_THROWS(channel.transmit({0x00, 0x20, 0x00, 0x80, {}, std::nullopt}), cams::Error);
    });

    runner.add("apdu: log shows header, Lc and SW; PIN data is redacted", [] {
        const Bytes pinBlock = cams::padPin("123456");
        FakeCard card({
            {concat(h("00 20 00 80 08"), pinBlock), h("63 C2")},
            {concat(h("00 24 00 80 10"), concat(pinBlock, cams::padPin("654321"))), h("90 00")},
            {h("00 CB 3F FF 05 5C 03 5F C1 05 00"), h("6A 82")},
        });
        std::vector<std::string> lines;
        cams::ApduChannel channel(card, [&lines](const std::string& line) { lines.push_back(line); });
        channel.transmit({0x00, 0x20, 0x00, 0x80, pinBlock, std::nullopt});
        channel.transmit({0x00, 0x24, 0x00, 0x80, concat(pinBlock, cams::padPin("654321")), std::nullopt});
        channel.transmit({0x00, 0xCB, 0x3F, 0xFF, h("5C 03 5F C1 05"), 256});

        CHECK_EQ(lines.size(), 3u);
        CHECK_EQ(lines[0], std::string("00 20 00 80 Lc=8 data=<redacted> -> SW 63C2"));
        CHECK_EQ(lines[1], std::string("00 24 00 80 Lc=16 data=<redacted> -> SW 9000"));
        CHECK_EQ(lines[2], std::string("00 CB 3F FF Lc=5 -> SW 6A82"));
        for (const std::string& line : lines) {
            CHECK(line.find("31 32") == std::string::npos);
            CHECK(line.find("3132") == std::string::npos);
        }
    });
}

} // namespace cams_test
