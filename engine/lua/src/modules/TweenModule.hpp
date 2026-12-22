#pragma once

#include <cstddef>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Tween.hpp"
#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.tween`, which animates values and properties over time, and follows the tweens that scripts play through `haylen.tweens.Tweens`.
class TweenModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.tween";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.tweens";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;

    // Follows a tween that a script played, so `tween.cancelTarget` reaches it whichever service plays it.
    void keep(const std::shared_ptr<haylen::core::Tween>& tween);

    // Cancels every tween that scripts played, or tween inside their timelines, that animates the target.
    void cancelTarget(const haylen::core::Lifetime& target);

  private:
    // The tweens that ended leave the list once it doubled since the last time they left, so following a tween costs a constant time on average.
    static constexpr std::size_t kFirstPrune = 64;

    std::vector<std::weak_ptr<haylen::core::Tween>> played;
    std::size_t pruneAt = kFirstPrune;
};

} // namespace haylen::lua::modules
