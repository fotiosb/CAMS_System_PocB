#include "args.h"
#include "commands.h"

#include "cams/log.h"
#include "cams/paths.h"
#include "cams/text.h"

#include <iostream>
#include <string>
#include <vector>

namespace {

void printUsage(std::ostream& out)
{
    out << "usage: cams_station_cli <command> [options]\n"
           "\n"
           "commands:\n"
           "  readers                 list readers and whether each holds a card\n"
           "  login --reader R --pin PIN [--host 127.0.0.1] [--port 5050]\n"
           "                          log in with the card and its PIN through the Data Center\n"
           "\n"
           "options:\n"
           "  --reader R              case-insensitive substring of the reader name; may be omitted\n"
           "                          when exactly one reader holds a card\n"
           "  --verbose               echo the log (including APDUs, PINs redacted) to stderr\n";
}

} // namespace

int wmain(int argc, wchar_t* argv[])
{
    std::vector<std::string> args;
    for (int i = 1; i < argc; ++i) args.push_back(cams::toUtf8(argv[i]));

    if (args.empty() || args[0] == "help" || args[0] == "--help" || args[0] == "-h") {
        printUsage(args.empty() ? std::cerr : std::cout);
        return args.empty() ? 2 : 0;
    }

    cams::Logger logger(cams::paths::stationLogFile());
    const std::string command = args[0];
    args.erase(args.begin());

    try {
        if (command == "readers") return station_cli::runReaders(args, logger);
        if (command == "login") return station_cli::runLogin(args, logger);
        throw station_cli::UsageError("unknown command '" + command + "'");
    } catch (const station_cli::UsageError& e) {
        std::cerr << "error: " << e.what() << "\n\n";
        printUsage(std::cerr);
        return 2;
    } catch (const std::exception& e) {
        logger.setEcho(false);
        logger.error("station", command + " failed: " + e.what());
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
}
