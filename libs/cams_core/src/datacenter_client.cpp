#include "datacenter_client.h"

#include "cams/error.h"

#include <QByteArray>
#include <QDeadlineTimer>
#include <QString>
#include <QTcpSocket>

#include <algorithm>
#include <format>

namespace cams {

namespace {

int remainingMs(const QDeadlineTimer& deadline)
{
    return static_cast<int>(std::max<qint64>(deadline.remainingTime(), 0));
}

} // namespace

DatacenterClient::DatacenterClient(const std::string& host, std::uint16_t port, std::chrono::milliseconds timeout)
    : socket_(std::make_unique<QTcpSocket>()), timeout_(timeout), endpoint_(std::format("{}:{}", host, port))
{
    socket_->connectToHost(QString::fromStdString(host), port);
    if (!socket_->waitForConnected(static_cast<int>(timeout_.count()))) {
        throw Error(std::format("cannot connect to the Data Center at {}: {}", endpoint_,
                                socket_->errorString().toStdString()));
    }
}

DatacenterClient::~DatacenterClient() = default;

std::string DatacenterClient::exchange(const std::string& line)
{
    const QDeadlineTimer deadline(timeout_);
    QByteArray bytes(line.data(), static_cast<qsizetype>(line.size()));
    bytes.append('\n');
    if (socket_->write(bytes) != bytes.size()) {
        throw Error(std::format("cannot send to the Data Center at {}: {}", endpoint_, socket_->errorString().toStdString()));
    }
    while (socket_->bytesToWrite() > 0) {
        if (!socket_->waitForBytesWritten(remainingMs(deadline))) {
            throw Error(std::format("cannot send to the Data Center at {}: {}", endpoint_,
                                    socket_->errorString().toStdString()));
        }
    }

    for (;;) {
        if (std::optional<std::string> reply = reader_.next()) return std::move(*reply);
        if (reader_.overflow()) throw Error("the Data Center sent an over-long reply");
        if (socket_->bytesAvailable() == 0 && !socket_->waitForReadyRead(remainingMs(deadline))) {
            throw Error(std::format("no reply from the Data Center at {} within {} seconds: {}", endpoint_,
                                    timeout_.count() / 1000, socket_->errorString().toStdString()));
        }
        const QByteArray data = socket_->readAll();
        reader_.append(std::string_view(data.constData(), static_cast<std::size_t>(data.size())));
    }
}

} // namespace cams
