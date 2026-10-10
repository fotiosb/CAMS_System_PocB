#include "cams/station_text.h"

#include "cams/proto.h"

#include <algorithm>
#include <charconv>
#include <format>

namespace cams {

std::string loginFailureText(const LoginResult& result)
{
    const std::string& code = result.reason;
    if (code == reason::kWrongPin) {
        return result.triesLeft ? std::format("Wrong PIN. {} tries left.", *result.triesLeft) : "Wrong PIN.";
    }
    if (code == reason::kPinBlocked) return "This card's PIN is blocked.";
    if (code == reason::kCardNotActive) return "This card has been revoked.";
    if (code == reason::kUnknownCard) return "This card is not registered.";
    if (code == reason::kCertNotTrusted) return "This card was not issued by CAMS.";
    if (code == reason::kNoCertificate) return "This card has not been issued.";
    if (code == reason::kDatacenterUnreachable) return "The Data Center could not be reached.";
    return "The login could not be completed.";
}

std::optional<DatacenterAddress> parseDatacenterAddress(std::string_view text)
{
    const auto isSpace = [](char c) { return c == ' ' || c == '\t'; };
    while (!text.empty() && isSpace(text.front())) text.remove_prefix(1);
    while (!text.empty() && isSpace(text.back())) text.remove_suffix(1);

    const std::size_t colon = text.rfind(':');
    if (colon == std::string_view::npos) return std::nullopt;
    const std::string_view host = text.substr(0, colon);
    const std::string_view port = text.substr(colon + 1);
    if (host.empty() || std::ranges::any_of(host, [](char c) { return c == ':' || static_cast<unsigned char>(c) <= ' '; })) {
        return std::nullopt;
    }
    if (port.empty() || port.size() > 5 || !std::ranges::all_of(port, [](char c) { return c >= '0' && c <= '9'; })) {
        return std::nullopt;
    }
    unsigned value = 0;
    std::from_chars(port.data(), port.data() + port.size(), value);
    if (value == 0 || value > 65535) return std::nullopt;
    return DatacenterAddress{std::string(host), static_cast<std::uint16_t>(value)};
}

} // namespace cams
