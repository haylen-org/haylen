#pragma once

#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

#include "core/ScriptedEffectFactory.hpp"
#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.scene`, which moves the app between its scenes, and holds the transition effects that scripts add until the app stops.
class SceneModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.scene";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.scenes";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;
    void stop(haylen::core::Engine& engine) override;

    // Keeps the factory of an effect that a script adds, which holds a Lua function, so it leaves `haylen.scenes.Effects` while the Lua state is still open.
    void keep(std::shared_ptr<lua::core::ScriptedEffectFactory> factory);

  private:
    // The factories that left go once the list doubles, which keeps adding an effect free of a walk of the list.
    static constexpr std::size_t kFirstPrune = 16;

    std::vector<std::shared_ptr<lua::core::ScriptedEffectFactory>> effects;
    std::size_t pruneAt = kFirstPrune;
};

} // namespace haylen::lua::modules
