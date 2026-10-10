#pragma once

#include <optional>
#include <string>
#include <vector>

namespace cams {

struct ReaderInfo {
    std::string name; // UTF-8 PC/SC reader name
    bool cardPresent = false;
};

// With a filter: the single reader whose name contains it (case-insensitive), which must hold a card.
// Without a filter: the single reader that holds a card. Throws cams::Error otherwise.
std::string selectReader(const std::vector<ReaderInfo>& readers, const std::optional<std::string>& filter);

// As selectReader, except that a reader chosen by the filter need not hold a card.
std::string findReader(const std::vector<ReaderInfo>& readers, const std::optional<std::string>& filter);

} // namespace cams
