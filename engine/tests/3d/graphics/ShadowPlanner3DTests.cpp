#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>

#include "3d/graphics/ShadowPlanner3D.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"

namespace haylen::graphics3d {

// Splits the casters of a tile of a spot light into casters of depth and transparent casters, which the transmittance map takes on a device that draws it.
class ShadowPlanner3DTest : public ::testing::Test {
  protected:
    static constexpr int kMaxImageSize = 8192;
    static constexpr math::Rect2D kPixels{2048.0F, 0.0F, 256.0F, 256.0F};

    void SetUp() override {
        MeshData3D data;
        data.positions = {{-1.0F, 0.0F, -1.0F}, {1.0F, 0.0F, -1.0F}, {0.0F, 0.0F, 1.0F}};
        data.indices = {0, 1, 2};
        mesh = Mesh3D::create(device, data);
    }

    [[nodiscard]] MeshInstance3D addAt(const Material3D& material, float x) {
        return world.add({.mesh = mesh, .materials = {material}, .transform = math::Mat4::compose({x, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    }

    [[nodiscard]] std::uint64_t prepare(const ShadowPlanner3D& with, ShadowPlanner3D::Tile& tile, ShadowPlanner3D::Slot& slot) const {
        return with.prepareLocal(tile, slot, world, spot, 0, kPixels);
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    graphics::Device device{std::make_unique<gpu::NullDevice>(), jobs};
    Mesh3D mesh;
    RenderWorld3D world;
    lighting3d::Light3D spot{.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 5.0F, 0.0F}, .direction = {0.0F, -1.0F, 0.0F}, .range = 20.0F, .outerConeAngle = 1.2F, .castsShadows = true};
    ShadowPlanner3D planner{{}, kMaxImageSize, true, true};
    ShadowPlanner3D plannerWithoutMap{{}, kMaxImageSize, true, false};
    Material3D opaque = Material3D::create();
    Material3D glass = Material3D::create({.baseColor = {1.0F, 0.2F, 0.2F, 1.0F}, .transmission = 1.0F});
    Material3D blended = Material3D::create({.baseColor = {1.0F, 1.0F, 1.0F, 0.5F}, .alphaMode = Material3D::AlphaMode::Blend});
    Material3D overlay = Material3D::create({.overlay = true});
};

// Opaque surfaces cast into the depth of the atlas and transmissive and blended ones into the transmittance map, whose part of the tile the mode of its filter tells the lit surfaces to read, while a surface of the overlay queue casts nothing.
TEST_F(ShadowPlanner3DTest, CastsTransparentSurfacesIntoTheTransmittanceMap) {
    static_cast<void>(addAt(opaque, -1.0F));
    static_cast<void>(addAt(glass, 0.0F));
    static_cast<void>(addAt(blended, 1.0F));
    static_cast<void>(addAt(overlay, 2.0F));
    ShadowPlanner3D::Tile tile;
    ShadowPlanner3D::Slot slot;
    static_cast<void>(prepare(planner, tile, slot));

    ASSERT_EQ(tile.casters.size(), 1U);
    EXPECT_EQ(tile.casters[0].place, 0U);
    ASSERT_EQ(tile.transparent.size(), 2U);
    EXPECT_EQ(slot.filter[0], ShadowPlanner3D::kPcfMode + ShadowPlanner3D::kTransmittanceMode);
}

// The programs of the transmittance map cut every material by its alpha, so a masked transmissive caster takes no mask there, and the standard surface reads there the texture that colors the light it lets through, with a mask or without one. In the atlas a masked caster takes its mask, and an opaque one reads no texture.
TEST_F(ShadowPlanner3DTest, ReadsTheTextureOfATransparentCaster) {
    MeshData3D data;
    data.positions = {{-1.0F, 0.0F, -1.0F}, {1.0F, 0.0F, -1.0F}, {0.0F, 0.0F, 1.0F}};
    data.uv0 = {{0.0F, 0.0F}, {1.0F, 0.0F}, {0.5F, 1.0F}};
    data.indices = {0, 1, 2};
    const Mesh3D textured = Mesh3D::create(device, data);
    const graphics::Texture texture = device.createTexture(2, 2, math::Color::white());
    constexpr std::uint32_t kRead = ShadowPlanner3D::kMaskBit | ShadowPlanner3D::kTextureBit | ShadowPlanner3D::kTransmittanceBit;
    for (const Material3D::AlphaMode mode : {Material3D::AlphaMode::Opaque, Material3D::AlphaMode::Mask, Material3D::AlphaMode::Hashed, Material3D::AlphaMode::Blend}) {
        const Material3D stained = Material3D::create({.baseColorTexture = texture, .alphaMode = mode, .transmission = 1.0F});
        EXPECT_EQ(ShadowPlanner3D::getCasterBits(textured, stained, true, true) & kRead, ShadowPlanner3D::kTextureBit | ShadowPlanner3D::kTransmittanceBit);
    }

    const Material3D leaf = Material3D::create({.baseColorTexture = texture, .alphaMode = Material3D::AlphaMode::Mask});
    EXPECT_EQ(ShadowPlanner3D::getCasterBits(textured, leaf, true, false) & kRead, ShadowPlanner3D::kMaskBit | ShadowPlanner3D::kTextureBit);
    const Material3D wall = Material3D::create({.baseColorTexture = texture});
    EXPECT_EQ(ShadowPlanner3D::getCasterBits(textured, wall, true, false) & kRead, 0U);
}

// A device without the map casts the shadows of transmissive surfaces into the atlas and none of blended ones, and its tiles never read the map.
TEST_F(ShadowPlanner3DTest, CastsTransmissiveSurfacesIntoTheAtlasWithoutTheMap) {
    static_cast<void>(addAt(opaque, -1.0F));
    static_cast<void>(addAt(glass, 0.0F));
    static_cast<void>(addAt(blended, 1.0F));
    ShadowPlanner3D::Tile tile;
    ShadowPlanner3D::Slot slot;
    static_cast<void>(prepare(plannerWithoutMap, tile, slot));

    EXPECT_EQ(tile.casters.size(), 2U);
    EXPECT_TRUE(tile.transparent.empty());
    EXPECT_EQ(slot.filter[0], ShadowPlanner3D::kPcfMode);
}

// A batched instance casts the shadows of its copies, so one whose batch holds no copy yet, such as an emitter of particles before its first particle, casts nothing, opaque or transparent.
TEST_F(ShadowPlanner3DTest, CastsNothingForABatchWithoutCopies) {
    const MeshInstance3D solid = addAt(opaque, -1.0F);
    const MeshInstance3D sparks = addAt(blended, 1.0F);
    world.setBatch(solid, std::span<const math::Mat4>());
    world.setBatch(sparks, std::span<const math::Mat4>());
    ShadowPlanner3D::Tile tile;
    ShadowPlanner3D::Slot slot;
    static_cast<void>(prepare(planner, tile, slot));
    EXPECT_TRUE(tile.casters.empty());
    EXPECT_TRUE(tile.transparent.empty());

    const std::array copies{math::Mat4::identity()};
    world.setBatch(solid, copies);
    world.setBatch(sparks, copies);
    static_cast<void>(prepare(planner, tile, slot));
    EXPECT_EQ(tile.casters.size(), 1U);
    EXPECT_EQ(tile.transparent.size(), 1U);
}

// The color of the tint of a transparent caster changes the light it lets through, so it changes the digest of its tile, while that of an opaque caster does not.
TEST_F(ShadowPlanner3DTest, DrawsATileAgainWhenTheTintOfATransparentCasterChanges) {
    const MeshInstance3D wall = addAt(opaque, -1.0F);
    const MeshInstance3D pane = addAt(glass, 0.0F);
    ShadowPlanner3D::Tile tile;
    ShadowPlanner3D::Slot slot;
    const std::uint64_t first = prepare(planner, tile, slot);

    world.setTint(wall, {0.5F, 0.5F, 0.5F, 1.0F});
    EXPECT_EQ(prepare(planner, tile, slot), first);

    world.setTint(pane, {0.2F, 1.0F, 0.2F, 1.0F});
    EXPECT_NE(prepare(planner, tile, slot), first);
}

// The copies of a batch cast the shadow of their instance, so new copies change the digest of its tile, and a batch whose copies are all hidden casts nothing.
TEST_F(ShadowPlanner3DTest, DrawsATileAgainWhenTheCopiesOfABatchChange) {
    const MeshInstance3D crowd = addAt(opaque, 0.0F);
    Copies3D copies{.transforms = {math::Mat4::identity(), math::Mat4::identity()}};
    world.setBatch(crowd, copies);
    ShadowPlanner3D::Tile tile;
    ShadowPlanner3D::Slot slot;
    const std::uint64_t first = prepare(planner, tile, slot);
    EXPECT_EQ(prepare(planner, tile, slot), first);

    copies.visible = {1, 0};
    world.setBatch(crowd, copies);
    EXPECT_NE(prepare(planner, tile, slot), first);
    EXPECT_EQ(tile.casters.size(), 1U);

    copies.visible = {0, 0};
    world.setBatch(crowd, copies);
    static_cast<void>(prepare(planner, tile, slot));
    EXPECT_TRUE(tile.casters.empty());
}

} // namespace haylen::graphics3d
