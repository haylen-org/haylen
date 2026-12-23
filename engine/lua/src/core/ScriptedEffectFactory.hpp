#pragma once

#include <memory>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/scenes/EffectFactoryProvider.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua::core {

// The factory of an effect that a script adds by name with `scene.addEffect`, which calls the function of the script with the options of every change that names the effect and lends the table that it returns as the effect. It stays in `haylen.scenes.Effects` until its connection ends, and makes no effect while the connection is blocked or once the owner of the function is gone.
class ScriptedEffectFactory final : public haylen::scenes::EffectFactoryProvider, public haylen::core::Connection::Link {
  public:
    ScriptedEffectFactory(std::shared_ptr<lua::Owners::Function> factory, lua_State* L) noexcept;

    // Takes the connection of the owner that the factory is added under, whose end takes it out of the registry.
    void attach(haylen::core::Connection value) noexcept {
        added = std::move(value);
    }

    [[nodiscard]] haylen::scenes::TransitionClient make(const haylen::scenes::ScenesClient::EffectOptions& options) override;

    void disconnect() override;
    [[nodiscard]] bool isConnected() const noexcept override {
        return added.isConnected();
    }
    void setBlocked(bool value) override {
        blocked = value;
    }
    [[nodiscard]] bool isBlocked() const noexcept override {
        return blocked;
    }

  private:
    std::shared_ptr<lua::Owners::Function> function;
    lua_State* state;
    haylen::core::Connection added;
    bool blocked = false;
};

} // namespace haylen::lua::core
