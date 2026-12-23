#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <numbers>
#include <optional>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Volume3D.hpp"
#include "haylen/3d/graphics/VolumeData3D.hpp"
#include "haylen/3d/nodes/Node3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/FloatRange.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Ray3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/nodes/Component.hpp"
#include "haylen/nodes/NodesPlugin.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Holds values in volumes, shows them in a render world and sends rays at them.
class Volume3DTest : public ::testing::Test {
  protected:
    static constexpr int kSide = 4;

    // A KTX2 file of a volume in bytes, whose half of the smallest x is empty and whose other half is full, after the 80 bytes of the header and the 24 of its one level.
    [[nodiscard]] static std::string makeFile() {
        constexpr std::uint32_t kValues = kSide * kSide * kSide;
        constexpr std::uint32_t kStart = 104;
        constexpr std::array<std::uint32_t, 9> kShape{9, 1, kSide, kSide, kSide, 0, 1, 1, 0};
        std::string file("\xABKTX 20\xBB\r\n\x1A\n", 12);
        // clang-format off
        const auto write = [&file](std::uint32_t word, int bytes) {
            for (int byte = 0; byte < bytes; ++byte) {
                file.push_back(static_cast<char>(byte < 4 ? (word >> (8 * byte)) & 0xFFU : 0U));
            }
        };
        // clang-format on
        for (const std::uint32_t word : kShape) {
            write(word, 4);
        }

        file.resize(80, '\0');
        for (const std::uint32_t number : {kStart, kValues, kValues}) {
            write(number, 8);
        }

        for (std::uint32_t cell = 0; cell < kValues; ++cell) {
            file.push_back(cell % kSide < kSide / 2 ? '\0' : '\xFF');
        }

        return file;
    }

    // A ray from 5 meters in front of the volume straight at a place of it.
    [[nodiscard]] static math::Ray3D aim(float x) {
        return {{x, 0.0F, 5.0F}, {0.0F, 0.0F, -1.0F}};
    }

    test::EngineFixture app{{{"content/scans/half.ktx2", makeFile()}}};
};

// The blocks of the values tell a ray what it may jump over, so after a change they hold what those of data made with the new values hold, also in the blocks beside the change, which blend it in.
TEST_F(Volume3DTest, KnowsTheEmptySpaceAfterItsValuesChange) {
    constexpr VolumeData3D::Size kSize{.width = 40, .height = 20, .depth = 17};
    std::vector<float> values(static_cast<std::size_t>(kSize.width * kSize.height * kSize.depth), 0.0F);
    const std::shared_ptr<VolumeData3D> changed = VolumeData3D::fromValues(kSize, values);
    const std::vector<float> lump(2 * 3 * 2, 0.5F);
    changed->update({.x = 16, .y = 6, .z = 8, .size = {.width = 2, .height = 3, .depth = 2}}, lump);
    for (int z = 8; z < 10; ++z) {
        for (int y = 6; y < 9; ++y) {
            values[static_cast<std::size_t>((z * kSize.height + y) * kSize.width + 16)] = 0.5F;
            values[static_cast<std::size_t>((z * kSize.height + y) * kSize.width + 17)] = 0.5F;
        }
    }

    const std::shared_ptr<VolumeData3D> made = VolumeData3D::fromValues(kSize, values);
    EXPECT_TRUE(std::ranges::equal(changed->getBytes(), made->getBytes()));
    EXPECT_TRUE(std::ranges::equal(changed->getBlocks(), made->getBlocks(), [](math::FloatRange one, math::FloatRange other) { return one.min == other.min && one.max == other.max; }));
    EXPECT_EQ(changed->getRange().max, 0.5F);

    // A ray that blends the first cell of the lump in stands in the block before it.
    const auto shows = [&changed](int x) { return changed->getBlocks()[static_cast<std::size_t>(changed->getBlockCounts().height * changed->getBlockCounts().width + x)].max > 0.0F; };
    EXPECT_TRUE(shows(1));
    EXPECT_TRUE(shows(2));
    EXPECT_FALSE(shows(3));
}

// A ray meets a volume where half of its light is gone, in the meters of the world, and passes through where nothing shows, where a crop cuts and beside the box.
TEST_F(Volume3DTest, MeetsRaysWhereHalfOfTheirLightIsGone) {
    RenderWorld3D world;
    const std::vector<std::uint8_t> full(kSide * kSide * kSide, 255);
    const std::shared_ptr<Volume3D> volume = app.engine().getService<Graphics3DPlugin>().createVolume({
        .data = VolumeData3D::fromBytes({.width = kSide, .height = kSide, .depth = kSide}, full),
        .density = 2.0F,
        .pickable = true,
        .transform = math::Mat4::compose({}, math::Quat::identity(), {2.0F, 2.0F, 2.0F}),
    });
    world.addPart(volume);
    world.prepareParts();

    // The box starts 4 meters from the ray, and a density of 2 takes half of the light in the logarithm of 2 over 2 meters.
    const std::optional<RenderWorld3D::Hit> hit = world.raycast(aim(0.5F), {});
    ASSERT_TRUE(hit.has_value());
    EXPECT_EQ(world.findPart(hit->instance), volume);
    EXPECT_NEAR(hit->distance, 4.0F + std::numbers::ln2_v<float> / 2.0F, 0.001F);
    EXPECT_FALSE(world.raycast(aim(1.1F), {}).has_value());

    volume->setCrop({{0.0F, 0.0F, 0.0F}, {0.5F, 1.0F, 1.0F}});
    EXPECT_FALSE(world.raycast(aim(0.5F), {}).has_value());
    EXPECT_TRUE(world.raycast(aim(-0.5F), {}).has_value());
    volume->setWindow({1.0F, 2.0F});
    EXPECT_FALSE(world.raycast(aim(-0.5F), {}).has_value());
}

// A component shows the volume of a KTX2 file at its node, and leaves the world while its transfer function shows none of its values.
TEST_F(Volume3DTest, ShowsTheVolumeOfAFileAtANode) {
    Graphics3DPlugin& graphics = app.engine().getService<Graphics3DPlugin>();
    const std::shared_ptr<nodes::World> nodesWorld = app.engine().getService<nodes::NodesPlugin>().createWorld();
    const std::shared_ptr<RenderWorld3D> world = graphics.getRenderWorld(*nodesWorld);
    nodes3d::Node3D node = nodesWorld->getTree<nodes3d::NodeTree3D>()->add({.position = {10.0F, 0.0F, 0.0F}});
    nodes::Component component = node.addComponent(graphics.getVolumeType(), {{"volume", "scans/half.ktx2"}, {"density", 50.0}, {"pickable", true}});
    app.frames(1);
    world->prepareParts();
    ASSERT_EQ(world->size(), 1U);
    EXPECT_TRUE(world->raycast(aim(10.4F), {}).has_value());
    EXPECT_FALSE(world->raycast(aim(9.6F), {}).has_value());

    component.set("transferColors", core::Variant::of(std::vector<math::Color>{math::Color::transparent(), math::Color::transparent()}));
    app.frames(1);
    world->prepareParts();
    EXPECT_EQ(world->size(), 0U);
}

} // namespace haylen::graphics3d
