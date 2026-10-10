#include "cams/paths.h"

#include "cams/error.h"
#include "cams/text.h"

#include <system_error>

namespace cams::paths {

std::filesystem::path dataRoot()
{
    return std::filesystem::path(L"C:\\CAMS");
}

std::filesystem::path logFile()
{
    return DataLayout::standard().logFile();
}

std::filesystem::path stationLogFile()
{
    return std::filesystem::path(L"C:\\CAMS-Station\\log\\station.log");
}

} // namespace cams::paths

namespace cams {

namespace {

DataLayout layoutFor(const std::filesystem::path& data, const std::filesystem::path& backup)
{
    DataLayout layout;
    layout.rootDir = data / L"root";
    layout.cliniciansDir = data / L"clinicians";
    layout.certsDir = data / L"certs";
    layout.configDir = data / L"config";
    layout.logDir = data / L"log";
    layout.backupRootDir = backup / L"root";
    return layout;
}

} // namespace

DataLayout DataLayout::standard()
{
    return layoutFor(paths::dataRoot(), std::filesystem::path(L"C:\\CAMS-backup"));
}

DataLayout DataLayout::under(const std::filesystem::path& base)
{
    return layoutFor(base / L"CAMS", base / L"CAMS-backup");
}

void DataLayout::ensureDirectories() const
{
    for (const auto* dir : {&rootDir, &cliniciansDir, &certsDir, &configDir, &logDir, &backupRootDir}) {
        std::error_code ec;
        std::filesystem::create_directories(*dir, ec);
        if (ec) throw Error("cannot create directory " + pathText(*dir) + ": " + ec.message());
    }
}

} // namespace cams
