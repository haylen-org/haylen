#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "3d/graphics/ShadowPlanner3D.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/CopyBlocks3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/Quality3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"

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
        return with.prepareLocal(tile, slot, world, spot, Quality3D::Shadows{}, 0, kPixels);
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    graphics::Device device{std::make_unique<gpu::NullDevice>(), jobs};
    Mesh3D mesh;
    RenderWorld3D world;
    lighting3d::Light3D spot{.type = lighting3d::Light3D::Type::Spot, .position = {0.0F, 5.0F, 0.0F}, .direction = {0.0F, -1.0F, 0.0F}, .range = 20.0F, .outerConeAngle = 1.2F, .castsShadows = true};
    ShadowPlanner3D planner{device, {}, kMaxImageSize, true, true};
    ShadowPlanner3D plannerWithoutMap{device, {}, kMaxImageSize, true, false};
    Material3D opaque = Material3D::create();
    Material3D glass = Material3D::create({.baseColor = {1.0F, 0.2F, 0.2F, 1.0F}, .transmission = 1.0F});
    Material3D blended = Material3D::create({.baseColor = {1.0F, 1.0F, 1.0F, 0.5F}, .alphaMode = Material3D::AlphaMode::Blend});
    Material3D overlay = Material3D::create({.overlay = true});
};

// The shadow maps take the texels asked for, or the most whose atlas fits the images of the device, while the layers of the light over the atlas keep one size, so a tile covers the same part of them at every size.
TEST_F(ShadowPlanner3DTest, FitsTheAtlasToTheDeviceAndKeepsTheLayersOverIt) {
    ShadowPlanner3D modest{device, {}, 4096, true, true};
    for (const auto& [asked, given, ratio] : {std::tuple{1024, 1024, 2.0F}, {2048, 1024, 2.0F}, {512, 512, 1.0F}, {256, 256, 0.5F}}) {
        modest.resize(asked);
        EXPECT_EQ(modest.getAtlasWidth(), given * 4) << asked;
        EXPECT_EQ(modest.isReduced(), given < asked) << asked;
        EXPECT_EQ(modest.getLayerWidth(), 2048) << asked;
        EXPECT_FLOAT_EQ(modest.getLayerRatio(), ratio) << asked;
        const auto side = static_cast<float>(given);
        EXPECT_EQ(modest.getLayerPixels({side * 2.0F, 0.0F, side, side}), (math::Rect2D{1024.0F, 0.0F, 512.0F, 512.0F})) << asked;
    }

    planner.resize(2048);
    EXPECT_EQ(planner.getAtlasWidth(), 8192);
    EXPECT_FALSE(planner.isReduced());
}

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

