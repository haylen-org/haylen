#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/lua/Module.hpp"

namespace haylen::lua::core {
class ScriptedStageHook;
}

namespace haylen::lua::modules {

// Installs `haylen.stages`, which adds Lua functions to the stages of the frame, and holds the hooks that scripts add until they leave or the app stops.
class StagesModule final : public Module {
  public:
    StagesModule();
    ~StagesModule() override;

    StagesModule(const StagesModule&) = delete;
    StagesModule& operator=(const StagesModule&) = delete;

    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.stages";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.lua";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
    void stop(haylen::core::Engine& engine) override;

    // Holds a hook that a script added, until it leaves its stage.
    void add(std::shared_ptr<core::ScriptedStageHook> hook);

  private:
    std::vector<std::shared_ptr<core::ScriptedStageHook>> hooks;
};

} // namespace haylen::lua::modules
