#pragma once

#include <cstddef>
#include <string>

#include "haylen/net/Socket.hpp"
#include "haylen/platform/SocketConnectionClient.hpp"
#include "haylen/platform/SocketsClient.hpp"
#include "net/SocketTransport.hpp"

namespace haylen::net {

// Runs a TCP socket on the service `haylen.platform.Sockets` of the platform, such as the sockets of a console, which reports its events on the frame thread. Destroying it releases the connection, which reports nothing more.
class ContractSocket final : public SocketTransport {
  public:
    ContractSocket(platform::SocketsClient service, const std::string& host, int port, const Socket::Options& options, Sink sink);
    ~ContractSocket() override;

    ContractSocket(const ContractSocket&) = delete;
    ContractSocket& operator=(const ContractSocket&) = delete;

    void send(std::string bytes) override;
    void shutdownSend() override;
    void close() override;
    [[nodiscard]] std::size_t getBufferedAmount() const noexcept override;

  private:
    [[nodiscard]] static Event translate(const platform::SocketsClient::Event& event);
    [[nodiscard]] static platform::SocketsClient::Security toSecurity(Socket::Security security);

    // Reports a call that the service refused as a connection that failed, and ends the connection.
    void refuse(const std::string& reason);

    Sink sink;
    platform::SocketConnectionClient connection;
};

} // namespace haylen::net
