#pragma once

#include <string_view>

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::platform {
class DevelopmentSession;
}

namespace haylen::lua::development {

// Lets the Lua debugger of the development session follow the Lua state of the app, from before its code runs until the state closes, and hands the debugger the requests of its client at the start of every frame. Only an app in development has a debugger, so an app that ships never hooks its Lua.
class DebuggerPlugin final : public haylen::core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.lua.Debugger";

    void define(haylen::core::PluginDefinition& definition) override;
    void start(haylen::core::Engine& engine) override;
    void beginFrame(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext& context);
    void endFrame(haylen::core::Engine& engine, const haylen::core::Plugin::StageContext& context);
    void stop(haylen::core::Engine& engine) override;

  private:
    haylen::platform::DevelopmentSession* session = nullptr;
};

} // namespace haylen::lua::development
