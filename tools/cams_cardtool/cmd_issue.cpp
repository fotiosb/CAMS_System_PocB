#include "args.h"
#include "commands.h"

#include "cams/issuance.h"
#include "cams/pcsc.h"
#include "cams/text.h"

#include <iostream>

namespace cardtool {

namespace {

constexpr char kFactoryPin[] = "123456";

std::string required(const Args& args, const std::string& name)
{
    const std::optional<std::string> value = args.value(name);
    if (!value) throw UsageError("issue needs " + name);
    return *value;
}

} // namespace

int runIssue(const std::vector<std::string>& args, cams::Logger& logger)
{
    const Args parsed(args, {"--reader", "--name", "--username", "--password", "--pin", "--current-pin", "--clinic"},
                      {"--replace", "--verbose"});
    logger.setEcho(parsed.flag("--verbose"));

    cams::IssueRequest request;
    request.name = required(parsed, "--name");
    request.username = required(parsed, "--username");
    request.password = required(parsed, "--password");
    request.newPin = required(parsed, "--pin");
    request.currentPin = parsed.value("--current-pin").value_or(kFactoryPin);
    request.clinic = parsed.value("--clinic").value_or(cams::kDefaultClinic);
    request.replace = parsed.flag("--replace");
    {
        const cams::pcsc::Context context;
        request.reader = cams::selectReader(context.listReaders(), parsed.value("--reader"));
    }

    const cams::IssuanceService service(cams::DataLayout::standard(), logger);
    const cams::IssueResult result =
        service.issue(request, [](const std::string& step) { std::cout << "  " << step << "\n" << std::flush; });

    std::cout << "Card issued\n"
              << "  Card ID:     " << result.cardId << "\n"
              << "  Subject:     " << result.subject << "\n"
              << "  Serial:      " << result.serialHex << "\n"
              << "  Valid:       " << result.notBefore << " to " << result.notAfter << "\n"
              << "  Certificate: " << cams::pathText(result.certificateFile) << "\n"
              << "  Record:      " << cams::pathText(result.recordFile) << "\n";
    if (result.supersededCardId) std::cout << "  Superseded:  " << *result.supersededCardId << "\n";
    return 0;
}

} // namespace cardtool
