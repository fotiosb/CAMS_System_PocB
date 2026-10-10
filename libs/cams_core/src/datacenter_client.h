#pragma once

#include "cams/proto.h"

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>

class QTcpSocket;

namespace cams {

// Blocking line-based client for the Data Center verifier. Usable on any thread; needs no event loop.
class DatacenterClient {
public:
    // Connects within `timeout`. Throws cams::Error on failure.
    DatacenterClient(const std::string& host, std::uint16_t port, std::chrono::milliseconds timeout);
    ~DatacenterClient();
    DatacenterClient(const DatacenterClient&) = delete;
    DatacenterClient& operator=(const DatacenterClient&) = delete;

    // Sends one request line and returns the reply line, each within `timeout`. Throws cams::Error.
    std::string exchange(const std::string& line);

private:
    std::unique_ptr<QTcpSocket> socket_;
    std::chrono::milliseconds timeout_;
    std::string endpoint_;
    proto::LineReader reader_;
};

} // namespace cams
