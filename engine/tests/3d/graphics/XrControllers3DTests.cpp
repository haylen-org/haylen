#include <gtest/gtest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/GuiPanel3D.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/XrControllers3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/graphics/ImageDecoders.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/xr/RuntimesClient.hpp"
#include "haylen/xr/Session.hpp"
#include "haylen/xr/Xr.hpp"
#include "support/EngineFixture.hpp"
#include "support/GltfFiles.hpp"
#include "support/Owners.hpp"
#include "support/TestFiles.hpp"
#include "support/TestXrRuntime.hpp"

namespace haylen::graphics3d {

// Shows the controllers and the rays of the sources of input of a session of the test runtime in a world with a pickable wall 2 meters in front of the head.
class XrControllers3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        core::Engine& engine = fixture.engine();
        runtime.grant(xr::Session::Mode::ImmersiveVr);
        engine.getClient<xr::RuntimesClient>().add(runtime.getClient(), test::Owners::make(engine));
        engine.getService<xr::Xr>().requestSession({.mode = xr::Session::Mode::ImmersiveVr}, {}, [this](xr::Xr::Opening opening) { session = opening.session; });
        provided = runtime.getSession();
        ASSERT_NE(provided, nullptr);
        provided->report(xr::Session::State::Focused);
        ASSERT_NE(session, nullptr);

        MeshData3D data;
        data.positions = {{-5.0F, -5.0F, 0.0F}, {5.0F, -5.0F, 0.0F}, {5.0F, 5.0F, 0.0F}, {-5.0F, 5.0F, 0.0F}};
        data.uv0 = {{0.0F, 1.0F}, {1.0F, 1.0F}, {1.0F, 0.0F}, {0.0F, 0.0F}};
        data.indices = {0, 1, 2, 0, 2, 3};
        const Mesh3D wall = Mesh3D::create(engine.getGraphics(), data, {.pickable = true});
        wallInstance = world->add({.mesh = wall, .materials = {Material3D::create()}, .transform = math::Mat4::compose({0.0F, 1.6F, -2.0F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F})});
    }

    [[nodiscard]] static std::vector<std::byte> toBytes(std::span<const std::uint8_t> file) {
        std::vector<std::byte> bytes(file.size());
        std::ranges::transform(file, bytes.begin(), [](std::uint8_t value) { return std::byte{value}; });
        return bytes;
    }

    // Whether a visible instance of the world stands at the point.
    [[nodiscard]] bool isShownAt(math::Vec3 point) const {
        const RenderWorld3D::Instances instances = world->getInstances();
        for (std::size_t index = 0; index < instances.transforms.size(); ++index) {
            if (instances.visible[index] != 0 && math::Vec3::distance(instances.transforms[index].getTranslation(), point) < 1e-5F) {
                return true;
            }
        }

        return false;
    }

    [[nodiscard]] std::size_t countVisible() const {
        const RenderWorld3D::Instances instances = world->getInstances();
        return static_cast<std::size_t>(std::ranges::count(instances.visible, std::uint8_t{1}));
    }

    test::TestXrRuntime runtime;
    test::EngineFixture fixture;
    test::TestXrRuntime::Session* provided = nullptr;
    std::shared_ptr<xr::Session> session;
    std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
    Camera3D camera;
    MeshInstance3D wallInstance{};
};

