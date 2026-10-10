#pragma once

#include "cams/log.h"
#include "cams/station.h"
#include "cams/station_text.h"

#include <string>
#include <string_view>
#include <vector>

namespace cams {

// Something the clinician login window must do.
struct StationAction {
    enum class Kind {
        OpenPinDialog,
        ClosePinDialog, // without an attempt
        StartLogin,     // run LoginService against `address` with the PIN just entered
        ShowSuccess,    // "Successfully logged in"; `text` is the clinician's name
        ShowFailure,    // "Failed login Attempt"; `text` is the plain-language reason
        ShowLoggedOut,  // "Clinician logged out"
    };

    Kind kind;
    std::string text;
    DatacenterAddress address;
};

enum class StationState {
    Waiting,      // no card: "Insert your clinician card"
    AwaitRemoval, // a card that must be removed and inserted again before the next attempt
    PinEntry,     // the PIN dialog is open
    LoggingIn,    // LoginService is running
    LoggedIn,
};

// The clinician station's login flow (M5): card insertion and removal, the PIN dialog, the login and
// the logout. A login starts only on a fresh insertion, so nothing ever re-prompts for the PIN by itself.
// Logs the station's own events (the login attempt itself is logged by LoginService). GUI thread only.
class StationSession {
public:
    explicit StationSession(Logger& logger);

    // Watching `reader` starts (window opened, reader changed). A card already present must be reinserted.
    std::vector<StationAction> start(const std::string& reader, bool cardPresent);

    std::vector<StationAction> cardInserted();
    std::vector<StationAction> cardRemoved();
    // OK in the PIN dialog; `address` is the Data Center address field as typed.
    std::vector<StationAction> pinEntered(std::string_view address);
    std::vector<StationAction> pinCancelled();
    std::vector<StationAction> loginFinished(const LoginResult& result);

    StationState state() const noexcept { return state_; }
    // The window's status line.
    std::string statusText() const;
    // Whether the reader and the Data Center address may be changed now.
    bool settingsEditable() const noexcept;

private:
    std::vector<StationAction> logout(std::vector<StationAction> actions);

    Logger& logger_;
    std::string reader_;
    StationState state_ = StationState::Waiting;
    bool cardPresent_ = false;
    bool removedDuringLogin_ = false;
    proto::Clinician clinician_; // LoggedIn
};

} // namespace cams
