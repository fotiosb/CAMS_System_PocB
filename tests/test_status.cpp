#include "fake_card.h"
#include "testing.h"

#include "cams/card_status.h"
#include "cams/crypto_root.h"
#include "cams/error.h"
#include "cams/file_io.h"
#include "cams/log.h"
#include "cams/paths.h"
#include "cams/pem.h"
#include "cams/piv.h"
#include "cams/root_store.h"
#include "cams/tlv.h"

#include <algorithm>
#include <cstddef>
#include <filesystem>
#include <string>
#include <vector>

namespace cams_test {

using cams::Bytes;

namespace {

const Bytes kSelect = h("00 A4 04 00 0B A0 00 00 03 08 00 00 10 00 01 00 00");
const Bytes kPinQuery = h("00 20 00 80");
const Bytes kGetDataCert = h("00 CB 3F FF 05 5C 03 5F C1 05 00");

// GET DATA reply for a 9A certificate, delivered as 256-byte GET RESPONSE chunks.
std::vector<FakeCard::Step> certificateReply(const Bytes& der)
{
    const Bytes object = cams::encodeTlv(
        0x53, concat(concat(cams::encodeTlv(0x70, der), cams::encodeTlv(0x71, h("00"))), cams::encodeTlv(0xFE, Bytes{})));
    std::vector<FakeCard::Step> steps{{kGetDataCert, h("61 00")}};
    for (std::size_t offset = 0; offset < object.size(); offset += 256) {
        const std::size_t end = std::min(object.size(), offset + 256);
        const Bytes chunk(object.begin() + static_cast<std::ptrdiff_t>(offset),
                          object.begin() + static_cast<std::ptrdiff_t>(end));
        steps.push_back({h("00 C0 00 00 00"), concat(chunk, end < object.size() ? h("61 00") : h("90 00"))});
    }
    return steps;
}

} // namespace

void addStatusTests(Runner& runner)
{
    runner.add("log: the sink receives each line written to the file", [] {
        const TempDir dir;
        const auto file = dir.path() / "log" / "datacenter.log";
        cams::Logger logger(file);
        std::vector<std::string> lines;
        logger.setSink([&lines](const std::string& line) { lines.push_back(line); });
        logger.info("test", "first\nline");
        logger.warn("test", "second");
        logger.setSink({});
        logger.info("test", "third");

        CHECK_EQ(lines.size(), 2u);
        CHECK(lines[0].ends_with(" INFO test first line"));
        CHECK(lines[1].ends_with(" WARN test second"));
        const std::string text = cams::readFile(file);
        CHECK_EQ(text.find(lines[0] + "\n"), 0u);
        CHECK(text.find(lines[1] + "\n") != std::string::npos);
        CHECK(text.find(" INFO test third\n") != std::string::npos);
    });

    runner.add("root status: absent, present, broken", [] {
        const TempDir dir;
        const cams::DataLayout layout = cams::DataLayout::under(dir.path());

        cams::RootStatus status = cams::rootStatus(layout);
        CHECK(!status.present);
        CHECK(!status.certificate.has_value());
        CHECK(status.problem.empty());

        cams::createRoot(layout, false);
        status = cams::rootStatus(layout);
        CHECK(status.present);
        CHECK(status.certificate.has_value());
        CHECK_EQ(status.certificate->subject, "CN=CAMS Demo Root CA, O=CAMS Demo");
        CHECK(status.problem.empty());

        std::filesystem::remove(layout.rootKeyFile());
        status = cams::rootStatus(layout);
        CHECK(status.present);
        CHECK(!status.certificate.has_value());
        CHECK(status.problem.find("rootinit") != std::string::npos);
    });

    runner.add("card status: PIN tries and a certificate in 9A", [] {
        const cams::RootCa root = cams::generateRoot();
        const Bytes der = cams::certificateToDer(root.cert.get());
        std::vector<FakeCard::Step> steps{{kSelect, h("90 00")}, {kPinQuery, h("63 C3")}};
        for (const FakeCard::Step& step : certificateReply(der)) steps.push_back(step);
        FakeCard card(steps);
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel);

        cams::CardStatus status;
        cams::readPivStatus(piv, status);
        CHECK(card.allConsumed());
        CHECK(status.pin.state == cams::PinState::TriesLeft);
        CHECK_EQ(cams::describePin(status.pin), "3");
        CHECK(status.certificateDer.has_value());
        CHECK_EQ(*status.certificateDer, der);
        CHECK(status.certificate.has_value());
        CHECK_EQ(status.certificate->subject, "CN=CAMS Demo Root CA, O=CAMS Demo");
        CHECK(status.certificateProblem.empty());
    });

    runner.add("card status: no certificate, blocked PIN, unparseable certificate", [] {
        std::vector<FakeCard::Step> steps{
            {kSelect, h("90 00")}, {kPinQuery, h("69 83")}, {kGetDataCert, h("6A 82")},
            {kSelect, h("90 00")}, {kPinQuery, h("90 00")},
        };
        for (const FakeCard::Step& step : certificateReply(sequence(40))) steps.push_back(step);
        FakeCard card(steps);
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel);

        cams::CardStatus status;
        cams::readPivStatus(piv, status);
        CHECK(status.pin.state == cams::PinState::Blocked);
        CHECK_EQ(cams::describePin(status.pin), "BLOCKED");
        CHECK(!status.certificateDer.has_value());
        CHECK(!status.certificate.has_value());

        cams::readPivStatus(piv, status);
        CHECK(card.allConsumed());
        CHECK_EQ(cams::describePin(status.pin), "already verified");
        CHECK(status.certificateDer.has_value());
        CHECK(!status.certificate.has_value());
        CHECK(!status.certificateProblem.empty());
    });

    runner.add("card status: a refused SELECT throws CardError", [] {
        FakeCard card({{kSelect, h("6A 82")}});
        cams::ApduChannel channel(card);
        cams::PivCard piv(channel);
        cams::CardStatus status;
        CHECK_THROWS(cams::readPivStatus(piv, status), cams::CardError);
        CHECK(card.allConsumed());
    });
}

} // namespace cams_test