// A controller in the right hand shows its model of eight parts, its beam and its dot where its ray meets the wall, and its pressed trigger lights up, while a tracked hand shows no model, the gaze shows its dot alone, and a frame without sources shows nothing.
TEST_F(XrControllers3DTest, ShowsTheModelAndTheRayOfEachSourceThatItHas) {
    XrControllers3D controllers(fixture.engine().getGraphics(), fixture.engine().getJobs(), fixture.engine().getService<graphics::ImageDecoders>(), fixture.engine().getService<Graphics3DPlugin>().getShaders(), world, {});
    fixture.frames(1);
    controllers.update(*session, camera);
    EXPECT_TRUE(controllers.getRays().empty());
    EXPECT_EQ(world->size(), 1U);

    const xr::SessionClient::Location held{.tracked = true, .pose = {.position = {0.2F, 1.4F, -0.3F}, .orientation = math::Quat::identity()}};
    const xr::SessionClient::InputSource right{.id = 4, .handedness = xr::Session::Handedness::Right, .targetRayMode = xr::Session::TargetRayMode::TrackedPointer, .aim = held, .hasGrip = true, .grip = held, .trigger = 1.0F, .buttons = xr::Session::kTrigger};
    runtime.inputs = {{.state = right, .profile = "generic-trigger-squeeze-thumbstick"}};
    fixture.frames(1);
    controllers.update(*session, camera);
    ASSERT_EQ(controllers.getRays().size(), 1U);
    const XrControllers3D::Ray& ray = controllers.getRays()[0];
    EXPECT_EQ(ray.source, 4U);
    ASSERT_TRUE(ray.hit.has_value());
    EXPECT_NEAR(ray.hit->distance, 1.7F, 1e-4F);
    EXPECT_NEAR(ray.hit->point.x, 0.2F, 1e-4F);
    EXPECT_EQ(world->size(), 11U);
    EXPECT_EQ(countVisible(), 11U);

    xr::SessionClient::InputSource hand = right;
    hand.hand = true;
    hand.trigger = 0.0F;
    hand.buttons = 0;
    const xr::SessionClient::InputSource gaze{.id = 6, .targetRayMode = xr::Session::TargetRayMode::Gaze, .aim = held};
    runtime.inputs = {{.state = hand, .profile = "generic-hand"}, {.state = gaze, .profile = ""}};
    fixture.frames(1);
    controllers.update(*session, camera);
    EXPECT_EQ(controllers.getRays().size(), 2U);
    EXPECT_EQ(world->size(), 21U);
    EXPECT_EQ(countVisible(), 4U);

    runtime.inputs.clear();
    fixture.frames(1);
    controllers.update(*session, camera);
    EXPECT_EQ(world->size(), 1U);
}

// A source whose ray meets nothing reaches the length of the rays, and every instance leaves the world once the session ends or the controllers end.
TEST_F(XrControllers3DTest, EndsItsRaysAtTheirLengthAndLeavesWithTheSession) {
    const xr::SessionClient::Location away{.tracked = true, .pose = {.position = {0.0F, 1.4F, -0.3F}, .orientation = math::Quat::fromAxisAngle(math::Vec3::up(), 3.0F)}};
    runtime.inputs = {{.state = {.id = 2, .handedness = xr::Session::Handedness::Left, .targetRayMode = xr::Session::TargetRayMode::TrackedPointer, .aim = away, .hasGrip = true, .grip = away}, .profile = ""}};
    {
        XrControllers3D controllers(fixture.engine().getGraphics(), fixture.engine().getJobs(), fixture.engine().getService<graphics::ImageDecoders>(), fixture.engine().getService<Graphics3DPlugin>().getShaders(), world, {.rayLength = 3.0F});
        fixture.frames(1);
        controllers.update(*session, camera);
        ASSERT_EQ(controllers.getRays().size(), 1U);
        EXPECT_FALSE(controllers.getRays()[0].hit.has_value());
        EXPECT_FLOAT_EQ(controllers.getRays()[0].ray.length, 3.0F);
        EXPECT_EQ(countVisible(), 10U);

        provided->report(xr::Session::State::Ended);
        controllers.update(*session, camera);
        EXPECT_EQ(world->size(), 1U);
        controllers.update(*session, camera);
    }

    EXPECT_EQ(world->size(), 1U);
    EXPECT_THROW(XrControllers3D(fixture.engine().getGraphics(), fixture.engine().getJobs(), fixture.engine().getService<graphics::ImageDecoders>(), fixture.engine().getService<Graphics3DPlugin>().getShaders(), world, {.rayLength = 0.0F}), std::invalid_argument);
}

