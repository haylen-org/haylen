#include "net/Quic.hpp"

#include <memory>

#include "haylen/core/PluginSet.hpp"
#include "net/quic/QuicPlugin.hpp"

namespace haylen::net {

void Quic::addPlugin(core::PluginSet& set) {
    set.addBuiltIn(std::make_unique<QuicPlugin>());
}

} // namespace haylen::net
