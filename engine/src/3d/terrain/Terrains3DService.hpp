#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <string_view>

#include "core/OwnedEntries.hpp"
#include "haylen/3d/graphics/Materials3DClient.hpp"
#include "haylen/3d/terrain/Terrain3D.hpp"
#include "haylen/3d/terrain/Terrains3DProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::terrain3d {

class Terrain3DPlugin;

// The provider of `haylen.terrain3d.Terrains3D`, which keeps the terrains of plugins by their handles until they are released or their owners end and gives them to the components of nodes.
class Terrains3DService final : public Terrains3DProvider {
  public:
    explicit Terrains3DService(const Terrain3DPlugin& terrainPlugin) noexcept : plugin(terrainPlugin) {}

    // Takes the engine and the materials of plugins once the plugin starts.
    void start(core::Engine& owner, HaylenObject materialsObject) noexcept {
        engine = &owner;
        materials = graphics3d::Materials3DClient(materialsObject);
    }

    void stop() {
        terrains.clear();
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Terrains3DClient::Options& options) override;
    [[nodiscard]] Terrains3DClient::Description describe(HaylenHandle terrain) override;
    void setPosition(HaylenHandle terrain, math::Vec3 position) override;
    void setOfComponent(HaylenHandle terrain, std::uint64_t tree, std::uint64_t node) override;
    [[nodiscard]] HaylenHandle getOfComponent(std::uint64_t tree, std::uint64_t node, HaylenOwner owner) override;
    void setMaterialOfComponent(HaylenHandle material, std::uint64_t tree, std::uint64_t node) override;
    void readRegion(HaylenHandle terrain, const Terrains3DClient::Region& region, const Terrains3DClient::Samples& samples) override;
    void writeRegion(HaylenHandle terrain, const Terrains3DClient::Region& region, const Terrains3DClient::Samples& samples, const Terrains3DClient::Samples& before) override;
    [[nodiscard]] Terrains3DClient::Region findBrushed(HaylenHandle terrain, const Terrains3DClient::Brush& brush) override;
    void applyBrush(HaylenHandle terrain, const Terrains3DClient::Brush& brush) override;
    [[nodiscard]] float getHeight(HaylenHandle terrain, float x, float z) override;
    [[nodiscard]] math::Vec3 getNormal(HaylenHandle terrain, float x, float z) override;
    [[nodiscard]] Terrains3DClient::Hit raycast(HaylenHandle terrain, math::Vec3 origin, math::Vec3 direction, float maxDistance) override;
    [[nodiscard]] HaylenInstance getInstance(HaylenHandle terrain) override;
    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) override;
    void release(HaylenHandle terrain) override;

  private:
    // The memory of the views of a call, an empty list for a kind that it leaves out.
    struct Views {
        std::span<float> heights{};
        std::span<std::uint8_t> holes{};
        std::span<std::uint8_t> weights{};
        std::span<std::uint8_t> density{};
    };

    [[nodiscard]] HaylenHandle add(std::shared_ptr<Terrain3D> terrain, HaylenOwner owner);
    [[nodiscard]] const std::shared_ptr<Terrain3D>& find(HaylenHandle terrain) const;

    // The region with the numbers that a terrain takes, whose bounds the terrain checks.
    [[nodiscard]] static Terrain3D::Block toBlock(const Terrains3DClient::Region& region) noexcept;
    [[nodiscard]] static Terrain3D::Brush toBrush(const Terrains3DClient::Brush& brush);

    // Reads the views of the samples of a region. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a view of another size than its kind takes.
    [[nodiscard]] static Views readViews(const Terrain3D& terrain, const Terrain3D::Block& block, const Terrains3DClient::Samples& samples);
    static void checkSize(std::size_t given, std::size_t expected, std::string_view what);
    static void copy(const Terrain3D::Edit& edit, const Views& views);

    const Terrain3DPlugin& plugin;
    core::Engine* engine = nullptr;
    graphics3d::Materials3DClient materials{};
    core::OwnedEntries<std::shared_ptr<Terrain3D>> terrains{[](const std::shared_ptr<Terrain3D>&) {}};

    // The samples of the last calls, whose storage the next ones reuse, so a plugin that digs in every frame allocates nothing.
    Terrain3D::Edit given;
    Terrain3D::Edit held;
};

} // namespace haylen::terrain3d
