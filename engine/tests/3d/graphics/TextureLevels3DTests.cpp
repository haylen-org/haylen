#include <gtest/gtest.h>

#include <memory>
#include <string>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Mat4.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestFiles.hpp"

namespace haylen::graphics3d {

// The surfaces of a view ask for the levels of their streamed textures that they show.
class TextureLevels3DTest : public ::testing::Test {
  protected:
    // Adds a wall of one square meter in front of the camera, whose texture repeats as often as the scale says.
    [[nodiscard]] graphics::Texture addWall(const std::string& path, float distance, float repeats) {
        const graphics::Texture texture = fixture.engine().getAssets().load<graphics::Texture>("texture", path, core::Json{{"stream", true}, {"wrap", "repeat"}});
        const Mesh3D quad = Mesh3D::create(fixture.engine().getGraphics(), Primitives3D::quad({}));
        const Material3D material = Material3D::create({.model = Material3D::Model::Unlit, .baseColorTexture = texture, .baseColorTransform = {.scale = {repeats, repeats}}});
        static_cast<void>(world->add({.mesh = quad, .materials = {material}, .transform = math::Mat4::compose({0.0F, 0.0F, -distance}, {}, {1.0F, 1.0F, 1.0F})}));
        return texture;
    }

    [[nodiscard]] static std::string makeFile() {
        return test::TestFiles::toText(test::TestFiles::ktxTexture(512));
    }

    test::EngineFixture fixture{{{"content/near.ktx2", makeFile()}, {"content/tiled.ktx2", makeFile()}, {"content/far.ktx2", makeFile()}}};
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
    Camera3D camera;
};

// A wall in front of the camera shows its whole texture, one whose texture repeats sixteen times shows each repeat smaller, and a wall far away needs its small levels alone.
TEST_F(TextureLevels3DTest, LoadsTheLevelsByTheSizeOfTheSurfaceOnTheScreen) {
    ASSERT_TRUE(fixture.readShaders3D());
    const graphics::Texture near = addWall("near.ktx2", 1.0F, 1.0F);
    const graphics::Texture tiled = addWall("tiled.ktx2", 1.0F, 16.0F);
    const graphics::Texture far = addWall("far.ktx2", 60.0F, 1.0F);
    // clang-format off
    fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([this](core::Engine& engine) {
        engine.getService<Renderer3D>().render(world, camera);
    }));
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return near.getLoadedLevel() == 0 && tiled.getLoadedLevel() < 3; }));
    fixture.frames(10);
    EXPECT_GT(tiled.getLoadedLevel(), 0);
    EXPECT_EQ(far.getLoadedLevel(), 3);
}

} // namespace haylen::graphics3d
