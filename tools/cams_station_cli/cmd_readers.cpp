#include "args.h"
#include "commands.h"

#include "cams/pcsc.h"

#include <iostream>

namespace station_cli {

int runReaders(const std::vector<std::string>& args, cams::Logger& logger)
{
    const Args parsed(args, {}, {"--verbose"});
    logger.setEcho(parsed.flag("--verbose"));

    const cams::pcsc::Context context;
    const std::vector<cams::ReaderInfo> readers = context.listReaders();
    if (readers.empty()) {
        std::cout << "No smart card readers found.\n";
        return 0;
    }
    for (std::size_t i = 0; i < readers.size(); ++i) {
        std::cout << "[" << i << "] " << readers[i].name << "  ("
                  << (readers[i].cardPresent ? "card present" : "no card") << ")\n";
    }
    return 0;
}

} // namespace station_cli
