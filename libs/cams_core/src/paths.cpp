#include "cams/paths.h"

namespace cams::paths {

std::filesystem::path dataRoot()
{
    return std::filesystem::path(L"C:\\CAMS");
}

std::filesystem::path logFile()
{
    return dataRoot() / L"log" / L"datacenter.log";
}

} // namespace cams::paths
