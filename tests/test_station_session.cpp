#include "testing.h"

#include "cams/log.h"
#include "cams/proto.h"
#include "cams/station_session.h"

#include <fstream>
#include <iterator>

namespace cams_test {

namespace {

using cams::StationAction;
using cams::StationState;
using Kind = StationAction::Kind;

const std::string kReader = "Lenovo USB Smartcard Keyboard 0";
constexpr char kAddress[] = "127.0.0.1:5050";

std::vector<Kind> kinds(const std::vector<StationAction>& actions)
{
    std::vector<Kind> result;
    for (const StationAction& action : actions) result.push_back(action.kind);
    return result;
}

cams::LoginResult success()
{
    cams::LoginResult result;
    result.ok = true;
    result.clinician = {"Dr Jane Example", "jexample", "CLINIC-DEMO-01", "ab12"};
    return result;
}

cams::LoginResult refused(const char* reason, std::optional<int> triesLeft = std::nullopt)
{
    cams::LoginResult result;
    result.reason = reason;
    result.triesLeft = triesLeft;
    return result;
}

std::string readAll(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// A session watching kReader with no card, logging into a temporary file.
struct Fixture {
    TempDir dir;
    cams::Logger logger{dir.path() / L"station.log"};
    cams::StationSession session{logger};

    Fixture() { session.start(kReader, false); }

    // Card inserted and PIN entered: the login is running.
    void loggingIn()
    {
        CHECK(kinds(session.cardInserted()) == std::vector<Kind>{Kind::OpenPinDialog});
        CHECK(kinds(session.pinEntered(kAddress)) == std::vector<Kind>{Kind::StartLogin});
        CHECK_EQ(session.state(), StationState::LoggingIn);
    }

    std::string log() const { return readAll(dir.path() / L"station.log"); }
};

} // namespace

void addStationSessionTests(Runner& runner)
{
    runner.add("station: no card at start waits for insertion", [] {
        Fixture f;
        CHECK_EQ(f.session.state(), StationState::Waiting);
        CHECK_EQ(f.session.statusText(), "Insert your clinician card");
        CHECK(f.session.settingsEditable());
    });

    runner.add("station: a card already present at start must be removed and inserted again", [] {
        Fixture f;
        CHECK(f.session.start(kReader, true).empty());
        CHECK_EQ(f.session.state(), StationState::AwaitRemoval);
        CHECK_EQ(f.session.statusText(), "Remove your card, then insert it again");
        CHECK(f.session.cardInserted().empty());
        CHECK(f.session.cardRemoved().empty());
        CHECK_EQ(f.session.state(), StationState::Waiting);
        CHECK(kinds(f.session.cardInserted()) == std::vector<Kind>{Kind::OpenPinDialog});
        CHECK_EQ(f.session.state(), StationState::PinEntry);
    });

    runner.add("station: OK starts the login against the address typed", [] {
        Fixture f;
        f.session.cardInserted();
        const std::vector<StationAction> actions = f.session.pinEntered(" 10.1.2.3:6000 ");
        CHECK_EQ(actions.size(), 1u);
        CHECK_EQ(actions[0].kind, Kind::StartLogin);
        CHECK_EQ(actions[0].address.host, "10.1.2.3");
        CHECK_EQ(actions[0].address.port, 6000);
        CHECK_EQ(f.session.statusText(), "Logging in…");
        CHECK(!f.session.settingsEditable());
    });

    runner.add("station: Cancel makes no attempt and needs the card reinserted", [] {
        Fixture f;
        f.session.cardInserted();
        CHECK(f.session.pinCancelled().empty());
        CHECK_EQ(f.session.state(), StationState::AwaitRemoval);
        CHECK(f.session.pinEntered(kAddress).empty());
        CHECK(f.session.cardInserted().empty());
        f.session.cardRemoved();
        CHECK(kinds(f.session.cardInserted()) == std::vector<Kind>{Kind::OpenPinDialog});
        CHECK(f.log().find("PIN entry cancelled") != std::string::npos);
    });

    runner.add("station: card removed during PIN entry closes the dialog without an attempt", [] {
        Fixture f;
        f.session.cardInserted();
        CHECK(kinds(f.session.cardRemoved()) == std::vector<Kind>{Kind::ClosePinDialog});
        CHECK_EQ(f.session.state(), StationState::Waiting);
        CHECK(f.session.pinCancelled().empty()); // the closing dialog reports a cancel; ignored
        CHECK(f.session.pinEntered(kAddress).empty());
        CHECK_EQ(f.session.state(), StationState::Waiting);
        CHECK(kinds(f.session.cardInserted()) == std::vector<Kind>{Kind::OpenPinDialog});
    });

    runner.add("station: malformed Data Center address fails without an attempt", [] {
        Fixture f;
        f.session.cardInserted();
        const std::vector<StationAction> actions = f.session.pinEntered("127.0.0.1");
        CHECK(kinds(actions) == std::vector<Kind>{Kind::ShowFailure});
        CHECK_EQ(actions[0].text, "The login could not be completed.");
        CHECK_EQ(f.session.state(), StationState::AwaitRemoval);
        CHECK(f.log().find("login not attempted") != std::string::npos);
    });

    runner.add("station: success shows the name and logs out when the card is removed", [] {
        Fixture f;
        f.loggingIn();
        const std::vector<StationAction> actions = f.session.loginFinished(success());
        CHECK(kinds(actions) == std::vector<Kind>{Kind::ShowSuccess});
        CHECK_EQ(actions[0].text, "Dr Jane Example");
        CHECK_EQ(f.session.state(), StationState::LoggedIn);
        CHECK_EQ(f.session.statusText(), "Logged in: Dr Jane Example");
        CHECK(!f.session.settingsEditable());
        CHECK(f.session.cardInserted().empty());

        CHECK(kinds(f.session.cardRemoved()) == std::vector<Kind>{Kind::ShowLoggedOut});
        CHECK_EQ(f.session.state(), StationState::Waiting);
        CHECK_EQ(f.session.statusText(), "Insert your clinician card");
        CHECK(f.log().find("logout reader=\"" + kReader + "\" cardId=ab12 username=jexample") != std::string::npos);
    });

    runner.add("station: failure shows the reason and needs the card reinserted", [] {
        Fixture f;
        f.loggingIn();
        const std::vector<StationAction> actions = f.session.loginFinished(refused(cams::reason::kWrongPin, 2));
        CHECK(kinds(actions) == std::vector<Kind>{Kind::ShowFailure});
        CHECK_EQ(actions[0].text, "Wrong PIN. 2 tries left.");
        CHECK_EQ(f.session.state(), StationState::AwaitRemoval);
        CHECK(f.session.cardInserted().empty()); // never re-prompts by itself
        CHECK(f.session.cardRemoved().empty());
        CHECK(kinds(f.session.cardInserted()) == std::vector<Kind>{Kind::OpenPinDialog});
    });

    runner.add("station: card removed during the login, then failure", [] {
        Fixture f;
        f.loggingIn();
        CHECK(f.session.cardRemoved().empty());
        CHECK_EQ(f.session.state(), StationState::LoggingIn);
        CHECK(kinds(f.session.loginFinished(refused(cams::reason::kCardError))) == std::vector<Kind>{Kind::ShowFailure});
        CHECK_EQ(f.session.state(), StationState::Waiting);
    });

    runner.add("station: card removed during the login, then success, logs out at once", [] {
        Fixture f;
        f.loggingIn();
        f.session.cardRemoved();
        CHECK(kinds(f.session.loginFinished(success())) ==
              (std::vector<Kind>{Kind::ShowSuccess, Kind::ShowLoggedOut}));
        CHECK_EQ(f.session.state(), StationState::Waiting);
        CHECK(f.log().find("logout") != std::string::npos);
    });

    runner.add("station: card removed and reinserted during the login needs another reinsertion", [] {
        Fixture f;
        f.loggingIn();
        f.session.cardRemoved();
        CHECK(f.session.cardInserted().empty());
        CHECK(kinds(f.session.loginFinished(success())) ==
              (std::vector<Kind>{Kind::ShowSuccess, Kind::ShowLoggedOut}));
        CHECK_EQ(f.session.state(), StationState::AwaitRemoval);
    });

    runner.add("station: events out of turn are ignored", [] {
        Fixture f;
        CHECK(f.session.loginFinished(success()).empty());
        CHECK(f.session.pinEntered(kAddress).empty());
        CHECK(f.session.pinCancelled().empty());
        CHECK(f.session.cardRemoved().empty());
        CHECK_EQ(f.session.state(), StationState::Waiting);
    });
}

} // namespace cams_test
