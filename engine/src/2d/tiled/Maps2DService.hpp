#pragma once

#include <string_view>

#include "core/SharedEntries.hpp"
#include "haylen/2d/tiled/Map2D.hpp"
#include "haylen/2d/tiled/Maps2DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Variant.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::tiled {

// The provider of `haylen.tiled.Maps2D`, which holds the maps of plugins by their handles. A map stays loaded until it is released or its owner ends.
class Maps2DService final : public Maps2DProvider {
  public:
    // Takes the engine, whose assets load the maps and whose kernel turns the owners of the contract into lifetimes, once the plugin starts.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
        maps.start(owner);
    }

    // Lets every map go once the plugin stops.
    void stop() {
        maps.stop();
    }

    [[nodiscard]] HaylenHandle load(std::string_view path, HaylenOwner owner) override;
    void release(HaylenHandle map) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle map) override;
    [[nodiscard]] Maps2DClient::Info getInfo(HaylenHandle map) override;
    [[nodiscard]] std::uint32_t getTile(HaylenHandle map, std::string_view layer, std::int32_t column, std::int32_t row) override;
    void setTile(HaylenHandle map, std::string_view layer, std::int32_t column, std::int32_t row, std::uint32_t gid) override;
    void getObjects(HaylenHandle map, std::string_view layer, HaylenSink objects) override;
    [[nodiscard]] const core::Variant& getProperty(HaylenHandle map, std::string_view name) override;
    [[nodiscard]] math::Vec2 cellToWorld(HaylenHandle map, std::int32_t column, std::int32_t row) override;
    [[nodiscard]] Maps2DClient::Cell worldToCell(HaylenHandle map, math::Vec2 position) override;

  private:
    // Returns the map of a handle, and throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released or whose owner ended.
    [[nodiscard]] Map2D& find(HaylenHandle map) const;

    core::Engine* engine = nullptr;
    core::SharedEntries<Map2D> maps{"map"};

    // What the answer of the last call points into, until the next call.
    core::Variant property;
};

} // namespace haylen::tiled
