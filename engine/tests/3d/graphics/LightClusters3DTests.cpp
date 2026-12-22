#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <random>
#include <span>
#include <vector>

#include "3d/graphics/LightClusters3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "support/AllocationTracker.hpp"

namespace haylen::graphics3d {

class LightClusters3DTest : public ::testing::Test {
  protected:
    static constexpr int kWidth = 320;
    static constexpr int kHeight = 180;

    void SetUp() override {
        camera.position = {0.0F, 2.0F, 8.0F};
        camera.lookAt({0.0F, 0.0F, 0.0F});
        frame = {.view = camera.getViewMatrix(), .projection = camera.getProjectionMatrix({static_cast<float>(kWidth), static_cast<float>(kHeight)}, math::Mat4::DepthRange::ZeroToOne, true), .nearPlane = camera.nearPlane, .width = kWidth, .height = kHeight};
    }

    // Lights scattered in front of the camera and around it, some reaching through the near plane.
    [[nodiscard]] static std::vector<LightClusters3D::Light> scatter(std::mt19937& random, int count) {
        std::uniform_real_distribution<float> across(-8.0F, 8.0F);
        std::uniform_real_distribution<float> along(-20.0F, 9.0F);
        std::uniform_real_distribution<float> reach(0.2F, 4.0F);
        std::vector<LightClusters3D::Light> lights;
        for (int index = 0; index < count; ++index) {
            lights.push_back({.position = {across(random), across(random) * 0.5F, along(random)}, .range = reach(random), .index = static_cast<std::uint16_t>(index)});
        }

        return lights;
    }

