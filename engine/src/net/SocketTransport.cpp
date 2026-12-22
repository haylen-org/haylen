#include "net/SocketTransport.hpp"

#include <utility>

#include "net/ContractSocket.hpp"
#include "net/NativeSocket.hpp"

namespace haylen::net {

std::unique_ptr<SocketTransport> SocketTransport::open(varn::runtime::Scheduler& scheduler, platform::SocketsClient service, const std::string& host, int port, const Socket::Options& options, Sink sink) {
    if (service.isPresent()) {
        return std::make_unique<ContractSocket>(service, host, port, options, std::move(sink));
    }

    return std::make_unique<NativeSocket>(scheduler, host, port, options, std::move(sink));
}

} // namespace haylen::net
