#pragma once

#include "cams/error.h"
#include "cams/log.h"
#include "cams/paths.h"
#include "cams/records.h"

#include <filesystem>
#include <functional>
#include <optional>
#include <string>

namespace cams {

struct IssueRequest {
    std::string reader; // exact PC/SC reader name
    std::string name;
    std::string username;
    std::string password;
    std::string clinic = kDefaultClinic;
    std::string currentPin;
    std::string newPin;
    bool replace = false; // supersede an active record with the same username
};

struct IssueResult {
    std::string cardId;
    std::string subject;
    std::string serialHex;
    std::string notBefore;
    std::string notAfter;
    std::filesystem::path certificateFile;
    std::filesystem::path recordFile;
    std::optional<std::string> supersededCardId;
};

// A failure after the card was (possibly) changed. The message ends with what is now on the card.
class IssuanceError : public Error {
public:
    using Error::Error;
};

// Called with a one-line description as each step starts.
using ProgressFn = std::function<void(const std::string& step)>;

// Issues one clinician card in a single PC/SC transaction (section 11).
class IssuanceService {
public:
    IssuanceService(DataLayout layout, Logger& logger);

    // Throws cams::Error (nothing changed on the card), cams::CardError (card refused a command
    // before any change) or cams::IssuanceError (the message states the card's state).
    IssueResult issue(const IssueRequest& request, const ProgressFn& progress = {}) const;

private:
    DataLayout layout_;
    Logger& logger_;
};

} // namespace cams