    Camera3D camera;
    LightClusters3D::Frame frame;
    LightClusters3D clusters;
};

// Every point that the camera sees and a light reaches lies in a cluster that lists that light, so a surface there takes it.
TEST_F(LightClusters3DTest, ListsEveryLightInTheClustersOfThePointsItReaches) {
    std::mt19937 random(7);
    const std::vector<LightClusters3D::Light> lights = scatter(random, 128);
    clusters.build(frame, lights);

    std::uniform_real_distribution<float> unit(0.002F, 1.0F);
    const math::Mat4 inverse = (frame.projection * frame.view).getInverse();
    int checked = 0;
    for (int sample = 0; sample < 20000; ++sample) {
        const float x = unit(random) * static_cast<float>(kWidth);
        const float y = unit(random) * static_cast<float>(kHeight);
        const float depthValue = unit(random);
        const math::Vec3 point = inverse.apply({x / static_cast<float>(kWidth) * 2.0F - 1.0F, 1.0F - y / static_cast<float>(kHeight) * 2.0F, depthValue});
        const float depth = -frame.view.apply(point).z;
        for (const LightClusters3D::Light& light : lights) {
            if (math::Vec3::distance(point, light.position) >= light.range) {
                continue;
            }

            const int cell = clusters.getCell(x, y, depth);
            ASSERT_GE(cell, 0) << "A point that a light reaches lies past the far distance of the clusters.";
            const auto listed = clusters.getLights(cell);
            EXPECT_NE(std::ranges::find(listed, light.index), listed.end()) << "The light " << static_cast<int>(light.index) << " reaches the point at " << x << ", " << y << " and " << depth << " meters.";
            ++checked;
        }
    }

    EXPECT_GT(checked, 1000);
}

// A cluster lists a light only near its sphere, so a light far to one side of the view stays out of the clusters of the other side.
TEST_F(LightClusters3DTest, KeepsALightOutOfTheClustersItCannotReach) {
    const std::vector<LightClusters3D::Light> lights{{.position = {-3.0F, 0.0F, 0.0F}, .range = 1.0F, .index = 5}};
    clusters.build(frame, lights);

    const math::Vec4 clip = frame.projection * math::Vec4::fromVec3(frame.view.apply({3.0F, 0.0F, 0.0F}), 1.0F);
    const float x = (clip.x / clip.w * 0.5F + 0.5F) * static_cast<float>(kWidth);
    const float y = (0.5F - clip.y / clip.w * 0.5F) * static_cast<float>(kHeight);
    const float depth = -frame.view.apply({3.0F, 0.0F, 0.0F}).z;
    EXPECT_TRUE(clusters.getLights(clusters.getCell(x, y, depth)).empty());
    EXPECT_EQ(clusters.getCell(x, y, 1000.0F), -1);
}

// The table holds the first light and the count of each cluster in two words, the list holds the lights in halves of words after it, and the words fill whole rows.
TEST_F(LightClusters3DTest, WritesTheTableAndTheListAsWordsInWholeRows) {
    std::mt19937 random(11);
    const std::vector<LightClusters3D::Light> lights = scatter(random, 64);
    clusters.build(frame, lights);

    const std::span<const std::byte> bytes = clusters.getWords();
    ASSERT_EQ(bytes.size(), static_cast<std::size_t>(clusters.getRows()) * LightClusters3D::kWidth * 4);
    std::vector<std::uint32_t> words(bytes.size() / 4);
    std::memcpy(words.data(), bytes.data(), bytes.size());
    for (int cell = 0; cell < LightClusters3D::kCellCount; ++cell) {
        const std::uint32_t first = words[static_cast<std::size_t>(cell) * 2];
        const std::uint32_t count = words[static_cast<std::size_t>(cell) * 2 + 1];
        const auto listed = clusters.getLights(cell);
        ASSERT_EQ(count, listed.size());
        for (std::uint32_t index = 0; index < count; ++index) {
            const std::uint32_t place = first + index;
            const std::uint32_t word = words[LightClusters3D::kTableWords + place / 2];
            EXPECT_EQ((place % 2 == 0 ? word : word >> 16U) & 0xFFFFU, listed[index]);
        }
    }
}

// A plan finds the box of clusters of each light that reaches the view, in the order of the lights, which lists every cluster as the build does, with the rows and the words of the list of the build, and a build after a plan of the same frame and lights still lists them.
TEST_F(LightClusters3DTest, PlansTheBoxesThatListTheLightsOfTheBuild) {
    std::mt19937 random(13);
    const std::vector<LightClusters3D::Light> lights = scatter(random, 96);
    clusters.build(frame, lights);
    LightClusters3D planned;
    planned.plan(frame, lights);
    EXPECT_EQ(planned.getRows(), clusters.getRows());

    const std::span<const std::uint32_t> boxes = planned.getBoxes();
    std::size_t total = 0;
    for (int cell = 0; cell < LightClusters3D::kCellCount; ++cell) {
        const int column = cell % LightClusters3D::kColumns;
        const int row = cell / LightClusters3D::kColumns % LightClusters3D::kRows;
        const int slice = cell / (LightClusters3D::kColumns * LightClusters3D::kRows);
        std::vector<std::uint16_t> listed;
        for (std::size_t box = 0; box < boxes.size(); box += 2) {
            const std::uint32_t across = boxes[box];
            const std::uint32_t deep = boxes[box + 1];
            const bool columns = column >= static_cast<int>(across & 0xFFU) && column <= static_cast<int>((across >> 8U) & 0xFFU);
            const bool rows = row >= static_cast<int>((across >> 16U) & 0xFFU) && row <= static_cast<int>(across >> 24U);
            const bool slices = slice >= static_cast<int>(deep & 0xFFU) && slice <= static_cast<int>((deep >> 8U) & 0xFFU);
            if (columns && rows && slices) {
                listed.push_back(static_cast<std::uint16_t>(deep >> 16U));
            }
        }

        ASSERT_TRUE(std::ranges::equal(listed, clusters.getLights(cell))) << "The boxes list other lights in the cluster " << cell << ".";
        total += listed.size();
    }

    EXPECT_EQ(static_cast<std::size_t>(planned.getListWords()), (total + 1) / 2);
    planned.build(frame, lights);
    EXPECT_TRUE(planned.isChanged());
    EXPECT_TRUE(std::ranges::equal(planned.getWords(), clusters.getWords()));
}

// A view of a thousand lights, each reaching every cluster, lists them all in 16 bits within the rows that a data image of every device holds.
TEST_F(LightClusters3DTest, ListsAThousandLightsInEveryCluster) {
    std::vector<LightClusters3D::Light> lights;
    for (std::uint16_t index = 0; index < 1024; ++index) {
        lights.push_back({.position = {0.0F, 0.0F, -5.0F}, .range = 1000.0F, .index = index});
    }

    clusters.build(frame, lights);
    EXPECT_LE(clusters.getRows(), 2048);
    for (int cell = 0; cell < LightClusters3D::kCellCount; ++cell) {
        const auto listed = clusters.getLights(cell);
        ASSERT_EQ(listed.size(), lights.size());
        EXPECT_EQ(listed.back(), 1023);
    }
}

// Once its list has grown to hold the lights of two frames, building the clusters of either again allocates nothing.
TEST_F(LightClusters3DTest, BuildsAgainWithoutAllocating) {
    std::mt19937 random(3);
    const std::vector<LightClusters3D::Light> lights = scatter(random, 128);
    std::vector<LightClusters3D::Light> moved = lights;
    for (LightClusters3D::Light& light : moved) {
        light.position.x *= 0.5F;
    }

    clusters.build(frame, lights);
    clusters.build(frame, moved);

    test::AllocationTracker tracker;
    clusters.build(frame, lights);
    EXPECT_EQ(tracker.getTotal(), 0U);
    EXPECT_TRUE(clusters.isChanged());
}

// A build of the frame and the lights of the build before it changes neither image, while a light that moves or a camera that turns changes them.
TEST_F(LightClusters3DTest, ChangesItsImagesOnlyWhenTheViewOrItsLightsChange) {
    std::mt19937 random(5);
    std::vector<LightClusters3D::Light> lights = scatter(random, 32);
    clusters.build(frame, lights);
    EXPECT_TRUE(clusters.isChanged());

    clusters.build(frame, lights);
    EXPECT_FALSE(clusters.isChanged());

    lights[4].position.y += 0.25F;
    clusters.build(frame, lights);
    EXPECT_TRUE(clusters.isChanged());

    camera.lookAt({1.0F, 0.0F, 0.0F});
    frame.view = camera.getViewMatrix();
    clusters.build(frame, lights);
    EXPECT_TRUE(clusters.isChanged());
}

} // namespace haylen::graphics3d
