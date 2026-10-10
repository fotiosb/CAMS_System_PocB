#include "cams/proto.h"

#include "cams/error.h"

#include <QByteArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>
#include <QString>

#include <format>

namespace cams::proto {

namespace {

QString qstr(std::string_view text)
{
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

std::string utf8(const QString& text)
{
    const QByteArray bytes = text.toUtf8();
    return std::string(bytes.constData(), static_cast<std::size_t>(bytes.size()));
}

QString base64(const Bytes& data)
{
    const QByteArray raw(reinterpret_cast<const char*>(data.data()), static_cast<qsizetype>(data.size()));
    return QString::fromLatin1(raw.toBase64());
}

// Strict base64; nullopt if the text is not valid base64.
std::optional<Bytes> fromBase64(const QString& text)
{
    const QByteArray::FromBase64Result result = QByteArray::fromBase64Encoding(
        text.toLatin1(), QByteArray::Base64Encoding | QByteArray::AbortOnBase64DecodingErrors);
    if (result.decodingStatus != QByteArray::Base64DecodingStatus::Ok) return std::nullopt;
    return Bytes(result.decoded.begin(), result.decoded.end());
}

std::string encode(const QJsonObject& object)
{
    const QByteArray json = QJsonDocument(object).toJson(QJsonDocument::Compact);
    return std::string(json.constData(), static_cast<std::size_t>(json.size()));
}

// The JSON object on the line, or nullopt (with `problem` set) if the line is not one.
std::optional<QJsonObject> decodeObject(std::string_view line, std::string& problem)
{
    QJsonParseError error{};
    const QJsonDocument document =
        QJsonDocument::fromJson(QByteArray(line.data(), static_cast<qsizetype>(line.size())), &error);
    if (error.error != QJsonParseError::NoError) {
        problem = "not JSON: " + utf8(error.errorString());
        return std::nullopt;
    }
    if (!document.isObject()) {
        problem = "not a JSON object";
        return std::nullopt;
    }
    const QJsonValue version = document.object().value("v");
    if (!version.isDouble() || version.toDouble() != kVersion) {
        problem = std::format("\"v\" must be {}", kVersion);
        return std::nullopt;
    }
    return document.object();
}

QJsonObject header(bool ok)
{
    QJsonObject object;
    object.insert("v", kVersion);
    object.insert("ok", ok);
    return object;
}

// A required base64 field of a login request; records the first problem.
std::optional<Bytes> binaryField(const QJsonObject& object, const char* key, std::string& problem)
{
    const QJsonValue value = object.value(QString::fromLatin1(key));
    std::optional<Bytes> data;
    if (value.isString()) data = fromBase64(value.toString());
    if (!data || data->empty()) {
        if (problem.empty()) problem = std::format("\"{}\" missing, empty or not base64", key);
        return std::nullopt;
    }
    return data;
}

// Client side: a reply object with "ok" set, or throws.
QJsonObject decodeReply(std::string_view line, const char* what)
{
    std::string problem;
    const std::optional<QJsonObject> object = decodeObject(line, problem);
    if (!object) throw Error(std::format("malformed {} reply: {}", what, problem));
    if (!object->value("ok").isBool()) throw Error(std::format("malformed {} reply: \"ok\" missing", what));
    return *object;
}

std::string textField(const QJsonObject& object, const char* key, const char* what)
{
    const QJsonValue value = object.value(QString::fromLatin1(key));
    if (!value.isString()) throw Error(std::format("malformed {} reply: \"{}\" missing", what, key));
    return utf8(value.toString());
}

} // namespace

ParsedRequest parseRequest(std::string_view line)
{
    ParsedRequest parsed;
    const std::optional<QJsonObject> object = decodeObject(line, parsed.problem);
    if (!object) return parsed;

    const QString op = object->value("op").toString();
    if (op == QLatin1String("challenge")) {
        parsed.op = Op::Challenge;
        return parsed;
    }
    if (op != QLatin1String("login")) {
        parsed.problem = "unknown \"op\"";
        return parsed;
    }

    parsed.op = Op::Login;
    const QJsonValue nonce = object->value("nonce");
    if (nonce.isString()) parsed.nonce = fromBase64(nonce.toString());

    std::string problem;
    const std::optional<Bytes> certificate = binaryField(*object, "cert", problem);
    const std::optional<Bytes> nonceBytes = binaryField(*object, "nonce", problem);
    const std::optional<Bytes> signature = binaryField(*object, "signature", problem);
    if (!problem.empty()) {
        parsed.problem = problem;
        return parsed;
    }
    parsed.login = {*certificate, *nonceBytes, *signature};
    return parsed;
}

std::string encodeChallengeRequest()
{
    QJsonObject object;
    object.insert("v", kVersion);
    object.insert("op", "challenge");
    return encode(object);
}

std::string encodeLoginRequest(const LoginRequest& request)
{
    QJsonObject object;
    object.insert("v", kVersion);
    object.insert("op", "login");
    object.insert("cert", base64(request.certificate));
    object.insert("nonce", base64(request.nonce));
    object.insert("signature", base64(request.signature));
    return encode(object);
}

std::string encodeChallengeReply(const ChallengeReply& reply)
{
    QJsonObject object = header(true);
    object.insert("nonce", base64(reply.nonce));
    object.insert("expiresIn", reply.expiresIn);
    return encode(object);
}

std::string encodeLoginReply(const LoginReply& reply)
{
    if (!reply.ok) return encodeRefusal(reply.reason);
    QJsonObject object = header(true);
    object.insert("name", qstr(reply.clinician.name));
    object.insert("username", qstr(reply.clinician.username));
    object.insert("clinic", qstr(reply.clinician.clinic));
    object.insert("cardId", qstr(reply.clinician.cardId));
    return encode(object);
}

std::string encodeRefusal(std::string_view reason)
{
    QJsonObject object = header(false);
    object.insert("reason", qstr(reason));
    return encode(object);
}

ChallengeReply parseChallengeReply(std::string_view line)
{
    const QJsonObject object = decodeReply(line, "challenge");
    if (!object.value("ok").toBool()) {
        throw Error("the Data Center refused the challenge request: " + utf8(object.value("reason").toString()));
    }
    const std::optional<Bytes> nonce = fromBase64(object.value("nonce").toString());
    if (!nonce || nonce->size() != kNonceBytes) {
        throw Error(std::format("malformed challenge reply: \"nonce\" is not {} bytes of base64", kNonceBytes));
    }
    return {*nonce, object.value("expiresIn").toInt(kNonceLifetimeSeconds)};
}

LoginReply parseLoginReply(std::string_view line)
{
    const QJsonObject object = decodeReply(line, "login");
    LoginReply reply;
    reply.ok = object.value("ok").toBool();
    if (!reply.ok) {
        reply.reason = textField(object, "reason", "login");
        return reply;
    }
    reply.clinician = {textField(object, "name", "login"), textField(object, "username", "login"),
                       textField(object, "clinic", "login"), textField(object, "cardId", "login")};
    return reply;
}

void LineReader::append(std::string_view data)
{
    if (overflow_) return;
    buffer_.append(data);
}

std::optional<std::string> LineReader::next()
{
    if (overflow_) return std::nullopt;
    const std::size_t end = buffer_.find('\n');
    if (end == std::string::npos) {
        if (buffer_.size() > kMaxLineBytes) overflow_ = true;
        return std::nullopt;
    }
    std::string line = buffer_.substr(0, end);
    buffer_.erase(0, end + 1);
    if (!line.empty() && line.back() == '\r') line.pop_back();
    if (line.size() > kMaxLineBytes) {
        overflow_ = true;
        return std::nullopt;
    }
    return line;
}

} // namespace cams::proto
