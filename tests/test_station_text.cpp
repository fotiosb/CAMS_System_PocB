#include "testing.h"

#include "cams/proto.h"
#include "cams/station_text.h"

namespace cams_test {

namespace {

std::string textFor(const std::string& reason, std::optional<int> triesLeft = std::nullopt)
{
    cams::LoginResult result;
    result.reason = reason;
    result.triesLeft = triesLeft;
    return cams::loginFailureText(result);
}

} // namespace

void addStationTextTests(Runner& runner)
{
    runner.add("station text: each reason code in plain language", [] {
        CHECK_EQ(textFor(cams::reason::kWrongPin, 2), "Wrong PIN. 2 tries left.");
        CHECK_EQ(textFor(cams::reason::kPinBlocked), "This card's PIN is blocked.");
        CHECK_EQ(textFor(cams::reason::kCardNotActive), "This card has been revoked.");
        CHECK_EQ(textFor(cams::reason::kUnknownCard), "This card is not registered.");
        CHECK_EQ(textFor(cams::reason::kCertNotTrusted), "This card was not issued by CAMS.");
        CHECK_EQ(textFor(cams::reason::kNoCertificate), "This card has not been issued.");
        CHECK_EQ(textFor(cams::reason::kDatacenterUnreachable), "The Data Center could not be reached.");
    });

    runner.add("station text: any other reason", [] {
        for (const char* reason : {cams::reason::kBadSignature, cams::reason::kCardError, cams::reason::kNoCard,
                                   cams::reason::kMalformed, cams::reason::kUnknownNonce, cams::reason::kExpiredNonce,
                                   cams::reason::kInternalError, cams::reason::kInvalidAddress, "something_new"}) {
            CHECK_EQ(textFor(reason), "The login could not be completed.");
        }
    });

    runner.add("station text: Data Center address", [] {
        const auto address = cams::parseDatacenterAddress("127.0.0.1:5050");
        CHECK(address.has_value());
        CHECK_EQ(address->host, "127.0.0.1");
        CHECK_EQ(address->port, 5050);
        CHECK_EQ(cams::parseDatacenterAddress("  localhost:1 ")->host, "localhost");
        CHECK_EQ(cams::parseDatacenterAddress("localhost:65535")->port, 65535);
        for (const char* bad : {"", "127.0.0.1", ":5050", "127.0.0.1:", "127.0.0.1:0", "127.0.0.1:65536",
                                "127.0.0.1:50x", "127.0.0.1:+50", "a b:5050", "::1:5050", "127.0.0.1:005050"}) {
            CHECK(!cams::parseDatacenterAddress(bad).has_value());
        }
    });
}

} // namespace cams_test
