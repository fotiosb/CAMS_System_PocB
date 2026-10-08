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
    out << "usage: cams_cardtool <command> [options]\n"
           "\n"
           "commands:\n"
           "  readers                 list readers and whether each holds a card\n"
           "  status [--reader R]     PIV applet, PIN tries left and the 9A certificate\n"
           "\n"
           "options:\n"
           "  --reader R              case-insensitive substring of the reader name\n"
           "  --verbose               echo the log (including APDUs) to stderr\n";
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

    cams::Logger logger(cams::paths::logFile());
    const std::string command = args[0];
    args.erase(args.begin());

    try {
        if (command == "readers") return cardtool::runReaders(args, logger);
        if (command == "status") return cardtool::runStatus(args, logger);
        throw cardtool::UsageError("unknown command '" + command + "'");
    } catch (const cardtool::UsageError& e) {
        std::cerr << "error: " << e.what() << "\n\n";
        printUsage(std::cerr);
        return 2;
    } catch (const std::exception& e) {
        logger.setEcho(false);
        logger.error("cardtool", command + " failed: " + e.what());
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
}
