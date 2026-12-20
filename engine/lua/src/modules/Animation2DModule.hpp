#pragma once

#include <string_view>

#include "haylen/2d/graphics/SkeletonRenderer2D.hpp"
#include "haylen/lua/Module.hpp"

namespace haylen::lua::modules {

// Installs `haylen.animation2d` and how atlases and skeletons reach Lua as assets, and keeps the skeleton renderer that draws the skeletons of Lua.
class Animation2DModule final : public Module {
  public:
    [[nodiscard]] std::string_view getName() const noexcept override {
        return "haylen.animation2d";
    }
    [[nodiscard]] std::string_view getPlugin() const noexcept override {
        return "haylen.animation2d";
    }
    void install(haylen::core::Engine& engine, lua_State* L) override;

    [[nodiscard]] haylen::graphics2d::SkeletonRenderer2D& getSkeletonRenderer() noexcept {
        return skeletonRenderer;
    }

  private:
    haylen::graphics2d::SkeletonRenderer2D skeletonRenderer;
};

} // namespace haylen::lua::modules
