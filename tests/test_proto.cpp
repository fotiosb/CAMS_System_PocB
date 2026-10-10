#include "fake_card.h"
#include "testing.h"

#include "cams/error.h"
#include "cams/proto.h"

#include <string>

namespace cams_test {

using cams::Bytes;
namespace proto = cams::proto;

void addProtoTests(Runner& runner)
{
    runner.add("proto: challenge request and reply round trip", [] {
        const proto::ParsedRequest request = proto::parseRequest(proto::encodeChallengeRequest());
        CHECK(request.op == proto::Op::Challenge);
        CHECK(request.problem.empty());
        CHECK(proto::parseRequest(R"({"v":1,"op":"challenge"})").op == proto::Op::Challenge);

        const std::string line = proto::encodeChallengeReply({sequence(32), 60});
        CHECK(line.find('\n') == std::string::npos);
        CHECK(line.find(R"("v":1)") != std::string::npos);
        CHECK(line.find(R"("ok":true)") != std::string::npos);
        CHECK(line.find(R"("expiresIn":60)") != std::string::npos);
        const proto::ChallengeReply reply = proto::parseChallengeReply(line);
        CHECK_EQ(reply.nonce, sequence(32));
        CHECK_EQ(reply.expiresIn, 60);
    });

    runner.add("proto: challenge reply must carry a 32-byte nonce and ok", [] {
        CHECK_THROWS(proto::parseChallengeReply(proto::encodeChallengeReply({sequence(31), 60})), cams::Error);
        CHECK_THROWS(proto::parseChallengeReply(proto::encodeRefusal("malformed")), cams::Error);
        CHECK_THROWS(proto::parseChallengeReply("garbage"), cams::Error);
        CHECK_THROWS(proto::parseChallengeReply(R"({"v":2,"ok":true})"), cams::Error);
    });

    runner.add("proto: login request round trip", [] {
        const proto::LoginRequest sent{sequence(300), sequence(32), h("AABBCC")};
        const proto::ParsedRequest parsed = proto::parseRequest(proto::encodeLoginRequest(sent));
        CHECK(parsed.op == proto::Op::Login);
        CHECK(parsed.problem.empty());
        CHECK_EQ(parsed.login.certificate, sent.certificate);
        CHECK_EQ(parsed.login.nonce, sent.nonce);
        CHECK_EQ(parsed.login.signature, sent.signature);
        CHECK(parsed.nonce.has_value());
    });

    runner.add("proto: malformed requests", [] {
        for (const char* line : {"", "not json", "[1,2]", R"({"op":"challenge"})", R"({"v":2,"op":"challenge"})",
                                 R"({"v":"1","op":"challenge"})", R"({"v":1})", R"({"v":1,"op":"dance"})"}) {
            const proto::ParsedRequest parsed = proto::parseRequest(line);
            CHECK(!parsed.problem.empty());
            CHECK(!parsed.op.has_value());
        }
        // A login with a usable nonce but another field missing or not base64: the nonce is still reported.
        const proto::ParsedRequest missing = proto::parseRequest(R"({"v":1,"op":"login","nonce":"AAEC","cert":"AAEC"})");
        CHECK(missing.op == proto::Op::Login);
        CHECK(!missing.problem.empty());
        CHECK(missing.nonce.has_value());
        CHECK_EQ(*missing.nonce, h("000102"));
        const proto::ParsedRequest badBase64 =
            proto::parseRequest(R"({"v":1,"op":"login","nonce":"AAEC","cert":"@@@","signature":"AAEC"})");
        CHECK(!badBase64.problem.empty());
        CHECK(badBase64.nonce.has_value());
        const proto::ParsedRequest badNonce =
            proto::parseRequest(R"({"v":1,"op":"login","nonce":"!!","cert":"AAEC","signature":"AAEC"})");
        CHECK(!badNonce.problem.empty());
        CHECK(!badNonce.nonce.has_value());
        const proto::ParsedRequest empty =
            proto::parseRequest(R"({"v":1,"op":"login","nonce":"AAEC","cert":"","signature":"AAEC"})");
        CHECK(!empty.problem.empty());
    });

    runner.add("proto: login replies", [] {
        const proto::Clinician clinician{"Ελένη Doe", "edoe", "CLINIC-DEMO-01", std::string(64, 'a')};
        const proto::LoginReply ok = proto::parseLoginReply(proto::encodeLoginReply({true, clinician, {}}));
        CHECK(ok.ok);
        CHECK_EQ(ok.clinician.name, clinician.name);
        CHECK_EQ(ok.clinician.username, "edoe");
        CHECK_EQ(ok.clinician.clinic, "CLINIC-DEMO-01");
        CHECK_EQ(ok.clinician.cardId, clinician.cardId);

        const std::string refusal = proto::encodeRefusal("card_not_active");
        CHECK(refusal.find(R"("ok":false)") != std::string::npos);
        CHECK(refusal.find(R"("v":1)") != std::string::npos);
        const proto::LoginReply refused = proto::parseLoginReply(refusal);
        CHECK(!refused.ok);
        CHECK_EQ(refused.reason, "card_not_active");

        CHECK_THROWS(proto::parseLoginReply(R"({"v":1,"ok":true,"name":"x"})"), cams::Error);
        CHECK_THROWS(proto::parseLoginReply(R"({"v":1,"ok":false})"), cams::Error);
    });

    runner.add("proto: line reader", [] {
        proto::LineReader reader;
        reader.append("a\nb\r");
        CHECK_EQ(*reader.next(), "a");
        CHECK(!reader.next().has_value());
        reader.append("\nc");
        CHECK_EQ(*reader.next(), "b");
        CHECK(!reader.next().has_value());
        reader.append("\n\n");
        CHECK_EQ(*reader.next(), "c");
        CHECK_EQ(*reader.next(), "");
        CHECK(!reader.overflow());

        proto::LineReader full;
        full.append(std::string(proto::kMaxLineBytes, 'x') + "\n");
        CHECK_EQ(full.next()->size(), proto::kMaxLineBytes);

        proto::LineReader partial;
        partial.append(std::string(proto::kMaxLineBytes + 1, 'x'));
        CHECK(!partial.next().has_value());
        CHECK(partial.overflow());

        proto::LineReader complete;
        complete.append(std::string(proto::kMaxLineBytes + 1, 'x') + "\nnext\n");
        CHECK(!complete.next().has_value());
        CHECK(complete.overflow());
        CHECK(!complete.next().has_value());
    });
}

} // namespace cams_test
