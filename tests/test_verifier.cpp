#include "fake_card.h"
#include "login_fixture.h"
#include "soft_key.h"
#include "testing.h"

#include "cams/file_io.h"
#include "cams/proto.h"
#include "cams/random.h"
#include "cams/verifier.h"

#include <chrono>
#include <ctime>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

namespace cams_test {

using cams::Bytes;
namespace proto = cams::proto;

namespace {

constexpr char kPeer[] = "127.0.0.1:40000";

// A verifier over a LoginFixture, with a clock the test moves and every event recorded.
struct VerifierHarness {
    LoginFixture fixture;
    std::shared_ptr<std::chrono::steady_clock::time_point> steady =
        std::make_shared<std::chrono::steady_clock::time_point>(std::chrono::steady_clock::now());
    std::shared_ptr<std::time_t> wall = std::make_shared<std::time_t>(std::time(nullptr));
    std::vector<cams::VerifierEvent> events;
    cams::VerifierService service{fixture.layout, fixture.logger,
                                  [this](const cams::VerifierEvent& e) { events.push_back(e); },
                                  {[s = steady] { return *s; }, [w = wall] { return *w; }}};

    Bytes challenge()
    {
        return proto::parseChallengeReply(service.handle(proto::encodeChallengeRequest(), kPeer)).nonce;
    }

    proto::LoginReply login(const Bytes& cert, const Bytes& nonce, const Bytes& signature)
    {
        return proto::parseLoginReply(service.handle(proto::encodeLoginRequest({cert, nonce, signature}), kPeer));
    }

    // A correct login on a fresh nonce, signed by the card key.
    proto::LoginReply goodLogin()
    {
        const Bytes nonce = challenge();
        return login(fixture.material.certDer, nonce, sign(nonce));
    }

    Bytes sign(const Bytes& nonce) const { return standardSign(fixture.material.cardKey.get(), nonce); }

