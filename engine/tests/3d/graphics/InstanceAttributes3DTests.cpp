#include <gtest/gtest.h>

#include <array>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "3d/graphics/InstanceAttributes3D.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/3d/graphics/Copies3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/FrameComposer.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec4.hpp"

namespace haylen::graphics3d {

// Lays the attributes of a world into the image of a device whose images are at most 1024 texels on a side, which two full batches with every attribute fill.
class InstanceAttributes3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        MeshData3D data;
        data.positions = {{0.0F, 0.0F, 0.0F}, {1.0F, 0.0F, 0.0F}, {0.0F, 1.0F, 0.0F}};
        data.indices = {0, 1, 2};
        mesh = Mesh3D::create(device, data);
    }

    [[nodiscard]] static std::unique_ptr<gpu::Device> makeDevice() {
        gpu::Device::Capabilities capabilities = gpu::NullDevice::getDefaultCapabilities();
        capabilities.maxTextureSize = 1024;
        return std::make_unique<gpu::NullDevice>(gpu::Language::None, capabilities);
    }

    [[nodiscard]] MeshInstance3D add() {
        return world.add({.mesh = mesh, .materials = {material}});
    }

    core::JobSystem jobs{[](const std::string& error) { ADD_FAILURE() << error; }};
    graphics::Device device{makeDevice(), jobs};
    Mesh3D mesh;
    Material3D material = Material3D::create();
    RenderWorld3D world;
    InstanceAttributes3D attributes;
    graphics::FrameComposer composer{device, jobs};
};

// A world that outgrows the image fails in every frame until it fits again, so no frame draws with the attributes of an earlier one.
TEST_F(InstanceAttributes3DTest, FailsInEveryFrameWhileTheAttributesOutgrowTheImage) {
    const MeshInstance3D single = add();
    world.setAttributes(single, std::array{math::Vec4{1.0F, 0.0F, 0.0F, 0.0F}});
    EXPECT_GT(attributes.update(device, composer, world), 0U);
    EXPECT_EQ(attributes.getRange(0).count, 1);

    const Copies3D full{.transforms = std::vector<math::Mat4>(Copies3D::kMaxCount, math::Mat4::identity()), .attributes = std::vector<math::Vec4>(Copies3D::kMaxCount * Copies3D::kMaxAttributes)};
    world.setBatch(add(), full);
    world.setBatch(add(), full);
    EXPECT_THROW(attributes.update(device, composer, world), std::runtime_error);
    EXPECT_THROW(attributes.update(device, composer, world), std::runtime_error);

    world.setAttributes(single, {});
    EXPECT_GT(attributes.update(device, composer, world), 0U);
    EXPECT_EQ(attributes.getRange(0).count, 0);
    EXPECT_EQ(attributes.getRange(2).count, static_cast<int>(Copies3D::kMaxAttributes));
}

} // namespace haylen::graphics3d
