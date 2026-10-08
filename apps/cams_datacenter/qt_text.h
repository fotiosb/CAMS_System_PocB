#pragma once

#include <QString>

#include <filesystem>
#include <string>

namespace datacenter {

// UTF-8 std::string <-> QString.
inline QString qs(const std::string& text)
{
    return QString::fromStdString(text);
}

inline QString qs(const std::filesystem::path& path)
{
    return QString::fromStdWString(path.wstring());
}

inline std::string utf8(const QString& text)
{
    return text.toStdString();
}

} // namespace datacenter
