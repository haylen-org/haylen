#pragma once

#include <string_view>

#include "core/ConnectionHandles.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/debug/DrawerClient.hpp"
#include "haylen/debug/DrawingsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::debug {

class DebugPlugin;

// The provider of `haylen.debug.Drawings`, which adds the drawers of plugins to the drawings of the debug plugin by name. A drawer leaves once it is removed or its owner ends.
class DrawingsService final : public DrawingsProvider {
  public:
    explicit DrawingsService(DebugPlugin& target) noexcept : plugin(target) {}

    // Takes the engine, whose kernel turns the owners of the contract into lifetimes, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, DrawerClient drawer, HaylenOwner owner) override;
    void remove(HaylenHandle drawer) override;
    void enable(std::string_view name) noexcept override;
    void disable(std::string_view name) noexcept override;
    [[nodiscard]] bool isEnabled(std::string_view name) noexcept override;
    void toggle() noexcept override;
    void draw(DebugDrawClient target) override;
    void drawLabel(math::Vec2 position, std::string_view text, float size, math::Color color) noexcept override;

  private:
    DebugPlugin& plugin;
    core::Engine* engine = nullptr;
    core::ConnectionHandles handles;
};

} // namespace haylen::debug
