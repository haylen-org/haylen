#include <gtest/gtest.h>

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

#include "haylen/3d/graphics/Meshes3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/gpu/IndexType.hpp"
#include "haylen/math/Mat4.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// The meshes that plugins make and join through the contract.
class Meshes3DServiceTest : public ::testing::Test {
  protected:
    // What a merge answered, whose message the test keeps past the callback.
    struct Answer {
        Meshes3DClient::Outcome outcome = Meshes3DClient::Outcome::Failed;
        HaylenHandle mesh = 0;
        std::string message;
    };

    // A tile of a wall, a square of one meter around its middle.
    [[nodiscard]] HaylenHandle makeTile(bool keepData) const {
        static constexpr std::array<float, 12> kPositions{-0.5F, -0.5F, 0.0F, 0.5F, -0.5F, 0.0F, 0.5F, 0.5F, 0.0F, -0.5F, 0.5F, 0.0F};
        static constexpr std::array<std::uint16_t, 6> kIndices{0, 1, 2, 0, 2, 3};
        const std::array attributes{Meshes3DClient::Attribute::toC({.semantic = Meshes3DClient::Semantic::Position, .values = std::as_bytes(std::span(kPositions))})};
        return meshes.create(0, {.vertexCount = 4, .attributes = attributes, .indexType = gpu::IndexType::Uint16, .indices = std::as_bytes(std::span(kIndices)), .generateNormals = true, .keepData = keepData});
    }

    [[nodiscard]] static math::Mat4 placeAt(float x) {
        return math::Mat4::compose({x, 0.0F, 0.0F}, {}, {1.0F, 1.0F, 1.0F});
    }

    [[nodiscard]] HaylenCallback listen() {
        // clang-format off
        return core::ContractCallback::make<Meshes3DClient::Merged>([this](const Meshes3DClient::Merged& merged) {
            answer = Answer{.outcome = merged.outcome, .mesh = merged.mesh, .message = std::string(merged.message)};
        });
        // clang-format on
    }

    test::EngineFixture fixture;
    Meshes3DClient meshes = fixture.engine().getClient<Meshes3DClient>();
    std::optional<Answer> answer;
};

// Two tiles side by side become one wall whose shared edge has two vertices and which draws at once, since both tiles take one slot.
TEST_F(Meshes3DServiceTest, JoinsPlacedMeshesIntoOneWithoutASeam) {
    const HaylenHandle tile = makeTile(true);
    static constexpr std::array<std::uint32_t, 1> kStone{0};
    const std::array parts{Meshes3DClient::MergePart::toC({.mesh = tile, .transform = placeAt(-0.5F), .slots = kStone}), Meshes3DClient::MergePart::toC({.mesh = tile, .transform = placeAt(0.5F), .slots = kStone})};
    meshes.merge(parts, {.weld = true}, 0, listen());
    ASSERT_TRUE(fixture.frameUntil([this] { return answer.has_value(); }));
    ASSERT_EQ(answer->outcome, Meshes3DClient::Outcome::Completed) << answer->message;

    const Meshes3DClient::Description wall = meshes.describe(answer->mesh);
    EXPECT_EQ(wall.vertexCount, 6U);
    EXPECT_EQ(wall.indexCount, 12U);
    EXPECT_EQ(wall.submeshes, 1U);
    EXPECT_NEAR(wall.bounds.min.x, -1.0F, 1e-5F);
    EXPECT_NEAR(wall.bounds.max.x, 1.0F, 1e-5F);
}

TEST_F(Meshes3DServiceTest, SaysHowToMakeAMeshThatAMergeReads) {
    const std::array parts{Meshes3DClient::MergePart::toC({.mesh = makeTile(false)})};
    try {
        meshes.merge(parts, {}, 0, listen());
        FAIL() << "The merge took a mesh that keeps no vertices.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_NE(std::string(error.what()).find("\"keepData\""), std::string::npos) << error.what();
    }
}

} // namespace haylen::graphics3d
