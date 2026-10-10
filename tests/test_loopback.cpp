#include "fake_card.h"
#include "login_fixture.h"
#include "soft_piv_card.h"
#include "testing.h"

#include "cams/file_io.h"
#include "cams/log.h"
#include "cams/station.h"
#include "cams/verifier.h"
#include "cams/verifier_server.h"

#include <QCoreApplication>

#include <chrono>
#include <future>
#include <string>
#include <vector>

namespace cams_test {

using namespace std::chrono_literals;

namespace {

constexpr char kPin[] = "246810";

// A verifier listening on 127.0.0.1 (any free port) over a LoginFixture, and a station log.
struct Loopback {
    LoginFixture fixture;
    std::vector<cams::VerifierEvent> events;
    cams::VerifierService service{fixture.layout, fixture.logger,
                                  [this](const cams::VerifierEvent& e) { events.push_back(e); }};
    cams::VerifierServer server{service, fixture.logger};
    cams::Logger stationLog{fixture.dir.path() / "station" / "station.log"};

    Loopback() { server.listen("127.0.0.1", 0); }

    cams::LoginParams params(const std::string& pin = kPin) const
    {
        cams::LoginParams p;
        p.reader = "Soft PIV reader";
        p.pin = pin;
        p.host = "127.0.0.1";
        p.port = server.port();
        p.timeout = 5s;
        return p;
    }

    // Runs the station login on a worker thread while this thread serves the verifier's socket.
    cams::LoginResult login(cams::Transport& card, const cams::LoginParams& p)
    {
        const cams::LoginService station(stationLog);
        auto done = std::async(std::launch::async, [&] { return station.loginWithTransport(card, p); });
        const auto deadline = std::chrono::steady_clock::now() + 30s;
        while (done.wait_for(5ms) != std::future_status::ready) {
            QCoreApplication::processEvents();
            if (std::chrono::steady_clock::now() > deadline) throw Failure{"the login did not finish within 30 s"};
        }
        QCoreApplication::processEvents(); // deliver anything still queued
        return done.get();
    }

    std::string stationText() const { return cams::readFile(fixture.dir.path() / "station" / "station.log"); }
};

SoftPivCard issuedCard(const LoginMaterial& m, int tries = 3)
{
    return SoftPivCard(m.cardKey.get(), m.certDer, kPin, tries);
}

} // namespace

void addLoopbackTests(Runner& runner)
{
    runner.add("loopback: station login over a real socket on 127.0.0.1", [] {
        Loopback net;
        SoftPivCard card = issuedCard(net.fixture.material);
        const cams::LoginResult result = net.login(card, net.params());
        CHECK(result.ok);
        CHECK_EQ(result.reason, "");
        CHECK_EQ(result.clinician.name, "Jane Doe");
        CHECK_EQ(result.clinician.username, "jdoe");
        CHECK_EQ(result.clinician.clinic, "CLINIC-DEMO-01");
        CHECK_EQ(result.clinician.cardId, net.fixture.material.cardId);
        CHECK_EQ(card.verifyCount(), 1);
        CHECK_EQ(card.signCount(), 1);
        CHECK_EQ(net.events.size(), 1);
        CHECK(net.events[0].ok);
        CHECK(net.events[0].peer.starts_with("127.0.0.1:"));
        CHECK(net.fixture.log().find("OK cardId=" + net.fixture.material.cardId) != std::string::npos);
        const std::string station = net.stationText();
        CHECK(station.find("INFO station login attempt reader=\"Soft PIV reader\"") != std::string::npos);
        CHECK(station.find("INFO station login OK") != std::string::npos);
        CHECK(station.find(kPin) == std::string::npos); // the PIN is never logged
        CHECK(station.find("<redacted>") != std::string::npos);
    });

    runner.add("login: verifier reasons pass through unchanged", [] {
        Loopback net;
        net.fixture.store.save(net.fixture.record("revoked"));
        SoftPivCard card = issuedCard(net.fixture.material);
        const cams::LoginResult result = net.login(card, net.params());
        CHECK(!result.ok);
        CHECK_EQ(result.reason, "card_not_active");
        CHECK(net.stationText().find("login failed reader=\"Soft PIV reader\" reason=card_not_active") != std::string::npos);
    });

    runner.add("login: wrong PIN reports tries left and is not retried", [] {
        Loopback net;
        SoftPivCard card = issuedCard(net.fixture.material);
        const cams::LoginResult result = net.login(card, net.params("135790"));
        CHECK(!result.ok);
        CHECK_EQ(result.reason, "wrong_pin");
        CHECK(result.triesLeft.has_value());
        CHECK_EQ(*result.triesLeft, 2);
        CHECK(result.detail.find("63C2") != std::string::npos);
        CHECK_EQ(card.verifyCount(), 1);
        CHECK_EQ(card.signCount(), 0);
        CHECK(net.events.empty()); // no login request reached the verifier
        CHECK(net.stationText().find("reason=wrong_pin triesLeft=2") != std::string::npos);
    });

    runner.add("login: blocked PIN", [] {
        Loopback net;
        SoftPivCard card = issuedCard(net.fixture.material, 0);
        const cams::LoginResult result = net.login(card, net.params());
        CHECK_EQ(result.reason, "pin_blocked");
        CHECK_EQ(card.signCount(), 0);
    });

    runner.add("login: card without a certificate", [] {
        Loopback net;
        SoftPivCard card(net.fixture.material.cardKey.get(), std::nullopt, kPin);
        const cams::LoginResult result = net.login(card, net.params());
        CHECK_EQ(result.reason, "no_certificate");
        CHECK_EQ(card.verifyCount(), 0);
    });

    runner.add("login: Data Center unreachable, no PIN sent", [] {
        Loopback net;
        cams::LoginParams p = net.params();
        net.server.close(); // nothing listens on that port any more
        SoftPivCard card = issuedCard(net.fixture.material);
        const cams::LoginResult result = net.login(card, p);
        CHECK_EQ(result.reason, "datacenter_unreachable");
        CHECK_EQ(card.verifyCount(), 0);
    });

    runner.add("login: other card failures are card_error with the status word", [] {
        Loopback net;
        SoftPivCard card = issuedCard(net.fixture.material);
        card.failSelectWith(0x6A82);
        const cams::LoginResult result = net.login(card, net.params());
        CHECK_EQ(result.reason, "card_error");
        CHECK(result.detail.find("6A82") != std::string::npos);
    });

    runner.add("login: a malformed PIN is rejected before any APDU", [] {
        Loopback net;
        SoftPivCard card = issuedCard(net.fixture.material);
        for (const char* pin : {"12345", "123456789", "12345a"}) {
            CHECK_EQ(net.login(card, net.params(pin)).reason, "invalid_pin");
        }
        CHECK_EQ(card.apduCount(), 0);
    });
}

} // namespace cams_test
