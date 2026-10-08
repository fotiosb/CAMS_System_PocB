#pragma once

#include <string>
#include <string_view>

namespace cams {

// UTF-8 <-> UTF-16 conversion for the Win32 boundary.
std::string toUtf8(std::wstring_view text);
std::wstring toWide(std::string_view text);

} // namespace cams
