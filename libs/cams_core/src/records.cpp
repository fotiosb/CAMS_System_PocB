#include "cams/records.h"

#include "cams/bytes.h"
#include "cams/error.h"
#include "cams/text.h"

#include <QByteArray>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QSaveFile>
#include <QString>

#include <algorithm>

namespace cams {

namespace {

constexpr std::size_t kCardIdLength = 64;

QString qstr(const std::string& text)
{
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

std::string utf8(const QString& text)
{
    const QByteArray bytes = text.toUtf8();
    return std::string(bytes.constData(), static_cast<std::size_t>(bytes.size()));
}

QString qpath(const std::filesystem::path& path)
{
    return QString::fromStdWString(path.native());
}

void requireCardId(const std::string& cardId)
{
    const bool ok = cardId.size() == kCardIdLength && std::all_of(cardId.begin(), cardId.end(), [](char c) {
                        return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
                    });
    if (!ok) throw Error("invalid card ID '" + cardId + "'");
}

QJsonObject readJson(const std::filesystem::path& file)
{
    QFile in(qpath(file));
    if (!in.open(QIODevice::ReadOnly)) throw Error("cannot open " + pathText(file));
    QJsonParseError error{};
    const QJsonDocument document = QJsonDocument::fromJson(in.readAll(), &error);
    if (error.error != QJsonParseError::NoError || !document.isObject()) {
        throw Error("malformed JSON in " + pathText(file) + ": " + utf8(error.errorString()));
    }
    return document.object();
}

void writeBytes(const std::filesystem::path& file, const QByteArray& content)
{
    QSaveFile out(qpath(file));
    if (!out.open(QIODevice::WriteOnly) || out.write(content) != content.size() || !out.commit()) {
        throw Error("cannot write " + pathText(file) + ": " + utf8(out.errorString()));
    }
}

void writeJson(const std::filesystem::path& file, const QJsonObject& object)
{
    writeBytes(file, QJsonDocument(object).toJson(QJsonDocument::Indented));
}

QJsonObject toJson(const ClinicianRecord& r)
{
    QJsonObject o;
    o.insert("schema", r.schema);
    o.insert("cardId", qstr(r.cardId));
    o.insert("name", qstr(r.name));
    o.insert("username", qstr(r.username));
    o.insert("password", qstr(r.password));
    o.insert("clinic", qstr(r.clinic));
    o.insert("certSerial", qstr(r.certSerial));
    o.insert("notBefore", qstr(r.notBefore));
    o.insert("notAfter", qstr(r.notAfter));
    o.insert("issuedAt", qstr(r.issuedAt));
    o.insert("reader", qstr(r.reader));
    o.insert("status", qstr(r.status));
    return o;
}

ClinicianRecord fromJson(const QJsonObject& o, const std::filesystem::path& file)
{
    const auto text = [&](const char* key) {
        const QJsonValue value = o.value(QString::fromLatin1(key));
        if (!value.isString()) throw Error("record " + pathText(file) + ": \"" + key + "\" missing or not a string");
        return utf8(value.toString());
    };
    ClinicianRecord r;
    r.schema = o.value("schema").toInt(0);
    if (r.schema != 1) throw Error("record " + pathText(file) + ": unsupported schema");
    r.cardId = text("cardId");
    r.name = text("name");
    r.username = text("username");
    r.password = text("password");
    r.clinic = text("clinic");
    r.certSerial = text("certSerial");
    r.notBefore = text("notBefore");
    r.notAfter = text("notAfter");
    r.issuedAt = text("issuedAt");
    r.reader = text("reader");
    r.status = text("status");
    return r;
}

} // namespace

RecordStore::RecordStore(std::filesystem::path cliniciansDir, std::filesystem::path certsDir)
    : cliniciansDir_(std::move(cliniciansDir)), certsDir_(std::move(certsDir))
{
}

std::filesystem::path RecordStore::recordFile(const std::string& cardId) const
{
    requireCardId(cardId);
    return cliniciansDir_ / toWide(cardId + ".json");
}

std::filesystem::path RecordStore::certificateFile(const std::string& cardId) const
{
    requireCardId(cardId);
    return certsDir_ / toWide(cardId + ".pem");
}

std::optional<ClinicianRecord> RecordStore::load(const std::string& cardId) const
{
    const std::filesystem::path file = recordFile(cardId);
    if (!std::filesystem::exists(file)) return std::nullopt;
    return fromJson(readJson(file), file);
}

std::vector<ClinicianRecord> RecordStore::loadAll() const
{
    std::vector<ClinicianRecord> records;
    if (!std::filesystem::exists(cliniciansDir_)) return records;
    for (const auto& entry : std::filesystem::directory_iterator(cliniciansDir_)) {
        if (!entry.is_regular_file() || entry.path().extension() != L".json") continue;
        records.push_back(fromJson(readJson(entry.path()), entry.path()));
    }
    return records;
}

std::optional<ClinicianRecord> RecordStore::findActiveByUsername(const std::string& username) const
{
    const std::string wanted = toLowerAscii(username);
    for (ClinicianRecord& record : loadAll()) {
        if (record.status == kStatusActive && toLowerAscii(record.username) == wanted) return std::move(record);
    }
    return std::nullopt;
}

void RecordStore::save(const ClinicianRecord& record) const
{
    writeJson(recordFile(record.cardId), toJson(record));
}

void RecordStore::writeCertificatePem(const std::string& cardId, const std::string& pem) const
{
    writeBytes(certificateFile(cardId), QByteArray(pem.data(), static_cast<qsizetype>(pem.size())));
}

void RecordStore::markSuperseded(const std::string& cardId) const
{
    const std::filesystem::path file = recordFile(cardId);
    QJsonObject object = readJson(file);
    object.insert("status", QString::fromLatin1(kStatusSuperseded));
    writeJson(file, object);
}

} // namespace cams
