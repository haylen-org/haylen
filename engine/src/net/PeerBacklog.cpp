#include "net/PeerBacklog.hpp"

#include "haylen/core/Log.hpp"

namespace haylen::net {

void PeerBacklog::report(std::uint32_t player) {
    core::Log::warning("More than {} MiB of messages wait for the player {}, whose side does not take them, so its connection ended.", kMaxBytes >> 20U, player);
}

} // namespace haylen::net
