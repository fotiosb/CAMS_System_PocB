#include "cams/apdu.h"

#include "cams/error.h"

#include <algorithm>
#include <format>

namespace cams {

namespace {

constexpr std::uint8_t kInsVerify = 0x20;
constexpr std::uint8_t kInsChangeReferenceData = 0x24;
constexpr std::uint8_t kInsGetResponse = 0xC0;
constexpr std::uint8_t kClaChaining = 0x10;
constexpr int kMaxGetResponseRounds = 300;

std::uint16_t leFromSw2(std::uint8_t sw2)
{
    return sw2 == 0 ? kLeMax : sw2;
}

} // namespace

Bytes encodeCommand(const Command& command, bool includeLe)
{
    if (command.data.size() > kMaxLc) {
        throw Error(std::format("APDU data of {} bytes needs command chaining", command.data.size()));
    }
    Bytes out{command.cla, command.ins, command.p1, command.p2};
    if (!command.data.empty()) {
        out.push_back(static_cast<std::uint8_t>(command.data.size()));
        out.insert(out.end(), command.data.begin(), command.data.end());
    }
    if (includeLe && command.le) {
        if (*command.le == 0 || *command.le > kLeMax) throw Error(std::format("invalid Le {}", *command.le));
        out.push_back(static_cast<std::uint8_t>(*command.le & 0xFF));
    }
    return out;
}

std::vector<Command> splitForChaining(const Command& command)
{
    if (command.data.size() <= kMaxLc) return {command};

    std::vector<Command> chunks;
    for (std::size_t offset = 0; offset < command.data.size(); offset += kMaxLc) {
        const std::size_t size = std::min(kMaxLc, command.data.size() - offset);
        const bool last = offset + size == command.data.size();
        const auto first = command.data.begin() + static_cast<std::ptrdiff_t>(offset);
        Command chunk{static_cast<std::uint8_t>(last ? command.cla : command.cla | kClaChaining),
                      command.ins,
                      command.p1,
                      command.p2,
                      Bytes(first, first + static_cast<std::ptrdiff_t>(size)),
                      last ? command.le : std::nullopt};
        chunks.push_back(std::move(chunk));
    }
    return chunks;
}

std::string describeExchange(const Command& command, const Response& response)
{
    std::string line = std::format("{:02X} {:02X} {:02X} {:02X} Lc={}", command.cla, command.ins, command.p1,
                                   command.p2, command.data.size());
    const bool secret = command.ins == kInsVerify || command.ins == kInsChangeReferenceData;
    if (secret && !command.data.empty()) line += " data=<redacted>";
    line += std::format(" -> SW {:04X}", response.sw);
    if (!response.data.empty()) line += std::format(" ({} bytes)", response.data.size());
    return line;
}

ApduChannel::ApduChannel(Transport& transport, ApduLogger logger)
    : transport_(transport), logger_(std::move(logger))
{
}

Response ApduChannel::transmit(const Command& command)
{
    const std::vector<Command> chunks = splitForChaining(command);
    for (std::size_t i = 0; i + 1 < chunks.size(); ++i) {
        Response r = exchange(chunks[i]);
        if (!r.ok()) return r;
    }
    return transmitSingle(chunks.back());
}

Response ApduChannel::transmitSingle(const Command& command)
{
    Response response = exchangeFixingLe(command);
    Bytes data = std::move(response.data);
    int rounds = 0;
    while (response.sw1() == 0x61) {
        if (++rounds > kMaxGetResponseRounds) throw Error("card keeps answering 61xx");
        const Command getResponse{0x00, kInsGetResponse, 0x00, 0x00, {}, leFromSw2(response.sw2())};
        response = exchangeFixingLe(getResponse);
        data.insert(data.end(), response.data.begin(), response.data.end());
    }
    response.data = std::move(data);
    return response;
}

Response ApduChannel::exchangeFixingLe(const Command& command)
{
    Response response = exchange(command);
    if (response.sw1() == 0x6C) {
        Command retry = command;
        retry.le = leFromSw2(response.sw2());
        response = exchange(retry);
    }
    return response;
}

Response ApduChannel::exchange(const Command& command)
{
    // On T=0, a case-4 command is sent without Le; the card answers 61xx.
    const bool includeLe = !(transport_.isT0() && !command.data.empty());
    const Bytes raw = transport_.transmitRaw(encodeCommand(command, includeLe));
    if (raw.size() < 2) throw Error("card response shorter than a status word");

    Response response;
    response.data.assign(raw.begin(), raw.end() - 2);
    response.sw = static_cast<std::uint16_t>((raw[raw.size() - 2] << 8) | raw[raw.size() - 1]);
    if (logger_) logger_(describeExchange(command, response));
    return response;
}

} // namespace cams
