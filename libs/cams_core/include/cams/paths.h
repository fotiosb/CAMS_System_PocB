#pragma once

#include <filesystem>

namespace cams::paths {

std::filesystem::path dataRoot(); // C:\CAMS
std::filesystem::path logFile();  // C:\CAMS\log\datacenter.log

std::filesystem::path stationLogFile(); // C:\CAMS-Station\log\station.log

} // namespace cams::paths

namespace cams {

// Where the Data Center keeps its files (section 9).
struct DataLayout {
    std::filesystem::path rootDir;       // C:\CAMS\root
    std::filesystem::path cliniciansDir; // C:\CAMS\clinicians
    std::filesystem::path certsDir;      // C:\CAMS\certs
    std::filesystem::path configDir;     // C:\CAMS\config
    std::filesystem::path logDir;        // C:\CAMS\log
    std::filesystem::path backupRootDir; // C:\CAMS-backup\root

    // C:\CAMS and C:\CAMS-backup.
    static DataLayout standard();
    // <base>\CAMS and <base>\CAMS-backup, for tests.
    static DataLayout under(const std::filesystem::path& base);

    std::filesystem::path rootKeyFile() const { return rootDir / L"root-key.pem"; }
    std::filesystem::path rootCertFile() const { return rootDir / L"root-cert.pem"; }
    std::filesystem::path backupRootKeyFile() const { return backupRootDir / L"root-key.pem"; }
    std::filesystem::path backupRootCertFile() const { return backupRootDir / L"root-cert.pem"; }
    std::filesystem::path adminKeyFile() const { return configDir / L"card-admin-key.txt"; }
    std::filesystem::path logFile() const { return logDir / L"datacenter.log"; }

    // Creates every directory that is missing. Throws cams::Error on failure.
    void ensureDirectories() const;
};

} // namespace cams
