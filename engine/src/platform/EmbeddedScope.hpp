#pragma once

#include <array>
#include <string_view>

#include "haylen/core/Engine.hpp"

namespace haylen::core {
class PluginSet;
class ServiceRegistry;
} // namespace haylen::core

namespace haylen::platform {

// The services of the process that an embedded app reaches. It shares what the system tells every app, such as the system information, its state and fonts, the user data folders, the network, the clipboard and the video decoders, and never reaches what belongs to the app around it, such as its window, its screen, its text input, its native views and calls, its links, its gamepads, its audio output and its session, so the parts of the embedded engine take their own, the services of the embedded runtime, or none.
class EmbeddedScope final {
  public:
    // Withholds the services of the process that an embedded app never reaches from its plugin set, whose engine then finds none of them.
    static void withhold(core::PluginSet& set);

    // Sets the services of its own that the setup of the embedded engine holds, such as the handlers of its bridge.
    static void provide(core::ServiceRegistry& services, const core::Engine::Setup& setup);

  private:
    static const std::array<std::string_view, 25> kWithheld;
};

} // namespace haylen::platform
