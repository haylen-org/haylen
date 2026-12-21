#include "net/Quic.hpp"

namespace haylen::net {

// A build without QUIC leaves `haylen.platform.WebTransports` to its platform, and the sessions of a platform without a provider fall back to their WebSocket.
void Quic::addPlugin(core::PluginSet&) {}

} // namespace haylen::net
