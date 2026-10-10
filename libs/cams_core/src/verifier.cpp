#include "cams/verifier.h"

#include "cams/crypto_key.h"
#include "cams/crypto_verify.h"
#include "cams/error.h"
#include "cams/pem.h"
#include "cams/random.h"
#include "cams/records.h"
#include "cams/root_store.h"

#include <algorithm>
#include <format>
#include <optional>
#include <span>

namespace cams {

namespace {

constexpr char kComponent[] = "verifier";

// Expired nonces are remembered this long, so a late login reports expired_nonce, not unknown_nonce.
constexpr std::chrono::minutes kExpiredGrace{10};

// The first bytes of a nonce, enough to match log lines.
std::string nonceTag(const Bytes& nonce)
{
    return toHex(std::span(nonce).first(std::min<std::size_t>(nonce.size(), 6)));
}

} // namespace

VerifierService::VerifierService(DataLayout layout, Logger& logger, VerifierEventFn onEvent, VerifierClock clock)
    : layout_(std::move(layout)), logger_(logger), onEvent_(std::move(onEvent)), clock_(std::move(clock))
{
}

std::string VerifierService::handle(std::string_view line, const std::string& peer)
{
    try {
        const proto::ParsedRequest request = proto::parseRequest(line);
        if (request.op == proto::Op::Challenge) return challenge(peer);
        return login(request, peer);
    } catch (const std::exception& e) {
        return refuse(peer, reason::kInternalError, e.what());
    }
}

std::string VerifierService::challenge(const std::string& peer)
{
    const Bytes nonce = randomBytes(proto::kNonceBytes);
    const auto now = steadyNow();
    {
        const std::lock_guard lock(mutex_);
        std::erase_if(nonces_, [&](const auto& entry) { return entry.second + kExpiredGrace < now; });
        nonces_[nonce] = now + std::chrono::seconds(proto::kNonceLifetimeSeconds);
    }
    logger_.info(kComponent, std::format("challenge peer={} nonce={}...", peer, nonceTag(nonce)));
    return proto::encodeChallengeReply({nonce, proto::kNonceLifetimeSeconds});
}

std::string VerifierService::login(const proto::ParsedRequest& request, const std::string& peer)
{
    // Any login attempt consumes its nonce, whatever the outcome.
    std::optional<NonceState> nonceState;
    if (request.op == proto::Op::Login && request.nonce) nonceState = consumeNonce(*request.nonce);

    if (!request.problem.empty()) return refuse(peer, reason::kMalformed, request.problem);
    if (nonceState == NonceState::Unknown) return refuse(peer, reason::kUnknownNonce, "nonce was never issued or already used");
    if (nonceState == NonceState::Expired) return refuse(peer, reason::kExpiredNonce, "nonce is older than 60 seconds");

    const proto::LoginRequest& login = request.login;
    ossl::X509Ptr cert;
    try {
        cert = certificateFromDer(login.certificate);
    } catch (const CryptoError& e) {
        return refuse(peer, reason::kCertNotTrusted, std::string("not an X.509 certificate: ") + e.what());
    }
    ossl::X509Ptr root;
    try {
        root = loadRootCertificate(layout_);
    } catch (const Error& e) {
        return refuse(peer, reason::kCertNotTrusted, e.what());
    }
    if (const auto problem = certificateProblem(root.get(), cert.get(), wallNow())) {
        return refuse(peer, reason::kCertNotTrusted, *problem);
    }

    const std::string cardId = cardIdFor(X509_get0_pubkey(cert.get()));
    const RecordStore store(layout_.cliniciansDir, layout_.certsDir);
    const std::optional<ClinicianRecord> record = store.load(cardId);
    if (!record) return refuse(peer, reason::kUnknownCard, "no clinician record", cardId);
    if (record->status != kStatusActive) {
        return refuse(peer, reason::kCardNotActive, "record status is \"" + record->status + "\"", cardId);
    }
    if (!signatureValid(cert.get(), login.nonce, login.signature)) {
        return refuse(peer, reason::kBadSignature, "signature does not verify with the certificate's key", cardId);
    }

    VerifierEvent event;
    event.time = isoUtcNow();
    event.peer = peer;
    event.ok = true;
    event.clinician = {record->name, record->username, record->clinic, cardId};
    logger_.info(kComponent, std::format("login peer={} OK cardId={} username={} name=\"{}\"", peer, cardId,
                                         record->username, record->name));
    if (onEvent_) onEvent_(event);
    return proto::encodeLoginReply({true, event.clinician, {}});
}

VerifierService::NonceState VerifierService::consumeNonce(const Bytes& nonce)
{
    const std::lock_guard lock(mutex_);
    const auto it = nonces_.find(nonce);
    if (it == nonces_.end()) return NonceState::Unknown;
    const bool expired = it->second < steadyNow();
    nonces_.erase(it);
    return expired ? NonceState::Expired : NonceState::Valid;
}

std::string VerifierService::refuse(const std::string& peer, const char* reason, const std::string& detail,
                                    const std::string& cardId)
{
    logger_.warn(kComponent, std::format("login peer={} refused reason={}{} ({})", peer, reason,
                                         cardId.empty() ? std::string() : " cardId=" + cardId, detail));
    VerifierEvent event;
    event.time = isoUtcNow();
    event.peer = peer;
    event.reason = reason;
    event.clinician.cardId = cardId;
    if (onEvent_) onEvent_(event);
    return proto::encodeRefusal(reason);
}

std::chrono::steady_clock::time_point VerifierService::steadyNow() const
{
    return clock_.steady ? clock_.steady() : std::chrono::steady_clock::now();
}

std::time_t VerifierService::wallNow() const
{
    return clock_.wall ? clock_.wall() : std::time(nullptr);
}

} // namespace cams
