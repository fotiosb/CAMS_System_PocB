#include "args.h"
#include "commands.h"

#include "cams/pcsc.h"
#include "cams/piv.h"
#include "cams/station.h"

#include <QCoreApplication>

#include <charconv>
#include <iostream>

namespace station_cli {

namespace {

std::uint16_t parsePort(const std::string& text)
{
    unsigned value = 0;
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (ec != std::errc() || end != text.data() + text.size() || value == 0 || value > 65535) {
        throw UsageError("--port must be a number from 1 to 65535");
    }
    return static_cast<std::uint16_t>(value);
}

} // namespace

int runLogin(const std::vector<std::string>& args, cams::Logger& logger)
{
    const Args parsed(args, {"--reader", "--pin", "--host", "--port"}, {"--verbose"});
    logger.setEcho(parsed.flag("--verbose"));
    const std::optional<std::string> pin = parsed.value("--pin");
    if (!pin) throw UsageError("login needs --pin");
    try {
        cams::padPin(*pin); // rejects a malformed PIN before touching the card
    } catch (const cams::Error& e) {
        throw UsageError(e.what());
    }

    cams::LoginParams params;
    params.pin = *pin;
    if (const auto host = parsed.value("--host")) params.host = *host;
    if (const auto port = parsed.value("--port")) params.port = parsePort(*port);
    {
        const cams::pcsc::Context context;
        params.reader = cams::findReader(context.listReaders(), parsed.value("--reader"));
    }

    // Qt networking expects an application object.
    int argc = 1;
    char name[] = "cams_station_cli";
    char* argv[] = {name, nullptr};
    const QCoreApplication app(argc, argv);

    const cams::LoginResult result = cams::LoginService(logger).login(params);
    if (result.ok) {
        std::cout << "Login OK\n"
                  << "Name:     " << result.clinician.name << "\n"
                  << "Username: " << result.clinician.username << "\n"
                  << "Clinic:   " << result.clinician.clinic << "\n"
                  << "Card ID:  " << result.clinician.cardId << "\n";
        return 0;
    }
    std::cout << "Login FAILED: " << result.reason;
    if (result.triesLeft) std::cout << ", " << *result.triesLeft << " tries left";
    std::cout << " (" << result.detail << ")\n";
    return 1;
}

} // namespace station_cli
