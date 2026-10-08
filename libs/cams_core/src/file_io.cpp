#include "cams/file_io.h"

#include "cams/error.h"
#include "cams/text.h"

#include <fstream>
#include <iterator>
#include <system_error>

namespace cams {

std::string readFile(const std::filesystem::path& file)
{
    std::ifstream in(file, std::ios::binary);
    if (!in) throw Error("cannot open " + pathText(file));
    std::string content((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    if (in.bad()) throw Error("cannot read " + pathText(file));
    return content;
}

void writeFile(const std::filesystem::path& file, std::string_view content)
{
    std::filesystem::path temp = file;
    temp += L".tmp";
    {
        std::ofstream out(temp, std::ios::binary | std::ios::trunc);
        if (!out) throw Error("cannot create " + pathText(temp));
        out.write(content.data(), static_cast<std::streamsize>(content.size()));
        out.close();
        if (!out) throw Error("cannot write " + pathText(temp));
    }
    std::error_code ec;
    std::filesystem::rename(temp, file, ec);
    if (ec) {
        std::filesystem::remove(temp, ec);
        throw Error("cannot replace " + pathText(file));
    }
}

} // namespace cams
