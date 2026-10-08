#include "cams/card_status.h"

#include "cams/apdu.h"
#include "cams/error.h"
#include "cams/pcsc.h"

#include <format>

namespace cams {

std::string describePin(const PinStatus& pin)
{
    switch (pin.state) {
    case PinState::Verified: return "already verified";
    case PinState::Blocked: return "BLOCKED";
    case PinState::TriesLeft: return std::to_string(pin.triesLeft);
    }
    return "unknown";
}

void readPivStatus(PivCard& piv, CardStatus& status)
{
    piv.select();
    status.pin = piv.pinStatus();
    status.certificateDer = piv.readCertificate9A();
    status.certificate.reset();
    status.certificateProblem.clear();
    if (!status.certificateDer) return;
    try {
        status.certificate = summarizeCertificate(*status.certificateDer);
    } catch (const CryptoError& e) {
        status.certificateProblem = std::string("not a valid X.509 certificate: ") + e.what();
    }
}

CardStatus readCardStatus(const std::string& reader, Logger& logger)
{
    const pcsc::Context context;
    pcsc::Card card(context, reader);
    const pcsc::Transaction transaction(card);
    ApduChannel channel(card, [&logger](const std::string& line) { logger.debug("apdu", line); });
    PivCard piv(channel);

    CardStatus status;
    status.reader = reader;
    status.protocol = card.protocolName();
    status.atr = card.atr();
    readPivStatus(piv, status);

    const std::string certText = status.certificate ? "serial=" + status.certificate->serialHex
                                 : status.certificateDer ? std::string("unparseable")
                                                         : std::string("none");
    logger.info("status", std::format("reader=\"{}\" pinTries={} cert={}", reader, describePin(status.pin), certText));
    return status;
}

} // namespace cams