    std::string refusal(const std::string& line)
    {
        const proto::LoginReply reply = proto::parseLoginReply(service.handle(line, kPeer));
        CHECK(!reply.ok);
        return reply.reason;
    }
};

} // namespace

void addVerifierTests(Runner& runner)
{
    runner.add("verifier: challenge issues fresh 32-byte nonces", [] {
        VerifierHarness v;
        const std::string line = v.service.handle(R"({"v":1,"op":"challenge"})", kPeer);
        const proto::ChallengeReply reply = proto::parseChallengeReply(line);
        CHECK_EQ(reply.nonce.size(), 32);
        CHECK_EQ(reply.expiresIn, 60);
        CHECK(v.challenge() != reply.nonce);
        CHECK(v.events.empty()); // challenges are not login attempts
        CHECK(v.fixture.log().find("INFO verifier challenge peer=127.0.0.1:40000") != std::string::npos);
    });

    runner.add("verifier: successful login", [] {
        VerifierHarness v;
        const proto::LoginReply reply = v.goodLogin();
        CHECK(reply.ok);
        CHECK_EQ(reply.clinician.name, "Jane Doe");
        CHECK_EQ(reply.clinician.username, "jdoe");
        CHECK_EQ(reply.clinician.clinic, "CLINIC-DEMO-01");
        CHECK_EQ(reply.clinician.cardId, v.fixture.material.cardId);
        CHECK_EQ(v.events.size(), 1);
        CHECK(v.events[0].ok);
        CHECK_EQ(v.events[0].peer, kPeer);
        CHECK_EQ(v.events[0].clinician.username, "jdoe");
        CHECK(v.fixture.log().find("login peer=127.0.0.1:40000 OK cardId=" + v.fixture.material.cardId) !=
              std::string::npos);
    });

    runner.add("verifier: malformed requests", [] {
        VerifierHarness v;
        for (const char* line : {"not json", R"({"v":2,"op":"challenge"})", R"({"v":1,"op":"dance"})",
                                 R"({"v":1,"op":"login","nonce":"AAEC","cert":"AAEC"})",
                                 R"({"v":1,"op":"login","nonce":"AAEC","cert":"***","signature":"AAEC"})"}) {
            CHECK_EQ(v.refusal(line), "malformed");
        }
        CHECK_EQ(v.events.size(), 5);
        CHECK(!v.events[0].ok);
        CHECK_EQ(v.events[0].reason, "malformed");
        CHECK(v.fixture.log().find("refused reason=malformed") != std::string::npos);
    });

    runner.add("verifier: a malformed login still consumes its nonce", [] {
        VerifierHarness v;
        const Bytes nonce = v.challenge();
        // Replace the signature with text that is not base64: still a login with a valid nonce, but malformed.
        std::string line = proto::encodeLoginRequest({v.fixture.material.certDer, nonce, h("BBBB")});
        const std::string field = "\"signature\":\"";
        const std::size_t start = line.find(field) + field.size();
        line.replace(start, line.find('"', start) - start, "***");
        CHECK_EQ(v.refusal(line), "malformed");
        CHECK_EQ(v.login(v.fixture.material.certDer, nonce, v.sign(nonce)).reason, "unknown_nonce");
    });

    runner.add("verifier: unknown nonce", [] {
        VerifierHarness v;
        const Bytes nonce = cams::randomBytes(32);
        CHECK_EQ(v.login(v.fixture.material.certDer, nonce, v.sign(nonce)).reason, "unknown_nonce");
        CHECK_EQ(v.events.back().reason, "unknown_nonce");
    });

    runner.add("verifier: nonces are single-use after success and after failure", [] {
        VerifierHarness v;
        const Bytes nonce = v.challenge();
        CHECK(v.login(v.fixture.material.certDer, nonce, v.sign(nonce)).ok);
        CHECK_EQ(v.login(v.fixture.material.certDer, nonce, v.sign(nonce)).reason, "unknown_nonce");

        const Bytes second = v.challenge();
        CHECK_EQ(v.login(v.fixture.material.certDer, second, v.sign(h("00"))).reason, "bad_signature");
        CHECK_EQ(v.login(v.fixture.material.certDer, second, v.sign(second)).reason, "unknown_nonce");
    });

    runner.add("verifier: expired nonce", [] {
        VerifierHarness v;
        const Bytes fresh = v.challenge();
        *v.steady += std::chrono::seconds(59);
        CHECK(v.login(v.fixture.material.certDer, fresh, v.sign(fresh)).ok);

        const Bytes old = v.challenge();
        *v.steady += std::chrono::seconds(61);
        CHECK_EQ(v.login(v.fixture.material.certDer, old, v.sign(old)).reason, "expired_nonce");
        CHECK_EQ(v.login(v.fixture.material.certDer, old, v.sign(old)).reason, "unknown_nonce");
    });

    runner.add("verifier: certificate not trusted", [] {
        VerifierHarness v;
        const Bytes foreign = v.fixture.material.foreignCertDer;
        Bytes nonce = v.challenge();
        CHECK_EQ(v.login(foreign, nonce, v.sign(nonce)).reason, "cert_not_trusted");

        nonce = v.challenge();
        CHECK_EQ(v.login(h("3003020100"), nonce, v.sign(nonce)).reason, "cert_not_trusted");

        // A year and a bit later the card certificate has expired.
        *v.wall += 400LL * 24 * 3600;
        nonce = v.challenge();
        CHECK_EQ(v.login(v.fixture.material.certDer, nonce, v.sign(nonce)).reason, "cert_not_trusted");
        *v.wall -= 400LL * 24 * 3600;

        // No root on the Data Center.
        std::filesystem::remove(v.fixture.layout.rootCertFile());
        nonce = v.challenge();
        CHECK_EQ(v.login(v.fixture.material.certDer, nonce, v.sign(nonce)).reason, "cert_not_trusted");
        CHECK(v.fixture.log().find("refused reason=cert_not_trusted") != std::string::npos);
    });

    runner.add("verifier: unknown card", [] {
        VerifierHarness v;
        std::filesystem::remove(v.fixture.store.recordFile(v.fixture.material.cardId));
        CHECK_EQ(v.goodLogin().reason, "unknown_card");
        CHECK_EQ(v.events.back().clinician.cardId, v.fixture.material.cardId);
    });

    runner.add("verifier: card not active", [] {
        VerifierHarness v;
        for (const char* status : {"revoked", "superseded"}) {
            v.fixture.store.save(v.fixture.record(status));
            CHECK_EQ(v.goodLogin().reason, "card_not_active");
        }
        v.fixture.store.save(v.fixture.record("active"));
        CHECK(v.goodLogin().ok);
    });

    runner.add("verifier: bad signature", [] {
        VerifierHarness v;
        Bytes nonce = v.challenge();
        CHECK_EQ(v.login(v.fixture.material.certDer, nonce, standardSign(v.fixture.material.otherKey.get(), nonce)).reason,
                 "bad_signature");
        nonce = v.challenge();
        Bytes signature = v.sign(nonce);
        signature[10] ^= 0x01;
        CHECK_EQ(v.login(v.fixture.material.certDer, nonce, signature).reason, "bad_signature");
        nonce = v.challenge();
        CHECK_EQ(v.login(v.fixture.material.certDer, nonce, h("0102")).reason, "bad_signature");
    });

    runner.add("verifier: a corrupt record is an internal error, not a crash", [] {
        VerifierHarness v;
        cams::writeFile(v.fixture.store.recordFile(v.fixture.material.cardId), "{ not json");
        CHECK_EQ(v.goodLogin().reason, "internal_error");
    });
}

} // namespace cams_test
