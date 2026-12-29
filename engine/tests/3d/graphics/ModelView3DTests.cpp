#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <string>

#include "3d/graphics/ModelView3D.hpp"
#include "haylen/3d/animation/Animation3DPlugin.hpp"
#include "haylen/3d/animation/Animator3D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/paint/DrawListPlayer.hpp"
#include "support/GltfFiles.hpp"
#include "support/UiFixture.hpp"

namespace haylen::graphics3d {

class ModelView3DTest : public ::testing::Test, public test::UiFixture {
  protected:
    ModelView3DTest() : UiFixture(test::GltfFiles::getPackageFiles()) {}

    // Mounts a model view of 240 by 180 units and runs frames until it drew the picture of its model.
    std::shared_ptr<ui::Gui> mountView(const std::string& model) {
        EXPECT_TRUE(getFixture().readShaders3D());
        auto gui = mount(R"({"kind": "column", "children": [{"kind": "modelView3d", "id": "view", "model": ")" + model + R"(", "accessibilityLabel": "Character", "width": 240, "height": 180}]})");
        EXPECT_TRUE(getFixture().frameUntil([this] { return !inspect(getUi()).images.empty(); }));
        return gui;
    }

    [[nodiscard]] static const ModelView3D& getView(const ui::Gui& gui) {
        const auto* view = dynamic_cast<const ModelView3D*>(gui.find("view"));
        if (view == nullptr) {
            throw std::logic_error("The GUI holds no model view.");
        }

        return *view;
    }
};

// The view draws the picture of the model over its whole area and plays its first animation in a loop, a drag turns the camera around the model at the same distance, and the trackpad brings it nearer.
TEST_F(ModelView3DTest, ShowsAnAnimatedModelAndTurnsAroundIt) {
    auto gui = mountView("character.glb");
    const ModelView3D& view = getView(*gui);
    const math::Rect2D bounds = getBounds(*gui, "view");
    const ui::DrawListPlayer::Drawn drawn = inspect(getUi());
    ASSERT_EQ(drawn.images.size(), 1U);
    EXPECT_EQ(drawn.images.front().area, bounds);

    ASSERT_TRUE(view.getRoot().isValid());
    const animation3d::Animation3DPlugin& animations = getEngine().getService<animation3d::Animation3DPlugin>();
    const animation3d::Animator3D animator(view.getRoot().findComponent(animations.getAnimatorType()));
    EXPECT_EQ(animator.getClip(), "Wave");
    EXPECT_TRUE(animator.isPlaying());

    const Camera3D framed = view.getCamera();
    drag(bounds.getCenter(), bounds.getCenter() + math::Vec2{60.0F, 0.0F});

    // The turn lands on its goal within two seconds and holds it from then on.
    frames(2 * kSettleFrames);
    const Camera3D turned = view.getCamera();
    EXPECT_NE(turned.rotation, framed.rotation);
    EXPECT_NEAR(turned.farPlane, framed.farPlane, framed.farPlane * 0.001F);

    wheel(bounds.getCenter(), 120.0F, 0.0F, true);
    frames(kSettleFrames);
    EXPECT_EQ(view.getCamera().rotation, turned.rotation);
    EXPECT_LT(view.getCamera().farPlane, turned.farPlane);
}

// A file preview shows a glTF file in a model view, and a model view refuses a background that lets what lies behind it show through.
TEST_F(ModelView3DTest, ShowsModelFilesInFilePreviews) {
    auto gui = mount(R"({"kind": "column", "children": [{"kind": "filePreview", "id": "preview", "file": "cube.glb", "width": 320, "height": 180}]})");
    frames();
    const ui::Component* preview = gui->find("preview");
    ASSERT_NE(preview, nullptr);
    ASSERT_EQ(preview->getChildren().size(), 1U);
    EXPECT_EQ(preview->getChildren().front()->getKind(), ModelView3D::kKind);

    EXPECT_THROW(mount(R"({"kind": "modelView3d", "model": "cube.glb", "background": "#80000000"})"), std::invalid_argument);
}

} // namespace haylen::graphics3d
