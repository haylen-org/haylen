#pragma once

#include <cstdint>
#include <memory>
#include <vector>

#include <haylen/contract/HaylenContract.h>
#include <haylen/contract/c/HaylenNet.h>

#include "LoopbackPeer.hpp"

namespace native_demo_plugin {

// The transport "native-demo.Loopback", which opens a server and its clients inside the app, as a plugin opens the peers of the network of a store or of a cloud service. Its players have the IDs 1, 2 and so on in the order they opened, and every client reaches the server that opened before it.
class LoopbackTransport final {
  public:
    LoopbackTransport() = default;
    LoopbackTransport(const LoopbackTransport&) = delete;
    LoopbackTransport& operator=(const LoopbackTransport&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&kTable, this};
    }

    // Answers the peer of a player that a peer of the transport reaches.
    [[nodiscard]] LoopbackPeer& getPeer(std::uint32_t player) const;

    void disconnect(LoopbackPeer& peer, std::uint32_t player);
    void release(LoopbackPeer& peer);

  private:
    static HaylenResult open(void* self, std::uint32_t role, HaylenVariant options, HaylenObject* result, HaylenError* error) noexcept;

    HaylenResult openPeer(std::uint32_t role, HaylenVariant options, HaylenObject* result, HaylenError* error);
    [[nodiscard]] LoopbackPeer* findServer() const noexcept;

    static const HaylenNetTransportTable kTable;

    std::vector<std::unique_ptr<LoopbackPeer>> peers;
    std::uint32_t nextPlayer = 1;
};

} // namespace native_demo_plugin
