#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>

namespace cams {

class Error : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// A card answered with an unexpected status word.
class CardError : public Error {
public:
    CardError(const std::string& message, std::uint16_t sw);
    std::uint16_t sw() const noexcept { return sw_; }

private:
    std::uint16_t sw_;
};

class CryptoError : public Error {
public:
    using Error::Error;
};

// "6A82 (not found)", or just "6A82" for status words without a known meaning.
std::string describeSw(std::uint16_t sw);

} // namespace cams