// The options that an app sets while a controller shows reach the beam and the dot that already show.
TEST_F(XrControllers3DTest, GivesTheSourcesThatShowTheOptionsThatChange) {
    const xr::SessionClient::Location held{.tracked = true, .pose = {.position = {0.2F, 1.4F, -0.3F}, .orientation = math::Quat::identity()}};
    runtime.inputs = {{.state = {.id = 4, .handedness = xr::Session::Handedness::Right, .targetRayMode = xr::Session::TargetRayMode::TrackedPointer, .aim = held, .hasGrip = true, .grip = held}, .profile = ""}};
    XrControllers3D controllers(fixture.engine().getGraphics(), fixture.engine().getJobs(), fixture.engine().getService<graphics::ImageDecoders>(), fixture.engine().getService<Graphics3DPlugin>().getShaders(), world, {});
    fixture.frames(1);
    controllers.update(*session, camera);

    const math::Color beam{.r = 1.0F, .g = 0.0F, .b = 0.0F, .a = 0.5F};
    const math::Color active{.r = 0.0F, .g = 1.0F, .b = 0.0F, .a = 1.0F};
    controllers.setOptions({.layers = 4, .activeColor = active, .beamColor = beam});
    controllers.update(*session, camera);

    const RenderWorld3D::Instances instances = world->getInstances();
    EXPECT_EQ(std::ranges::count(instances.layers, 4U), 10);
    EXPECT_EQ(std::ranges::count(instances.tints, beam), 1);
    EXPECT_EQ(std::ranges::count(instances.tints, active), 1);
}

// The ray of a controller enters the wall, moves over it, presses it with the trigger, slides off it holding the press and releases it there, and a source that leaves lets go of its presses.
TEST_F(XrControllers3DTest, TellsWhatEachRayPointsAtAndPresses) {
    XrControllers3D controllers(fixture.engine().getGraphics(), fixture.engine().getJobs(), fixture.engine().getService<graphics::ImageDecoders>(), fixture.engine().getService<Graphics3DPlugin>().getShaders(), world, {});
    std::vector<XrControllers3D::RayEvent> heard;
    core::LifetimeSource owner;
    static_cast<void>(controllers.onRay([&heard](const XrControllers3D::RayEvent& event) { heard.push_back(event); }, {.owner = owner.getLifetime()}));
    // clang-format off
    const auto aimAt = [](float x, float turn) {
        return xr::SessionClient::Location{.tracked = true, .pose = {.position = {x, 1.4F, -0.3F}, .orientation = math::Quat::fromAxisAngle(math::Vec3::up(), turn)}};
    };
    const auto play = [&](float x, float turn, std::uint32_t buttons) {
        const xr::SessionClient::InputSource right{.id = 4, .handedness = xr::Session::Handedness::Right, .targetRayMode = xr::Session::TargetRayMode::TrackedPointer, .aim = aimAt(x, turn), .hasGrip = true, .grip = aimAt(x, turn), .buttons = buttons};
        runtime.inputs = {{.state = right, .profile = ""}};
        heard.clear();
        fixture.frames(1);
        controllers.update(*session, camera);
    };
    // clang-format on

    play(0.0F, 0.0F, 0);
    ASSERT_EQ(heard.size(), 1U);
    EXPECT_EQ(heard[0].type, XrControllers3D::RayEvent::Type::Enter);
    EXPECT_EQ(heard[0].instance, wallInstance);
    ASSERT_TRUE(heard[0].hit.has_value());
    EXPECT_NEAR(heard[0].hit->uv.x, 0.5F, 1e-4F);

    play(0.0F, 0.0F, 0);
    EXPECT_TRUE(heard.empty());

    play(0.5F, 0.0F, xr::Session::kTrigger);
    ASSERT_EQ(heard.size(), 2U);
    EXPECT_EQ(heard[0].type, XrControllers3D::RayEvent::Type::Move);
    EXPECT_EQ(heard[1].type, XrControllers3D::RayEvent::Type::Press);
    EXPECT_EQ(heard[1].button, XrControllers3D::RayEvent::Button::Trigger);
    EXPECT_EQ(heard[1].instance, wallInstance);

    play(0.0F, 3.0F, xr::Session::kTrigger);
    ASSERT_EQ(heard.size(), 1U);
    EXPECT_EQ(heard[0].type, XrControllers3D::RayEvent::Type::Leave);
    EXPECT_FALSE(heard[0].hit.has_value());

    play(0.0F, 3.0F, xr::Session::kSqueeze);
    ASSERT_EQ(heard.size(), 2U);
    EXPECT_EQ(heard[0].type, XrControllers3D::RayEvent::Type::Release);
    EXPECT_EQ(heard[0].button, XrControllers3D::RayEvent::Button::Trigger);
    EXPECT_EQ(heard[0].instance, wallInstance);
    EXPECT_FALSE(heard[0].hit.has_value());
    EXPECT_EQ(heard[1].type, XrControllers3D::RayEvent::Type::Press);
    EXPECT_EQ(heard[1].button, XrControllers3D::RayEvent::Button::Squeeze);
    EXPECT_FALSE(heard[1].instance.isValid());

    runtime.inputs.clear();
    heard.clear();
    fixture.frames(1);
    controllers.update(*session, camera);
    ASSERT_EQ(heard.size(), 1U);
    EXPECT_EQ(heard[0].type, XrControllers3D::RayEvent::Type::Release);
    EXPECT_EQ(heard[0].button, XrControllers3D::RayEvent::Button::Squeeze);
}

