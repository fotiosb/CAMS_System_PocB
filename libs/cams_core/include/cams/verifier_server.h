#pragma once

#include <cstdint>
#include <memory>
#include <string>

namespace cams {

class Logger;
class VerifierService;

// Serves VerifierService over plain TCP, one JSON object per line, several requests per connection.
// Uses Qt networking: create, use and destroy it on a thread that runs a Qt event loop.
class VerifierServer {
public:
    VerifierServer(VerifierService& service, Logger& logger);
    ~VerifierServer();
    VerifierServer(const VerifierServer&) = delete;
    VerifierServer& operator=(const VerifierServer&) = delete;

    // Starts listening (port 0: any free port). Throws cams::Error if that fails.
    void listen(const std::string& address, std::uint16_t port);
    // Stops listening and drops every connection.
    void close();

    bool listening() const;
    // "127.0.0.1:5050" while listening.
    std::string endpoint() const;
    std::uint16_t port() const;

private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace cams
