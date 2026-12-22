#pragma once

#include <memory>
#include <string>

#include "haylen/core/TweenMotion.hpp"
#include "haylen/core/Variant.hpp"
#include "runtime/Owners.hpp"

struct lua_State;

namespace haylen::lua::core {

// The shape of one value of a tween that Lua functions compute, for a motion or an interpolator that a script added: `evaluate(from, to, progress, parameters)` returns the value, of the kind of its start, and `distance(from, to, parameters)`, when the script gives one, how far the value travels. The functions live while the owner that added them lives.
class ScriptedMotion final : public haylen::core::TweenMotion::Shape {
  public:
    // The functions that a motion or an interpolator of a script holds, shared by every value that follows it.
    struct Functions {
        // Names what the functions belong to in the errors, such as `motion "spring"` or `interpolator "steps"`.
        std::string label;
        std::shared_ptr<const lua::Owners::Function> evaluate;
        std::shared_ptr<const lua::Owners::Function> distance;
    };

    ScriptedMotion(lua_State* L, std::shared_ptr<const Functions> held, haylen::core::Variant values) noexcept : main(L), functions(std::move(held)), parameters(std::move(values)) {}

    [[nodiscard]] haylen::core::Variant evaluate(const haylen::core::Variant& from, const haylen::core::Variant& to, float progress) const override;
    [[nodiscard]] float getDistance(const haylen::core::Variant& from, const haylen::core::Variant& to) const override;

  private:
    // Pushes the function, or raises an error that names the motion or the interpolator once its owner ended.
    void push(lua_State* L, const lua::Owners::Function& function) const;

    lua_State* main;
    std::shared_ptr<const Functions> functions;
    haylen::core::Variant parameters;
};

} // namespace haylen::lua::core
