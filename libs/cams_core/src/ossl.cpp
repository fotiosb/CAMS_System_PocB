#include "cams/ossl.h"

#include <openssl/err.h>

#include <array>

namespace cams::ossl {

std::string takeErrors()
{
    std::string out;
    while (const unsigned long code = ERR_get_error()) {
        std::array<char, 256> buffer{};
        ERR_error_string_n(code, buffer.data(), buffer.size());
        if (!out.empty()) out += "; ";
        out += buffer.data();
    }
    return out.empty() ? "unknown OpenSSL error" : out;
}

} // namespace cams::ossl
