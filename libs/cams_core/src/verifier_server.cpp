#include "cams/verifier_server.h"

#include "cams/error.h"
#include "cams/log.h"
#include "cams/proto.h"
#include "cams/verifier.h"

#include <QByteArray>
#include <QHostAddress>
#include <QString>
#include <QTcpServer>
#include <QTcpSocket>

#include <format>

namespace cams {

namespace {

constexpr char kComponent[] = "verifier";

std::string utf8(const QString& text)
{
    return text.toStdString();
}

std::string peerOf(const QTcpSocket& socket)
{
    return std::format("{}:{}", utf8(socket.peerAddress().toString()), socket.peerPort());
}

} // namespace

struct VerifierServer::Impl {
    Impl(VerifierService& service, Logger& logger) : service(service), logger(logger)
    {
        QObject::connect(&server, &QTcpServer::newConnection, [this] { acceptPending(); });
    }

    void acceptPending()
    {
        while (QTcpSocket* socket = server.nextPendingConnection()) {
            // The socket is a child of the server, so it goes when the server does.
            const std::string peer = peerOf(*socket);
            logger.debug(kComponent, "connection from " + peer);
            auto reader = std::make_shared<proto::LineReader>();
            QObject::connect(socket, &QTcpSocket::readyRead, socket, [this, socket, reader, peer] {
                serve(*socket, *reader, peer);
            });
            QObject::connect(socket, &QTcpSocket::disconnected, socket, [this, socket, peer] {
                logger.debug(kComponent, "connection from " + peer + " closed");
                socket->deleteLater();
            });
        }
    }

    void serve(QTcpSocket& socket, proto::LineReader& reader, const std::string& peer)
    {
        const QByteArray data = socket.readAll();
        reader.append(std::string_view(data.constData(), static_cast<std::size_t>(data.size())));
        while (const std::optional<std::string> line = reader.next()) {
            if (line->find_first_not_of(" \t") == std::string::npos) continue;
            send(socket, service.handle(*line, peer));
        }
        if (reader.overflow()) {
            logger.warn(kComponent, std::format("login peer={} refused reason={} (line longer than {} bytes); "
                                                "closing the connection",
                                                peer, reason::kMalformed, proto::kMaxLineBytes));
            send(socket, proto::encodeRefusal(reason::kMalformed));
            socket.disconnectFromHost();
        }
    }

    static void send(QTcpSocket& socket, const std::string& reply)
    {
        QByteArray bytes(reply.data(), static_cast<qsizetype>(reply.size()));
        bytes.append('\n');
        socket.write(bytes);
    }

    VerifierService& service;
    Logger& logger;
    QTcpServer server;
};

VerifierServer::VerifierServer(VerifierService& service, Logger& logger)
    : impl_(std::make_unique<Impl>(service, logger))
{
}

VerifierServer::~VerifierServer() = default;

void VerifierServer::listen(const std::string& address, std::uint16_t port)
{
    QHostAddress host;
    if (!host.setAddress(QString::fromStdString(address))) throw Error("invalid bind address '" + address + "'");
    if (impl_->server.isListening()) impl_->server.close();
    if (!impl_->server.listen(host, port)) {
        throw Error(std::format("cannot listen on {}:{}: {}", address, port, utf8(impl_->server.errorString())));
    }
    impl_->logger.info(kComponent, "listening on " + endpoint());
}

void VerifierServer::close()
{
    if (!impl_->server.isListening()) return;
    const std::string was = endpoint();
    impl_->server.close();
    for (QTcpSocket* socket : impl_->server.findChildren<QTcpSocket*>()) {
        socket->abort();
        socket->deleteLater();
    }
    impl_->logger.info(kComponent, "stopped listening on " + was);
}

bool VerifierServer::listening() const
{
    return impl_->server.isListening();
}

std::string VerifierServer::endpoint() const
{
    if (!listening()) return {};
    return std::format("{}:{}", utf8(impl_->server.serverAddress().toString()), impl_->server.serverPort());
}

std::uint16_t VerifierServer::port() const
{
    return impl_->server.serverPort();
}

} // namespace cams
