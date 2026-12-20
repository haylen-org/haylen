#include "net/WebSocketTransport.hpp"

#include <utility>

#include "net/ContractWebSocket.hpp"
#include "net/NativeWebSocket.hpp"

namespace haylen::net {

std::unique_ptr<WebSocketTransport> WebSocketTransport::open(varn::runtime::Scheduler& scheduler, platform::WebSocketsClient service, const std::string& url, const std::vector<std::string>& protocols, std::size_t maxMessageSize, float connectTimeout, Sink sink) {
    if (service.isPresent()) {
        return std::make_unique<ContractWebSocket>(service, url, protocols, std::move(sink));
    }

    return std::make_unique<NativeWebSocket>(scheduler, url, protocols, maxMessageSize, connectTimeout, std::move(sink));
}

} // namespace haylen::net
