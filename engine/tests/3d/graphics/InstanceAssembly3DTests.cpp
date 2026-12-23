#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <vector>

#include "3d/graphics/InstanceAssembly3D.hpp"
#include "3d/graphics/InstanceKernels3D.hpp"
#include "3d/graphics/InstanceRecord3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Random.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/math/Vec4.hpp"
#include "math/ScalarFloat4.hpp"

namespace haylen::graphics3d {

// The records of a batch hold what the scalar math of the engine gives for each copy, on the vector instructions of the build and on one lane at a time.
class InstanceAssembly3DTest : public ::testing::Test {
  protected:
    using Rows = std::array<const std::array<float, 4>*, 3>;

    static constexpr std::size_t kCopies = 37;
    static constexpr float kTolerance = 1e-5F;

    // Every fifth copy hides, and the others keep their order.
    void SetUp() override {
        math::Random random(41);
        std::uint32_t shown = 0;
        for (std::size_t copy = 0; copy < kCopies; ++copy) {
            transforms.push_back(makePlacement(random));
            before.push_back(makePlacement(random));
            tints.push_back({random.range(0.0F, 1.0F), random.range(0.0F, 1.0F), random.range(0.0F, 2.0F), random.range(0.0F, 1.0F)});
            customData.push_back({random.range(-5.0F, 5.0F), random.range(-5.0F, 5.0F), random.range(-5.0F, 5.0F), random.range(-5.0F, 5.0F)});
            places.push_back(copy % 5 == 4 ? InstanceAssembly3D::Copies::kHidden : shown++);
        }

        records.resize(shown);
        model = makePlacement(random);
    }

    static math::Mat4 makePlacement(math::Random& random) {
        const math::Vec3 axis{random.range(-1.0F, 1.0F), random.range(-1.0F, 1.0F), random.range(0.1F, 1.0F)};
        const math::Vec3 position{random.range(-50.0F, 50.0F), random.range(-50.0F, 50.0F), random.range(-50.0F, 50.0F)};
        return math::Mat4::compose(position, math::Quat::fromAxisAngle(axis.getNormalized(), random.range(-3.0F, 3.0F)), {random.range(0.1F, 4.0F), random.range(0.1F, 4.0F), random.range(0.1F, 4.0F)});
    }

    static void expectNear(float actual, float expected) {
        EXPECT_NEAR(actual, expected, kTolerance * std::max(1.0F, std::fabs(expected)));
    }

    static void expectRows(const Rows& rows, const math::Mat4& matrix) {
        for (std::size_t row = 0; row < rows.size(); ++row) {
            for (std::size_t column = 0; column < 4; ++column) {
                expectNear((*rows[row])[column], matrix.values[column * 4 + row]);
            }
        }
    }

    // Checks the records of the copies against the math of one copy at a time, whose matrices of the frame before are `previous` or, for a fresh batch, those of this frame.
    void expectRecords(const std::vector<math::Mat4>* previous) const {
        for (std::size_t copy = 0; copy < kCopies; ++copy) {
            if (places[copy] == InstanceAssembly3D::Copies::kHidden) {
                continue;
            }

            const InstanceRecord3D& record = records[places[copy]];
            const math::Mat4 placed = model * transforms[copy];
            expectRows({&record.row0, &record.row1, &record.row2}, placed);
            expectRows({&record.previous0, &record.previous1, &record.previous2}, previous != nullptr ? (*previous)[copy] : placed);
            expectNear(record.tint[0], tint.r * tints[copy].r);
            expectNear(record.tint[1], tint.g * tints[copy].g);
            expectNear(record.tint[2], tint.b * tints[copy].b);
            expectNear(record.tint[3], tint.a * tints[copy].a);
            EXPECT_EQ(record.customData, (std::array{customData[copy].x, customData[copy].y, customData[copy].z, customData[copy].w}));
        }
    }

    math::Mat4 model;
    math::Color tint{0.5F, 0.25F, 0.75F, 0.5F};
    std::vector<math::Mat4> transforms;
    std::vector<math::Mat4> before;
    std::vector<math::Color> tints;
    std::vector<math::Vec4> customData;
    std::vector<std::uint32_t> places;
    std::vector<InstanceRecord3D> records;
};

TEST_F(InstanceAssembly3DTest, AssemblesTheCopiesOfABatchAsTheScalarMathDoes) {
    for (const bool lanes : {true, false}) {
        std::vector<math::Mat4> placed = before;
        InstanceAssembly3D::Copies copies{.model = model, .tint = tint, .transforms = transforms, .tints = tints, .customData = customData, .records = places, .placed = placed};
        const auto write = [&] { return lanes ? InstanceAssembly3D::writeCopies(copies, records) : InstanceKernels3D::writeCopies<math::ScalarFloat4>(copies, records); };
        EXPECT_TRUE(write());
        expectRecords(&before);

        // A batch that holds still tells that no copy moved, and only a copy that draws counts.
        EXPECT_FALSE(write());
        placed[4] = before[4];
        EXPECT_FALSE(write());
        placed[5] = before[5];
        EXPECT_TRUE(write());

        placed = before;
        copies.fresh = true;
        EXPECT_FALSE(write());
        expectRecords(nullptr);

        // A batch without lists of its own takes the tint and the custom data of its instance.
        copies.tints = {};
        copies.customData = {};
        copies.instanceData = {1.0F, 2.0F, 3.0F, 4.0F};
        EXPECT_FALSE(write());
        EXPECT_EQ(records[1].tint, (std::array{tint.r, tint.g, tint.b, tint.a}));
        EXPECT_EQ(records[1].customData, (std::array{1.0F, 2.0F, 3.0F, 4.0F}));
    }
}

} // namespace haylen::graphics3d