// The trigger presses a button of a GUI on a panel that the ray meets, whose event tells that the panel took the press, and a press beside the panel stays with the app.
TEST_F(XrControllers3DTest, PressesTheGuiOfAPanelWithTheTrigger) {
    core::Engine& engine = fixture.engine();
    const math::Mat4 ahead = math::Mat4::compose({0.0F, 1.4F, -1.3F}, math::Quat::identity(), {1.0F, 1.0F, 1.0F});
    const std::shared_ptr<GuiPanel3D> panel = engine.getService<Graphics3DPlugin>().createGuiPanel({.size = {0.4F, 0.4F}, .transform = ahead});
    world->addPart(panel);
    ui::Ui& ui = engine.getService<ui::Ui>();
    const std::shared_ptr<ui::Gui> gui = ui.createGui(core::Json::parse(R"({"kind": "button", "id": "start", "text": "Start", "width": 160, "height": 160})"));
    ui.mount(gui, {.surface = panel->getSurface().get()});
    fixture.frames(2);
    world->prepareParts();

    XrControllers3D controllers(engine.getGraphics(), engine.getJobs(), engine.getService<graphics::ImageDecoders>(), engine.getService<Graphics3DPlugin>().getShaders(), world, {});
    std::vector<XrControllers3D::RayEvent> heard;
    const core::LifetimeSource owner;
    static_cast<void>(controllers.onRay([&heard](const XrControllers3D::RayEvent& event) { heard.push_back(event); }, {.owner = owner.getLifetime()}));
    // clang-format off
    const auto press = [&](float x) {
        const xr::SessionClient::Location aim{.tracked = true, .pose = {.position = {x, 1.4F, -0.3F}, .orientation = math::Quat::identity()}};
        bool taken = false;
        for (const std::uint32_t buttons : {0U, xr::Session::kTrigger, 0U}) {
            const xr::SessionClient::InputSource right{.id = 4, .handedness = xr::Session::Handedness::Right, .targetRayMode = xr::Session::TargetRayMode::TrackedPointer, .aim = aim, .buttons = buttons};
            runtime.inputs = {{.state = right, .profile = ""}};
            heard.clear();
            fixture.frames(1);
            controllers.update(*session, camera);
            taken = taken || std::ranges::any_of(heard, [](const XrControllers3D::RayEvent& event) { return event.type == XrControllers3D::RayEvent::Type::Press && event.taken; });
        }

        return taken;
    };
    // clang-format on
    EXPECT_TRUE(press(0.0F));
    EXPECT_EQ(ui.getFocusedSurface(), panel->getSurface().get());
    EXPECT_FALSE(press(1.5F));
}

