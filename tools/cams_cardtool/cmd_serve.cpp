#include "args.h"
#include "commands.h"

#include "cams/paths.h"
#include "cams/proto.h"
#include "cams/verifier.h"
#include "cams/verifier_server.h"

#include <QCoreApplication>
#include <QMetaObject>

#include <windows.h>

#include <charconv>
#include <iostream>

namespace cardtool {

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

// Ctrl+C, Ctrl+Break or closing the console: stop the event loop. Runs on a system thread.
BOOL WINAPI onConsoleControl(DWORD)
{
    if (QCoreApplication* app = QCoreApplication::instance()) {
        QMetaObject::invokeMethod(app, &QCoreApplication::quit, Qt::QueuedConnection);
        return TRUE;
    }
    return FALSE;
}

void printEvent(const cams::VerifierEvent& event)
{
    std::cout << event.time << "  " << event.peer << "  ";
    if (event.ok) {
        std::cout << "OK       " << event.clinician.name << " (" << event.clinician.username << ")";
    } else {
        std::cout << "REFUSED  " << event.reason;
        if (!event.clinician.cardId.empty()) std::cout << "  card " << event.clinician.cardId;
    }
    std::cout << std::endl;
}

} // namespace

int runServe(const std::vector<std::string>& args, cams::Logger& logger)
{
    const Args parsed(args, {"--bind", "--port"}, {"--verbose"});
    logger.setEcho(parsed.flag("--verbose"));
    const std::string bind = parsed.value("--bind").value_or(cams::proto::kDefaultHost);
    const std::uint16_t port = parsed.value("--port") ? parsePort(*parsed.value("--port")) : cams::proto::kDefaultPort;

    int argc = 1;
    char name[] = "cams_cardtool";
    char* argv[] = {name, nullptr};
    QCoreApplication app(argc, argv);

    cams::VerifierService service(cams::DataLayout::standard(), logger, printEvent);
    cams::VerifierServer server(service, logger);
    server.listen(bind, port);
    SetConsoleCtrlHandler(onConsoleControl, TRUE);
    std::cout << "Verifier listening on " << server.endpoint() << ". Press Ctrl+C to stop." << std::endl;

    QCoreApplication::exec();

    SetConsoleCtrlHandler(onConsoleControl, FALSE);
    server.close();
    std::cout << "Verifier stopped." << std::endl;
    return 0;
}

} // namespace cardtool
