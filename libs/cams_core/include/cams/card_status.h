#pragma once

#include "cams/bytes.h"
#include "cams/log.h"
#include "cams/piv.h"
#include "cams/x509_info.h"

#include <optional>
#include <string>

namespace cams {

// What a card shows without a PIN: PIN tries and the slot 9A certificate.
struct CardStatus {
    std::string reader;   // set by readCardStatus(reader, logger)
    std::string protocol; // "T=0" / "T=1", likewise
    Bytes atr;            // likewise
    PinStatus pin;
    std::optional<Bytes> certificateDer;     // nullopt: no certificate in 9A
    std::optional<CertSummary> certificate;  // set when certificateDer is a valid X.509 certificate
    std::string certificateProblem;          // set when certificateDer is not
};

// "already verified", "BLOCKED" or the number of tries left.
std::string describePin(const PinStatus& pin);

// SELECT, PIN tries query (no PIN is sent) and GET DATA 9A, inside the caller's transaction.
// Fills the pin and certificate fields. Card refusals throw cams::CardError.
void readPivStatus(PivCard& piv, CardStatus& status);

// Connects to `reader` (exact PC/SC name), runs readPivStatus in one transaction and logs a summary.
CardStatus readCardStatus(const std::string& reader, Logger& logger);

} // namespace cams
