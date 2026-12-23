#include <gtest/gtest.h>

#include <memory>
#include <stdexcept>
#include <vector>

#include "haylen/3d/graphics/Billboard3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Text3D.hpp"
#include "haylen/3d/graphics/TextPath3D.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/CurveFrame3D.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/platform/AccessibilitySettings.hpp"
#include "haylen/platform/TextCurve.hpp"
#include "haylen/text/FontFamily.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/RichText.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::graphics3d {

// Shows texts in a render world and reads the instances that they place there.
class Text3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] std::shared_ptr<Text3D> add(Text3D::Options options) {
        std::shared_ptr<Text3D> text = app.engine().getService<Graphics3DPlugin>().createText(std::move(options));
        world.addPart(text);
        world.prepareParts();
        return text;
    }

    [[nodiscard]] const Mesh3D& getMesh(std::size_t index = 0) const {
        return world.getInstances().meshes[index];
    }

    test::EngineFixture app;
    RenderWorld3D world;
};

// The block of the text takes its size in meters around its anchor, and every layer of its style draws as a submesh with a material of its own.
TEST_F(Text3DTest, ShowsItsLayersInOneInstance) {
    const std::shared_ptr<Text3D> text = add({.text = "Harbor", .style = {.size = 50.0F, .outlineWidth = 2.0F}, .transform = math::Mat4::compose({1.0F, 2.0F, 3.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    ASSERT_EQ(world.size(), 1U);
    EXPECT_EQ(getMesh().getSubmeshes().size(), 2U);
    EXPECT_EQ(world.getInstances().materials[0].size(), 2U);
    EXPECT_EQ(world.getInstances().transforms[0].getTranslation(), (math::Vec3{1.0F, 2.0F, 3.0F}));

    const math::Vec2 size = text->getSize();
    EXPECT_GT(size.x, 1.0F);
    EXPECT_LT(size.x, 3.0F);
    EXPECT_NEAR(getMesh().getBox().max.x, size.x * 0.5F, 0.1F);
    EXPECT_NEAR(getMesh().getBox().min.x, -size.x * 0.5F, 0.1F);
}

// A text that only moves or fades keeps its mesh, another text of the same letters count writes into it, and one that holds still costs nothing.
TEST_F(Text3DTest, KeepsItsMeshWhileItsShapeHolds) {
    const std::shared_ptr<Text3D> text = add({.text = "10"});
    const Mesh3D mesh = getMesh();
    const std::uint32_t version = mesh.getVersion();
    {
        const test::AllocationTracker tracker;
        world.prepareParts();
        EXPECT_EQ(tracker.getTotal(), 0U);
    }

    text->setTransform(math::Mat4::compose({4.0F, 0.0F, 0.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F}));
    text->setColor(math::Color::white().withAlpha(0.5F));
    world.prepareParts();
    EXPECT_EQ(getMesh(), mesh);
    EXPECT_EQ(mesh.getVersion(), version);
    EXPECT_EQ(world.getInstances().transforms[0].getTranslation().x, 4.0F);
    EXPECT_EQ(world.getInstances().tints[0].a, 0.5F);

    text->setText("27");
    world.prepareParts();
    EXPECT_EQ(getMesh(), mesh);
    EXPECT_NE(mesh.getVersion(), version);

    text->setText("100");
    world.prepareParts();
    EXPECT_NE(getMesh(), mesh);
    EXPECT_EQ(world.size(), 1U);
}

// Text without a visible glyph and a text that hides leave no instance behind and come back with their next letters.
TEST_F(Text3DTest, ShowsNothingWithoutLetters) {
    const std::shared_ptr<Text3D> text = add({.text = ""});
    EXPECT_EQ(world.size(), 0U);
    text->setText("Dock");
    world.prepareParts();
    EXPECT_EQ(world.size(), 1U);

    Text3D::Options hidden = text->getOptions();
    hidden.billboard.visible = false;
    text->setOptions(hidden);
    world.prepareParts();
    EXPECT_EQ(world.size(), 0U);

    hidden.billboard.visible = true;
    text->setOptions(hidden);
    world.prepareParts();
    EXPECT_EQ(world.size(), 1U);

    world.removePart(*text);
    EXPECT_EQ(world.size(), 0U);
}

// A rich text shows what the app reveals of it, in the mesh that its letters already have.
TEST_F(Text3DTest, FollowsARichText) {
    text::RichTextOptions options;
    options.family = app.engine().getService<text::FontLibrary>().getDefaultFamily();
    const auto rich = std::make_shared<text::RichText>("Set [b]sail[/b]", options, app.engine().getService<text::TextPlugin>().getRegistry());
    static_cast<void>(add({.richText = rich}));
    ASSERT_EQ(world.size(), 1U);
    const Mesh3D mesh = getMesh();
    const std::uint32_t version = mesh.getVersion();

    world.prepareParts();
    EXPECT_EQ(mesh.getVersion(), version);
    rich->setVisibleCharacters(3);
    world.prepareParts();
    EXPECT_EQ(getMesh(), mesh);
    EXPECT_NE(mesh.getVersion(), version);
}

// The names over a crowd share the materials of their page and look, so they join into few draws.
TEST_F(Text3DTest, SharesTheMaterialsOfALook) {
    const Billboard3D name{.mode = Billboard3D::Mode::Spherical, .screenSize = true};
    static_cast<void>(add({.text = "Ada", .billboard = name}));
    static_cast<void>(add({.text = "Eve", .billboard = name}));
    static_cast<void>(add({.text = "Eve"}));
    const RenderWorld3D::Instances instances = world.getInstances();
    EXPECT_EQ(instances.materials[0], instances.materials[1]);
    EXPECT_NE(instances.materials[1], instances.materials[2]);
    EXPECT_EQ(instances.culled[0], 0U);
    EXPECT_EQ(instances.culled[2], 1U);
}

// A name of a screen size grows with the text size of the system and a sign of the world keeps its meters, and both take an outline while the person asked for more contrast, unless their options say otherwise.
TEST_F(Text3DTest, FollowsTheTextSizeAndTheContrastOfTheSystem) {
    const Billboard3D name{.mode = Billboard3D::Mode::Spherical, .screenSize = true};
    const std::shared_ptr<Text3D> label = add({.text = "Ada", .color = {.r = 0.0F, .g = 0.0F, .b = 0.5F, .a = 0.5F}, .billboard = name});
    const std::shared_ptr<Text3D> fixed = add({.text = "Ada", .billboard = name, .followsTextScale = false, .followsContrast = false});
    const std::shared_ptr<Text3D> sign = add({.text = "Ada"});
    const math::Vec2 labelSize = label->getSize();
    const math::Vec2 fixedSize = fixed->getSize();
    const math::Vec2 signSize = sign->getSize();
    const float width = getMesh().getBox().max.x;

    app.device().setAccessibilitySettings({.textScale = 1.5F, .textCurve = platform::TextCurve::uniform(1.5F), .highContrast = true});
    app.frames(2);
    world.prepareParts();
    EXPECT_NEAR(label->getSize().x, labelSize.x * 1.5F, 1e-2F);
    EXPECT_GT(getMesh().getBox().max.x, width * 1.3F);
    EXPECT_EQ(fixed->getSize(), fixedSize);
    EXPECT_EQ(sign->getSize(), signSize);
    EXPECT_EQ(getMesh(0).getSubmeshes().size(), 2U);
    EXPECT_EQ(getMesh(1).getSubmeshes().size(), 1U);
    EXPECT_EQ(getMesh(2).getSubmeshes().size(), 2U);
    EXPECT_EQ(world.getInstances().tints[0], math::Color::white().withAlpha(0.5F));

    app.device().setAccessibilitySettings({});
    app.frames(2);
    world.prepareParts();
    EXPECT_EQ(label->getSize(), labelSize);
    EXPECT_EQ(getMesh(0).getSubmeshes().size(), 1U);
}

TEST_F(Text3DTest, RefusesWhatTheWorldPlacesInstead) {
    const math::CurveFrame3D start{.position = {}, .tangent = math::Vec3::right(), .normal = math::Vec3::up(), .binormal = {0.0F, 0.0F, 1.0F}};
    math::CurveFrame3D end = start;
    end.position.x = 5.0F;
    const TextPath3D path({start, end}, 5.0F, false);
    Graphics3DPlugin& graphics = app.engine().getService<Graphics3DPlugin>();
    EXPECT_NO_THROW(static_cast<void>(graphics.createText({.text = "Bridge", .path = path})));
    EXPECT_THROW(static_cast<void>(graphics.createText({.text = "Bridge", .path = path, .billboard = {.mode = Billboard3D::Mode::Spherical}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(graphics.createText({.text = "Bridge", .path = path, .billboard = {.screenSize = true}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(graphics.createText({.text = "Bridge", .style = {.rotation = 1.0F}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(graphics.createText({.text = "Bridge", .style = {.pixelSnap = true}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(graphics.createText({.text = "Bridge", .colors = {{.begin = 3, .end = 1}}})), std::invalid_argument);
}

} // namespace haylen::graphics3d
