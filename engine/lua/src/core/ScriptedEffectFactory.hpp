#pragma once

#include <memory>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"
#include "haylen/scenes/EffectFactoryProvider.hpp"
#include "haylen/scenes/EffectsClient.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua::core {

// The factory of an effect that a script adds by name with `scene.addEffect`, which calls the function of the script with the options of every change that names the effect and lends the table that it returns as the effect. It stays in `haylen.scenes.Effects` until its connection ends, and makes no effect while the connection is blocked or once the owner of the function is gone.
class ScriptedEffectFactory final : public haylen::scenes::EffectFactoryProvider, public haylen::core::Connection::Link {
  public:
    ScriptedEffectFactory(haylen::scenes::EffectsClient registry, std::shared_ptr<lua::Owners::Function> factory, lua_State* L) noexcept;

    // Takes the handle that the registry answered for the factory.
    void attach(HaylenHandle value) noexcept {
        handle = value;
    }

    [[nodiscard]] haylen::scenes::TransitionClient make(const haylen::scenes::ScenesClient::EffectOptions& options) override;

    void disconnect() override;
    [[nodiscard]] bool isConnected() const noexcept override {
        return handle != 0;
    }
    void setBlocked(bool value) override {
        blocked = value;
    }
    [[nodiscard]] bool isBlocked() const noexcept override {
        return blocked;
    }

  private:
    haylen::scenes::EffectsClient effects;
    std::shared_ptr<lua::Owners::Function> function;
    lua_State* state;
    HaylenHandle handle = 0;
    bool blocked = false;
};

} // namespace haylen::lua::core
