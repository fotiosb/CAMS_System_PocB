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
           "  rootinit [--force]      create the root key and certificate in C:\\CAMS\\root\n"
           "  issue --reader R --name \"<full name>\" --username U --password P --pin NEW\n"
           "        [--current-pin 123456] [--clinic CLINIC-DEMO-01] [--replace]\n"
           "                          generate a key on the card, certify it, change the PIN, record it\n"
           "  selftest --reader R --pin PIN\n"
           "                          check the card certificate and a fresh signature; PASS or FAIL\n"
           "  serve [--bind 127.0.0.1] [--port 5050]\n"
           "                          run the login verifier until Ctrl+C\n"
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

    cams::Logger logger(cams::paths::logFile());
    const std::string command = args[0];
    args.erase(args.begin());

    try {
        if (command == "readers") return cardtool::runReaders(args, logger);
        if (command == "status") return cardtool::runStatus(args, logger);
        if (command == "rootinit") return cardtool::runRootInit(args, logger);
        if (command == "issue") return cardtool::runIssue(args, logger);
        if (command == "selftest") return cardtool::runSelfTest(args, logger);
        if (command == "serve") return cardtool::runServe(args, logger);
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