// A runtime that draws its own models of the controllers asks for the extensions of glTF that the engine reads, and once the file of the right one loaded it takes the place of the model of Haylen, with the node that the runtime moves at its new place and the node it hides gone with its child, while the left one, whose file does not load, leaves the model of Haylen, and every model leaves once the runtime no longer offers it.
TEST_F(XrControllers3DTest, ShowsTheModelsOfTheRuntimeWithTheNodesThatItMoves) {
    const xr::SessionClient::ModelNode moved{.visible = true, .pose = {.position = {-3.0F, 0.0F, 0.0F}, .orientation = math::Quat::identity()}};
    const xr::SessionClient::ModelNode hidden{.visible = false, .pose = {.position = {}, .orientation = math::Quat::identity()}};
    xr::SessionClient::Model model{.id = 9, .handedness = xr::Session::Handedness::Right, .location = {.tracked = true, .pose = {.position = {0.0F, 1.0F, 0.0F}, .orientation = math::Quat::identity()}}, .nodeCount = 2};
    runtime.models = {{.state = model, .data = toBytes(test::TestFiles::read(test::GltfFiles::getFolder() / "content" / "hierarchy.glb")), .nodes = {{"Left", moved}, {"Turned", hidden}}}};
    model.id = 10;
    model.handedness = xr::Session::Handedness::Left;
    runtime.models.push_back({.state = model, .data = std::vector<std::byte>(16, std::byte{7}), .nodes = {{"Left", moved}, {"Turned", hidden}}});

    const xr::SessionClient::Location away{.tracked = true, .pose = {.position = {0.0F, 1.4F, -0.3F}, .orientation = math::Quat::fromAxisAngle(math::Vec3::up(), 3.0F)}};
    const xr::SessionClient::InputSource right{.id = 4, .handedness = xr::Session::Handedness::Right, .targetRayMode = xr::Session::TargetRayMode::TrackedPointer, .aim = away, .hasGrip = true, .grip = away};
    const xr::SessionClient::InputSource left{.id = 5, .handedness = xr::Session::Handedness::Left, .targetRayMode = xr::Session::TargetRayMode::TrackedPointer, .aim = away, .hasGrip = true, .grip = away};
    runtime.inputs = {{.state = right, .profile = ""}, {.state = left, .profile = ""}};

    XrControllers3D controllers(fixture.engine().getGraphics(), fixture.engine().getJobs(), fixture.engine().getService<graphics::ImageDecoders>(), fixture.engine().getService<Graphics3DPlugin>().getShaders(), world, {});
    fixture.frames(1);
    controllers.update(*session, camera);
    ASSERT_TRUE(runtime.modelExtensions.has_value());
    EXPECT_NE(std::ranges::find(*runtime.modelExtensions, "KHR_texture_transform"), runtime.modelExtensions->end());
    EXPECT_EQ(countVisible(), 19U);

    // clang-format off
    const bool loaded = fixture.frameUntil([&] {
        controllers.update(*session, camera);
        return countVisible() == 14U;
    });
    // clang-format on
    ASSERT_TRUE(loaded);

    // The root of the file stands at (1, 2, 3) in the space of the controller and turns the x axis of its children toward negative z.
    EXPECT_TRUE(isShownAt({1.0F, 3.0F, 6.0F}));
    EXPECT_TRUE(isShownAt({1.0F, 3.0F, 1.0F}));
    EXPECT_FALSE(isShownAt({1.0F, 3.0F, 5.0F}));

    runtime.models.clear();
    fixture.frames(1);
    controllers.update(*session, camera);
    EXPECT_EQ(countVisible(), 19U);
}

} // namespace haylen::graphics3d
