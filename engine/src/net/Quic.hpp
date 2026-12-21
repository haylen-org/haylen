#pragma once

namespace haylen::core {
class PluginSet;
}

namespace haylen::net {

// QUIC in the engine, which builds where Varn builds its TLS on OpenSSL, such as on the desktops and the devices, while a build without it, such as the page of a browser, whose platform provides WebTransport itself, has none.
class Quic final {
  public:
    // Adds the plugin `haylen.net.quic`, which provides `haylen.platform.WebTransports` over QUIC, to a build with QUIC, and nothing to one without it.
    static void addPlugin(core::PluginSet& set);
};

} // namespace haylen::net
