#pragma once

namespace haylen::core {
class PluginSet;
}

namespace haylen::platform {
class Host;
}

namespace haylen::plugins {

// The plugins every engine starts with, which run an app without knowing which language it is written in.
class BuiltInPlugins final {
  public:
    // Adds them in dependency order, so each one starts after the plugins it uses, with what they need to know about the platform.
    static void addAll(core::PluginSet& set, platform::Host& host);
};

} // namespace haylen::plugins
