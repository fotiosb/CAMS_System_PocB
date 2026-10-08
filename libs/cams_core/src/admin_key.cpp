#include "cams/admin_key.h"

#include "cams/error.h"
#include "cams/file_io.h"
#include "cams/mgmt_cipher.h"
#include "cams/text.h"

#include <format>
#include <fstream>
#include <string>
#include <vector>

namespace cams {

namespace {

constexpr std::string_view kUtf8Bom = "\xEF\xBB\xBF";

std::vector<std::string_view> splitWhitespace(std::string_view text)
{
    std::vector<std::string_view> out;
    std::size_t pos = 0;
    while (pos < text.size()) {
        const std::size_t start = text.find_first_not_of(" \t\r\n", pos);
        if (start == std::string_view::npos) break;
        const std::size_t end = text.find_first_of(" \t\r\n", start);
        out.push_back(text.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start));
        pos = end == std::string_view::npos ? text.size() : end;
    }
    return out;
}

} // namespace

AdminKey parseAdminKey(std::string_view line)
{
    if (line.starts_with(kUtf8Bom)) line.remove_prefix(kUtf8Bom.size());
    const std::vector<std::string_view> parts = splitWhitespace(line);
    if (parts.size() != 2 || parts[0].size() != 2) {
        throw Error("card-admin-key.txt must hold one line: <algorithm as two hex digits> <key as hex>");
    }

    AdminKey result;
    result.algorithm = fromHex(parts[0]).at(0);
    mgmtKeySize(result.algorithm); // throws for algorithms other than 03, 08 and 0A
    result.key = fromHex(parts[1]);
    if (result.key.size() != mgmtKeySize(result.algorithm)) {
        throw Error(std::format("card-admin-key.txt: algorithm {:02X} needs a {}-byte key, found {} bytes",
                                result.algorithm, mgmtKeySize(result.algorithm), result.key.size()));
    }
    return result;
}

AdminKey loadOrCreateAdminKey(const std::filesystem::path& file)
{
    if (!std::filesystem::exists(file)) {
        std::ofstream out(file, std::ios::binary);
        out << kDefaultAdminKeyLine << "\r\n";
        out.close();
        if (!out) throw Error("cannot create " + pathText(file));
    }
    return parseAdminKey(readFile(file));
}

} // namespace cams
