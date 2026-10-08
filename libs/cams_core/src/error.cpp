#include "cams/error.h"

#include <format>

namespace cams {

namespace {

const char* swMeaning(std::uint16_t sw)
{
    if ((sw & 0xFF00) == 0x6100) return "more data available";
    if ((sw & 0xFFF0) == 0x63C0) return "wrong PIN";
    if ((sw & 0xFF00) == 0x6C00) return "wrong Le";
    switch (sw) {
    case 0x9000: return "OK";
    case 0x6700: return "wrong length";
    case 0x6982: return "security status not satisfied";
    case 0x6983: return "PIN blocked";
    case 0x6984: return "reference data not usable";
    case 0x6985: return "conditions of use not satisfied";
    case 0x6A80: return "incorrect data";
    case 0x6A81: return "function not supported";
    case 0x6A82: return "not found";
    case 0x6A84: return "not enough memory";
    case 0x6A86: return "incorrect P1/P2";
    case 0x6A88: return "referenced data not found";
    case 0x6D00: return "instruction not supported";
    case 0x6E00: return "class not supported";
    case 0x6F00: return "unknown error";
    default: return nullptr;
    }
}

} // namespace

std::string describeSw(std::uint16_t sw)
{
    if ((sw & 0xFFF0) == 0x63C0) return std::format("{:04X} (wrong PIN, {} tries left)", sw, sw & 0x0F);
    if (const char* meaning = swMeaning(sw)) return std::format("{:04X} ({})", sw, meaning);
    return std::format("{:04X}", sw);
}

CardError::CardError(const std::string& message, std::uint16_t sw)
    : Error(message + ": SW " + describeSw(sw)), sw_(sw)
{
}

} // namespace cams
