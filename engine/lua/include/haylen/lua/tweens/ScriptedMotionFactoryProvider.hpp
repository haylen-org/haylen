// The command "haylen engine contract" generates this file from `engine/contract`, and the digest of the rest of the file is `d2d6386c173a63f11bda75ff91cddace6f9264c8083209fcd735e46a3b3cacb4`.
#pragma once

#include <lua.hpp>
#include <memory>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/ContractValues.hpp"
#include "haylen/lua/Reference.hpp"
#include "haylen/lua/ScriptedProvider.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/lua/tweens/ScriptedMotionProvider.hpp"
#include "haylen/tweens/MotionClient.hpp"
#include "haylen/tweens/MotionFactoryProvider.hpp"

namespace haylen::lua::tweens {

// The provider of the interface `haylen.tweens.MotionFactory` that a Lua table gives, calling the method of the table with the name of each function. Makes the motions of one kind that a plugin adds by name, which a tween names in `motion` with the parameters of `motionParameters`.
class ScriptedMotionFactoryProvider final : public haylen::tweens::MotionFactoryProvider, public haylen::lua::ScriptedProvider {
  public:
    ScriptedMotionFactoryProvider() noexcept : ScriptedProvider(kName) {}

    static constexpr std::string_view kName = "haylen.tweens.MotionFactory";

    [[nodiscard]] HaylenObject getProvidedObject() noexcept override {
        return getObject();
    }

    [[nodiscard]] haylen::tweens::MotionClient make(const haylen::core::Variant& parameters) override {
        haylen::tweens::MotionClient result{};
        // clang-format off
        runMethod("make", [&](lua_State* L) {
            haylen::lua::VariantConverter::push(L, parameters);
            callMethod(L, 1, 1);
            result = readTweensMotionObject(L, -1, objects);
        });
        // clang-format on
        return result;
    }

  protected:
    void unbindObjects() noexcept override {
        objects.unbindProviders();
    }

  private:
    [[nodiscard]] static haylen::tweens::MotionClient readTweensMotionObject(lua_State* L, int index, haylen::lua::ContractValues::Storage& storage) {
        HaylenObject object{};
        if (haylen::lua::ContractValues::testObject(L, index, "haylen.tweens.Motion", object)) {
            return haylen::tweens::MotionClient(object);
        }
        if (lua_istable(L, index)) {
            auto provider = std::make_unique<haylen::lua::tweens::ScriptedMotionProvider>();
            provider->bindTable(haylen::lua::Reference(L, index));
            const HaylenObject made = provider->getProvidedObject();
            storage.keepUntilRelease(std::move(provider));
            return haylen::tweens::MotionClient(made);
        }
        haylen::lua::ContractValues::refuseObject(L, index, "haylen.tweens.Motion", true);
        return haylen::tweens::MotionClient();
    }

    haylen::lua::ContractValues::Storage objects;
};

} // namespace haylen::lua::tweens
