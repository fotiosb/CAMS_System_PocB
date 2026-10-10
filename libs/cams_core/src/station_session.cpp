#include "cams/station_session.h"

#include "cams/proto.h"

#include <format>

namespace cams {

namespace {

constexpr char kComponent[] = "station";

using Kind = StationAction::Kind;

StationAction action(Kind kind, std::string text = {})
{
    return {kind, std::move(text), {}};
}

} // namespace

StationSession::StationSession(Logger& logger) : logger_(logger)
{
}

std::vector<StationAction> StationSession::start(const std::string& reader, bool cardPresent)
{
    reader_ = reader;
    cardPresent_ = cardPresent;
    removedDuringLogin_ = false;
    clinician_ = {};
    if (cardPresent) {
        state_ = StationState::AwaitRemoval;
        logger_.info(kComponent, std::format("watching reader=\"{}\"; a card is already present and must be "
                                             "removed and inserted again", reader_));
    } else {
        state_ = StationState::Waiting;
        logger_.info(kComponent, std::format("watching reader=\"{}\"", reader_));
    }
    return {};
}

std::vector<StationAction> StationSession::cardInserted()
{
    cardPresent_ = true;
    if (state_ != StationState::Waiting) return {};
    logger_.info(kComponent, std::format("card inserted reader=\"{}\"", reader_));
    state_ = StationState::PinEntry;
    return {action(Kind::OpenPinDialog)};
}

std::vector<StationAction> StationSession::cardRemoved()
{
    cardPresent_ = false;
    switch (state_) {
    case StationState::Waiting:
        return {};
    case StationState::AwaitRemoval:
        logger_.info(kComponent, std::format("card removed reader=\"{}\"", reader_));
        state_ = StationState::Waiting;
        return {};
    case StationState::PinEntry:
        logger_.info(kComponent, std::format("card removed during PIN entry reader=\"{}\"; no login attempted", reader_));
        state_ = StationState::Waiting;
        return {action(Kind::ClosePinDialog)};
    case StationState::LoggingIn:
        logger_.warn(kComponent, std::format("card removed during login reader=\"{}\"", reader_));
        removedDuringLogin_ = true;
        return {};
    case StationState::LoggedIn:
        logger_.info(kComponent, std::format("card removed reader=\"{}\"", reader_));
        return logout({});
    }
    return {};
}

std::vector<StationAction> StationSession::pinEntered(std::string_view address)
{
    if (state_ != StationState::PinEntry) return {};
    const std::optional<DatacenterAddress> parsed = parseDatacenterAddress(address);
    if (!parsed) {
        logger_.warn(kComponent, std::format("login not attempted reader=\"{}\": malformed Data Center address \"{}\"",
                                             reader_, address));
        state_ = cardPresent_ ? StationState::AwaitRemoval : StationState::Waiting;
        LoginResult result;
        result.reason = reason::kInvalidAddress;
        return {action(Kind::ShowFailure, loginFailureText(result))};
    }
    state_ = StationState::LoggingIn;
    removedDuringLogin_ = false;
    StationAction start = action(Kind::StartLogin);
    start.address = *parsed;
    return {start};
}

std::vector<StationAction> StationSession::pinCancelled()
{
    if (state_ != StationState::PinEntry) return {};
    logger_.info(kComponent, std::format("PIN entry cancelled reader=\"{}\"; no login attempted", reader_));
    state_ = cardPresent_ ? StationState::AwaitRemoval : StationState::Waiting;
    return {};
}

std::vector<StationAction> StationSession::loginFinished(const LoginResult& result)
{
    if (state_ != StationState::LoggingIn) return {};
    const StationState next = cardPresent_ ? StationState::AwaitRemoval : StationState::Waiting;
    if (!result.ok) {
        state_ = next;
        return {action(Kind::ShowFailure, loginFailureText(result))};
    }
    clinician_ = result.clinician;
    std::vector<StationAction> actions{action(Kind::ShowSuccess, result.clinician.name)};
    if (!removedDuringLogin_) {
        state_ = StationState::LoggedIn;
        return actions;
    }
    // The card left the reader while the login ran: the session ends at once.
    actions = logout(std::move(actions));
    state_ = next;
    return actions;
}

std::string StationSession::statusText() const
{
    switch (state_) {
    case StationState::Waiting: return "Insert your clinician card";
    case StationState::AwaitRemoval: return "Remove your card, then insert it again";
    case StationState::PinEntry: return "Enter your card PIN";
    case StationState::LoggingIn: return "Logging in…";
    case StationState::LoggedIn: return "Logged in: " + clinician_.name;
    }
    return {};
}

bool StationSession::settingsEditable() const noexcept
{
    return state_ == StationState::Waiting || state_ == StationState::AwaitRemoval;
}

std::vector<StationAction> StationSession::logout(std::vector<StationAction> actions)
{
    logger_.info(kComponent, std::format("logout reader=\"{}\" cardId={} username={} name=\"{}\" (card removed)",
                                         reader_, clinician_.cardId, clinician_.username, clinician_.name));
    clinician_ = {};
    state_ = StationState::Waiting;
    actions.push_back(action(Kind::ShowLoggedOut));
    return actions;
}

} // namespace cams
