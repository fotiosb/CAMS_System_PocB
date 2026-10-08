#include "args.h"
#include "commands.h"

#include "cams/paths.h"
#include "cams/root_store.h"
#include "cams/text.h"
#include "cams/x509_info.h"

#include <iostream>

namespace cardtool {

int runRootInit(const std::vector<std::string>& args, cams::Logger& logger)
{
    const Args parsed(args, {}, {"--force", "--verbose"});
    logger.setEcho(parsed.flag("--verbose"));
    const bool force = parsed.flag("--force");

    const cams::DataLayout layout = cams::DataLayout::standard();
    const bool replacing = cams::rootExists(layout);
    std::cout << "Generating RSA-3072 root key...\n";
    const cams::RootCa root = cams::createRoot(layout, force);
    const cams::CertSummary summary = cams::summarizeCertificate(root.cert.get());

    std::cout << "Root created" << (replacing ? " (previous root replaced)" : "") << "\n"
              << "  Subject:     " << summary.subject << "\n"
              << "  Serial:      " << summary.serialHex << "\n"
              << "  Valid:       " << summary.notBefore << " to " << summary.notAfter << "\n"
              << "  Key:         " << cams::pathText(layout.rootKeyFile()) << "\n"
              << "  Certificate: " << cams::pathText(layout.rootCertFile()) << "\n"
              << "  Backup:      " << cams::pathText(layout.backupRootDir) << "\n";
    logger.info("cardtool", std::string("rootinit created root serial=") + summary.serialHex +
                                (replacing ? " (replaced previous root, --force)" : ""));
    return 0;
}

} // namespace cardtool
