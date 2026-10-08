#pragma once

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace cams {

inline constexpr char kStatusActive[] = "active";
inline constexpr char kStatusSuperseded[] = "superseded";
inline constexpr char kDefaultClinic[] = "CLINIC-DEMO-01";

// clinicians\<cardId>.json (section 9).
struct ClinicianRecord {
    int schema = 1;
    std::string cardId;
    std::string name;
    std::string username;
    std::string password;
    std::string clinic = kDefaultClinic;
    std::string certSerial; // lowercase hex
    std::string notBefore;  // ISO-8601 UTC
    std::string notAfter;
    std::string issuedAt;
    std::string reader;
    std::string status = kStatusActive;
};

// Clinician records and card certificates on disk. Throws cams::Error on I/O or format errors.
class RecordStore {
public:
    RecordStore(std::filesystem::path cliniciansDir, std::filesystem::path certsDir);

    std::filesystem::path recordFile(const std::string& cardId) const;
    std::filesystem::path certificateFile(const std::string& cardId) const;

    std::optional<ClinicianRecord> load(const std::string& cardId) const;
    // Every record in the clinicians directory; a malformed file is an error.
    std::vector<ClinicianRecord> loadAll() const;
    // The active record whose username matches (ASCII case-insensitive), if any.
    std::optional<ClinicianRecord> findActiveByUsername(const std::string& username) const;

    void save(const ClinicianRecord& record) const;
    void writeCertificatePem(const std::string& cardId, const std::string& pem) const;
    // Sets "status" to "superseded", keeping every other field of the file as it is.
    void markSuperseded(const std::string& cardId) const;

private:
    std::filesystem::path cliniciansDir_;
    std::filesystem::path certsDir_;
};

} // namespace cams