// An opaque caster that glows or changes its color keeps its shadow, while what its shadow shows, such as the faces that cast and the cut of its alpha, draws the tile again, and so does any change of a transparent caster.
TEST_F(ShadowPlanner3DTest, KeepsATileWhileAnOpaqueCasterChangesOnlyItsLight) {
    static_cast<void>(addAt(opaque, -1.0F));
    ShadowPlanner3D::Tile tile;
    ShadowPlanner3D::Slot slot;
    std::uint64_t last = prepare(planner, tile, slot);

    Material3D::Options options = opaque.getOptions();
    options.baseColor = {0.9F, 0.1F, 0.1F, 1.0F};
    options.emissiveColor = math::Color::white();
    options.emissiveStrength = 4.0F;
    options.roughness = 0.1F;
    options.renderOrder = 3;
    opaque.setOptions(options);
    EXPECT_EQ(prepare(planner, tile, slot), last);

    options.shadowFaces = Material3D::ShadowFaces::Back;
    opaque.setOptions(options);
    EXPECT_NE(prepare(planner, tile, slot), last);
    last = prepare(planner, tile, slot);

    options.alphaMode = Material3D::AlphaMode::Mask;
    options.baseColor.a = 0.4F;
    opaque.setOptions(options);
    EXPECT_NE(prepare(planner, tile, slot), last);
    last = prepare(planner, tile, slot);

    static_cast<void>(addAt(glass, 0.0F));
    last = prepare(planner, tile, slot);
    Material3D::Options tinted = glass.getOptions();
    tinted.baseColor.r = 0.2F;
    glass.setOptions(tinted);
    EXPECT_NE(prepare(planner, tile, slot), last);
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

// The blocks of a batch cast at the levels that the views drew them at, so no copy shades itself with another shape, and a block that changes its level draws its tile again.
TEST_F(ShadowPlanner3DTest, CastsTheBlocksOfABatchAtTheLevelsOfTheirSurfaces) {
    MeshData3D data;
    data.positions = {{-1.0F, 0.0F, -1.0F}, {1.0F, 0.0F, -1.0F}, {0.0F, 0.0F, 1.0F}};
    data.indices = {0, 1, 2};
    data.lods = {{.screenSize = 0.5F, .submeshes = {{.firstIndex = 0, .indexCount = 3}}}};
    const MeshInstance3D crowd = world.add({.mesh = Mesh3D::create(device, data), .materials = {opaque}});
    std::vector<math::Mat4> copies;
    for (std::size_t copy = 0; copy < CopyBlocks3D::kMinCopies * 2; ++copy) {
        copies.push_back(math::Mat4::compose({copy % 2 == 0 ? -1.0F : 1.0F, 0.0F, static_cast<float>(copy) * 0.01F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    }

    world.setBatch(crowd, copies);
    world.prepareCopyBlocks(copies.size());
    ASSERT_EQ(world.getBlocked().size(), 1U);
    ShadowPlanner3D::Tile tile;
    ShadowPlanner3D::Slot slot;
    const std::uint64_t first = prepare(planner, tile, slot);
    EXPECT_EQ(tile.casters.size(), 1U);

    world.keepBlockLevels(world.getBlocked().front(), std::array<std::uint8_t, 2>{0, 1});
    const std::uint64_t second = prepare(planner, tile, slot);
    EXPECT_NE(second, first);
    ASSERT_EQ(tile.casters.size(), 2U);
    EXPECT_NE(tile.casters[0].level, tile.casters[1].level);

    world.keepBlockLevels(world.getBlocked().front(), std::array<std::uint8_t, 2>{1, 0});
    EXPECT_NE(prepare(planner, tile, slot), second);
}

// The texels of the cascades of the sun stand in the world, so a move of the origin by any distance leaves every point on the same part of its texel and no edge of a shadow crawls.
TEST_F(ShadowPlanner3DTest, KeepsTheTexelsOfTheSunInPlaceAsTheOriginMoves) {
    const lighting3d::Light3D sun{.type = lighting3d::Light3D::Type::Directional, .direction = {0.4F, -1.0F, 0.3F}, .castsShadows = true};
    const math::DVec3 offset{37.31, 0.0, -11.77};
    static_cast<void>(addAt(opaque, 40.0F));
    Camera3D camera;
    camera.position = {40.0F, 3.0F, 8.0F};
    // clang-format off
    const auto place = [&](math::Vec3 point) {
        const math::Mat4 projection = camera.getProjectionMatrix({1280.0F, 720.0F}, math::Mat4::DepthRange::ZeroToOne, true);
        ShadowPlanner3D::Plan plan;
        planner.begin(plan, camera, Quality3D::Shadows{}, {});
        EXPECT_GT(planner.addSun(plan, world, camera, projection, camera.getViewMatrix(), sun), 0.0F);
        const math::Vec4 clip = plan.cascades[0].viewProjection * math::Vec4{point.x, point.y, point.z, 1.0F};
        return math::Vec2{clip.x, clip.y} * (static_cast<float>(planner.getAtlasHeight()) * 0.25F);
    };
    // clang-format on

    const math::Vec2 before = place({40.0F, 0.0F, 0.0F});
    world.setOrigin(world.getOrigin() + offset);
    camera.shiftOrigin(offset);
    const math::Vec2 after = place(offset.rebase(math::Vec3{40.0F, 0.0F, 0.0F}));
    const float across = (after.x - before.x) - std::round(after.x - before.x);
    const float up = (after.y - before.y) - std::round(after.y - before.y);
    EXPECT_NEAR(across, 0.0F, 0.05F);
    EXPECT_NEAR(up, 0.0F, 0.05F);
}

// A camera that turns in place keeps every cascade on the grid of its texels, however far from the zero of the world it stands, so a point of the world moves by whole texels and the edges of its shadow never crawl, except along a side of a cascade that takes another size to fit what the view holds.
TEST_F(ShadowPlanner3DTest, KeepsTheTexelsOfTheSunInPlaceAsTheCameraTurns) {
    constexpr int kTurns = 48;
    const lighting3d::Light3D sun{.type = lighting3d::Light3D::Type::Directional, .direction = {0.4F, -1.0F, 0.3F}, .castsShadows = true};
    world.setOrigin({120000.3, 0.0, -45000.7});
    for (const float x : {-6.0F, 0.0F, 6.0F}) {
        static_cast<void>(addAt(opaque, x));
    }

    Camera3D camera;
    camera.position = {0.0F, 3.0F, 8.0F};
    std::array<math::Vec2, ShadowPlanner3D::kCascades> before{};
    std::array<math::Vec2, ShadowPlanner3D::kCascades> sizes{};
    int compared = 0;
    for (int turn = 0; turn <= kTurns; ++turn) {
        camera.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), static_cast<float>(turn) * 0.01F);
        const math::Mat4 projection = camera.getProjectionMatrix({1280.0F, 720.0F}, math::Mat4::DepthRange::ZeroToOne, true);
        ShadowPlanner3D::Plan plan;
        planner.begin(plan, camera, Quality3D::Shadows{}, {});
        ASSERT_GT(planner.addSun(plan, world, camera, projection, camera.getViewMatrix(), sun), 0.0F);
        for (std::size_t cascade = 0; cascade < plan.cascadeCount; ++cascade) {
            const math::Mat4& lookup = plan.cascades[cascade].viewProjection;
            const math::Vec4 clip = lookup * math::Vec4{1.0F, 0.0F, 1.0F, 1.0F};
            const math::Vec2 place = math::Vec2{clip.x, clip.y} * (static_cast<float>(planner.getAtlasHeight()) * 0.25F);
            const math::Vec2 size{2.0F / lookup.getRow(0).getXyz().getLength(), 2.0F / lookup.getRow(1).getXyz().getLength()};
            const math::Vec2 moved = place - before[cascade];
            if (turn > 0 && std::abs(size.x - sizes[cascade].x) < 1e-4F * size.x) {
                EXPECT_NEAR(moved.x, std::round(moved.x), 0.05F) << "Cascade " << cascade << " at turn " << turn;
                ++compared;
            }

            if (turn > 0 && std::abs(size.y - sizes[cascade].y) < 1e-4F * size.y) {
                EXPECT_NEAR(moved.y, std::round(moved.y), 0.05F) << "Cascade " << cascade << " at turn " << turn;
                ++compared;
            }

            before[cascade] = place;
            sizes[cascade] = size;
        }
    }

    EXPECT_GT(compared, kTurns * static_cast<int>(ShadowPlanner3D::kCascades));
}

// The texels of a sun that passes near the zenith turn no faster than the sun itself, so the edges of the shadows do not flicker around noon.
TEST_F(ShadowPlanner3DTest, TurnsTheTexelsOfTheSunNoFasterThanTheSunMoves) {
    constexpr int kSteps = 100;
    constexpr float kLean = 0.2F;
    static_cast<void>(addAt(opaque, 0.0F));
    Camera3D camera;
    camera.position = {0.0F, 3.0F, 8.0F};
    const math::Mat4 projection = camera.getProjectionMatrix({1280.0F, 720.0F}, math::Mat4::DepthRange::ZeroToOne, true);
    math::Vec3 beforeAxis{};
    math::Vec3 beforeDirection{};
    for (int step = 0; step <= kSteps; ++step) {
        const float angle = math::Math::kPi * (0.3F + 0.4F * static_cast<float>(step) / static_cast<float>(kSteps));
        const math::Vec3 direction = math::Vec3{std::cos(angle), -std::sin(angle), -kLean}.getNormalized();
        const lighting3d::Light3D sun{.type = lighting3d::Light3D::Type::Directional, .direction = direction, .castsShadows = true};
        ShadowPlanner3D::Plan plan;
        planner.begin(plan, camera, Quality3D::Shadows{}, {});
        ASSERT_GT(planner.addSun(plan, world, camera, projection, camera.getViewMatrix(), sun), 0.0F);
        const math::Vec3 axis = plan.cascades[0].viewProjection.getRow(0).getXyz().getNormalized();
        if (step > 0) {
            EXPECT_LE(math::Vec3::distance(axis, beforeAxis), math::Vec3::distance(direction, beforeDirection) * 1.1F) << "Step " << step;
        }

        beforeAxis = axis;
        beforeDirection = direction;
    }
}

// The part of a cascade that blends into the next one lies inside the tile of the next one too, at every edge of the view, so the blend mixes two shadows of the same place.
TEST_F(ShadowPlanner3DTest, CoversWhereACascadeBlendsWithTheNextOne) {
    const lighting3d::Light3D sun{.type = lighting3d::Light3D::Type::Directional, .direction = {0.0F, -1.0F, 0.0F}, .castsShadows = true, .shadowCascades = 3, .shadowCascadeBlend = 0.5F};
    Camera3D camera;
    camera.position = {0.0F, 3.0F, 0.0F};
    for (const float turn : {0.0F, 1.5F, 3.0F, 4.5F}) {
        camera.rotation = math::Quat::fromAxisAngle(math::Vec3::up(), turn);
        const math::Mat4 projection = camera.getProjectionMatrix({1280.0F, 720.0F}, math::Mat4::DepthRange::ZeroToOne, true);
        ShadowPlanner3D::Plan plan;
        planner.begin(plan, camera, Quality3D::Shadows{}, {});
        static_cast<void>(planner.addSun(plan, world, camera, projection, camera.getViewMatrix(), sun));
        ASSERT_EQ(plan.cascadeCount, 3U);
        float start = camera.nearPlane;
        for (std::size_t cascade = 0; cascade + 1 < plan.cascadeCount; ++cascade) {
            const float end = plan.block.splits[cascade];
            const math::Vec3 middle = camera.position + camera.getForward() * (end - (end - start) * sun.shadowCascadeBlend);
            const math::Vec4 clip = plan.cascades[cascade + 1].viewProjection * math::Vec4{middle.x, middle.y, middle.z, 1.0F};
            EXPECT_LE(std::max(std::abs(clip.x), std::abs(clip.y)), 1.0F) << "Cascade " << cascade << " at a turn of " << turn;
            start = end;
        }
    }
}

// The copies of a batch take shadows wherever they stand, so the cascade of their part of the view covers them besides the mesh that the camera sees at the origin.
TEST_F(ShadowPlanner3DTest, CoversTheCopiesOfABatch) {
    const lighting3d::Light3D sun{.type = lighting3d::Light3D::Type::Directional, .direction = {0.0F, -1.0F, 0.0F}, .castsShadows = true, .shadowCascades = 1, .shadowDistance = 60.0F};
    const math::Vec3 far{12.0F, 0.0F, -20.0F};
    static_cast<void>(addAt(opaque, 0.0F));
    const std::array copies{math::Mat4::compose(far, math::Quat::identity(), {1.0F, 1.0F, 1.0F})};
    world.setBatch(addAt(opaque, 0.0F), copies);
    Camera3D camera;
    camera.position = {0.0F, 3.0F, 8.0F};
    const math::Mat4 projection = camera.getProjectionMatrix({1280.0F, 720.0F}, math::Mat4::DepthRange::ZeroToOne, true);
    ShadowPlanner3D::Plan plan;
    planner.begin(plan, camera, Quality3D::Shadows{}, {});
    ASSERT_GT(planner.addSun(plan, world, camera, projection, camera.getViewMatrix(), sun), 0.0F);
    const math::Vec4 clip = plan.cascades[0].viewProjection * math::Vec4{far.x, far.y, far.z, 1.0F};
    EXPECT_LE(std::max(std::abs(clip.x), std::abs(clip.y)), 1.0F);
}

// While the renderer lowers the quality the cascades take a part of their texels, unless their light names them itself.
TEST_F(ShadowPlanner3DTest, DrawsTheCascadesWithThePartOfTheirTexelsThatTheViewLeaves) {
    static_cast<void>(addAt(opaque, 0.0F));
    lighting3d::Light3D sun{.type = lighting3d::Light3D::Type::Directional, .direction = {0.4F, -1.0F, 0.3F}, .castsShadows = true};
    const Camera3D camera;
    const math::Mat4 projection = camera.getProjectionMatrix({1280.0F, 720.0F}, math::Mat4::DepthRange::ZeroToOne, true);
    for (const auto& [own, side] : {std::pair{std::optional<int>(), 512.0F}, {std::optional(1024), 1024.0F}}) {
        sun.shadowMapSize = own;
        ShadowPlanner3D::Plan plan;
        planner.begin(plan, camera, Quality3D::Shadows{}, {.sun = 0.5F});
        ASSERT_GT(planner.addSun(plan, world, camera, projection, camera.getViewMatrix(), sun), 0.0F);
        EXPECT_EQ(plan.cascades[0].pixels.width, side);
        EXPECT_EQ(plan.sunFollows, !own.has_value());
    }
}

// Particles that nothing holds may be anywhere, so their bounds change neither the size nor the depth of the cascades, which would blur and lift every other shadow, while they still cast.
TEST_F(ShadowPlanner3DTest, KeepsTheCascadesForACasterWithoutBounds) {
    const lighting3d::Light3D sun{.type = lighting3d::Light3D::Type::Directional, .direction = {0.4F, -1.0F, 0.3F}, .castsShadows = true};
    static_cast<void>(addAt(opaque, 0.0F));
    Camera3D camera;
    camera.position = {0.0F, 3.0F, 8.0F};
    const math::Mat4 projection = camera.getProjectionMatrix({1280.0F, 720.0F}, math::Mat4::DepthRange::ZeroToOne, true);
    ShadowPlanner3D::Plan before;
    planner.begin(before, camera, Quality3D::Shadows{}, {});
    ASSERT_GT(planner.addSun(before, world, camera, projection, camera.getViewMatrix(), sun), 0.0F);

    constexpr float kReach = RenderWorld3D::kBoundless;
    MeshData3D data;
    data.positions = {{-1.0F, 0.0F, -1.0F}, {1.0F, 0.0F, -1.0F}, {0.0F, 0.0F, 1.0F}};
    data.indices = {0, 1, 2};
    const Mesh3D loose = Mesh3D::create(device, data, {.bounds = math::Box3D{{-kReach, -kReach, -kReach}, {kReach, kReach, kReach}}});
    static_cast<void>(world.add({.mesh = loose, .materials = {opaque}}));
    ShadowPlanner3D::Plan after;
    planner.begin(after, camera, Quality3D::Shadows{}, {});
    ASSERT_GT(planner.addSun(after, world, camera, projection, camera.getViewMatrix(), sun), 0.0F);
    for (std::size_t cascade = 0; cascade < before.cascadeCount; ++cascade) {
        EXPECT_EQ(after.cascades[cascade].viewProjection, before.cascades[cascade].viewProjection);
        EXPECT_EQ(after.cascades[cascade].casters.size(), before.cascades[cascade].casters.size() + 1U);
    }
}

} // namespace haylen::graphics3d
