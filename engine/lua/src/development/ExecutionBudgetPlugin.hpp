#pragma once

#include <string_view>

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/ScopedConnection.hpp"

namespace haylen::platform {
class DevelopmentSession;
}

namespace haylen::lua::development {

// Times every call of the host into the engine of an app in development with the execution budget of the development session, which the script plugin gives the Lua state of the app from before its code runs until the state closed, and gives the code that stops the app the whole budget. Only an app in development has a budget, so an app that ships never hooks its Lua.
class ExecutionBudgetPlugin final : public haylen::core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.lua.ExecutionBudget";

    void define(haylen::core::PluginDefinition& definition) override;
    void start(haylen::core::Engine& engine) override;
    void stop(haylen::core::Engine& engine) override;

  private:
    haylen::platform::DevelopmentSession* session = nullptr;
    haylen::core::ScopedConnection stopping;
};

} // namespace haylen::lua::development
