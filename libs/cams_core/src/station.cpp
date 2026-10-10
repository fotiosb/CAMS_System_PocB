#include "cams/station.h"

#include "datacenter_client.h"

#include "cams/crypto_hash.h"
#include "cams/error.h"
#include "cams/pcsc.h"
#include "cams/piv.h"

#include <format>

namespace cams {

namespace {

constexpr char kComponent[] = "station";

LoginResult failure(const char* reason, std::string detail)
{
    LoginResult result;
    result.reason = reason;
    result.detail = std::move(detail);
    return result;
}

bool pinWellFormed(const std::string& pin)
{
    try {
        padPin(pin);
        return true;
    } catch (const Error&) {
        return false;
    }
}

} // namespace

LoginService::LoginService(Logger& logger) : logger_(logger)
{
}

LoginResult LoginService::login(const LoginParams& params) const
{
    logger_.info(kComponent, std::format("login attempt reader=\"{}\" datacenter={}:{}", params.reader, params.host,
                                         params.port));
    if (!pinWellFormed(params.pin)) {
        return logged(params, failure(reason::kInvalidPin, "the PIN must be 6 to 8 digits; nothing was sent to the card"));
    }
    try {
        return logged(params, connectAndRun(params));
    } catch (const std::exception& e) {
        return logged(params, failure(reason::kCardError, e.what()));
    }
}

LoginResult LoginService::loginWithTransport(Transport& card, const LoginParams& params) const
{
    logger_.info(kComponent, std::format("login attempt reader=\"{}\" datacenter={}:{}", params.reader, params.host,
                                         params.port));
    if (!pinWellFormed(params.pin)) {
        return logged(params, failure(reason::kInvalidPin, "the PIN must be 6 to 8 digits; nothing was sent to the card"));
    }
    try {
        return logged(params, run(card, params));
    } catch (const std::exception& e) {
        return logged(params, failure(reason::kCardError, e.what()));
    }
}

LoginResult LoginService::connectAndRun(const LoginParams& params) const
{
    // 1. Reader and card.
    const pcsc::Context context;
    std::optional<pcsc::Card> card;
    try {
        card.emplace(context, params.reader);
    } catch (const pcsc::PcscError& e) {
        if (e.rc() == SCARD_E_NO_SMARTCARD || e.rc() == SCARD_W_REMOVED_CARD) {
            return failure(reason::kNoCard, "no card in reader \"" + params.reader + "\"");
        }
        throw;
    }
    // 2. Transaction; it ends when this function returns.
    const pcsc::Transaction transaction(*card);
    return run(*card, params);
}

LoginResult LoginService::run(Transport& card, const LoginParams& params) const
{
    ApduChannel channel(card, [this](const std::string& line) { logger_.debug("apdu", line); });
    PivCard piv(channel);
    try {
        // 2. SELECT.
        piv.select();

        // 3. Certificate.
        const std::optional<Bytes> certificate = piv.readCertificate9A();
        if (!certificate) return failure(reason::kNoCertificate, "no certificate in slot 9A: the card has not been issued");

        // 4. Challenge from the Data Center.
        std::optional<DatacenterClient> datacenter;
        proto::ChallengeReply challenge;
        try {
            datacenter.emplace(params.host, params.port, params.timeout);
            challenge = proto::parseChallengeReply(datacenter->exchange(proto::encodeChallengeRequest()));
        } catch (const Error& e) {
            return failure(reason::kDatacenterUnreachable, e.what());
        }

        // 5. PIN, once.
        try {
            piv.verifyPin(params.pin);
        } catch (const CardError& e) {
            if ((e.sw() & 0xFFF0) == 0x63C0) {
                LoginResult result = failure(reason::kWrongPin, e.what());
                result.triesLeft = e.sw() & 0x0F;
                return result;
            }
            if (e.sw() == 0x6983) return failure(reason::kPinBlocked, e.what());
            throw;
        }

        // 6. Signature over the nonce, then the login request.
        const Bytes signature = piv.sign9A(buildEmSha256(challenge.nonce));
        proto::LoginReply reply;
        try {
            reply = proto::parseLoginReply(
                datacenter->exchange(proto::encodeLoginRequest({*certificate, challenge.nonce, signature})));
        } catch (const Error& e) {
            return failure(reason::kDatacenterUnreachable, e.what());
        }

        // 7. The verifier's verdict.
        if (!reply.ok) return failure(reply.reason.c_str(), "the Data Center refused the login: " + reply.reason);
        LoginResult result;
        result.ok = true;
        result.clinician = reply.clinician;
        result.detail = "logged in";
        return result;
    } catch (const pcsc::PcscError& e) {
        if (e.rc() == SCARD_W_REMOVED_CARD || e.rc() == SCARD_E_NO_SMARTCARD) {
            return failure(reason::kNoCard, std::string("the card was removed: ") + e.what());
        }
        return failure(reason::kCardError, e.what());
    } catch (const Error& e) {
        return failure(reason::kCardError, e.what());
    }
}

LoginResult LoginService::logged(const LoginParams& params, LoginResult result) const
{
    if (result.ok) {
        logger_.info(kComponent, std::format("login OK reader=\"{}\" cardId={} username={} name=\"{}\"", params.reader,
                                             result.clinician.cardId, result.clinician.username, result.clinician.name));
    } else {
        const std::string tries = result.triesLeft ? std::format(" triesLeft={}", *result.triesLeft) : std::string();
        logger_.warn(kComponent, std::format("login failed reader=\"{}\" reason={}{} ({})", params.reader, result.reason,
                                             tries, result.detail));
    }
    return result;
}

} // namespace cams
