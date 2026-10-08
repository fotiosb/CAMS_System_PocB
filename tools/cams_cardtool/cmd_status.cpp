#include "args.h"
#include "commands.h"

#include "cams/card_status.h"
#include "cams/pcsc.h"

#include <iostream>

namespace cardtool {

int runStatus(const std::vector<std::string>& args, cams::Logger& logger)
{
    const Args parsed(args, {"--reader"}, {"--verbose"});
    logger.setEcho(parsed.flag("--verbose"));

    std::string reader;
    {
        const cams::pcsc::Context context;
        reader = cams::selectReader(context.listReaders(), parsed.value("--reader"));
    }
    const cams::CardStatus status = cams::readCardStatus(reader, logger);

    std::cout << "Reader:          " << reader << "\n"
              << "Protocol:        " << status.protocol << "\n"
              << "ATR:             " << cams::toHex(status.atr, " ") << "\n"
              << "PIV applet:      selected\n"
              << "PIN tries left:  " << cams::describePin(status.pin) << "\n";

    if (!status.certificateDer) {
        std::cout << "9A certificate:  none\n";
    } else if (status.certificate) {
        std::cout << "9A certificate:  present (" << status.certificateDer->size() << " bytes)\n"
                  << "  Subject:       " << status.certificate->subject << "\n"
                  << "  Serial:        " << status.certificate->serialHex << "\n";
    } else {
        std::cout << "9A certificate:  present (" << status.certificateDer->size()
                  << " bytes) but " << status.certificateProblem << "\n";
    }
    return 0;
}

} // namespace cardtool
