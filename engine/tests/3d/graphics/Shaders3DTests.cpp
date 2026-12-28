#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <set>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/DebugView3D.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/graphics/Shaders3D.hpp"
#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/StartHolds.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Shader.hpp"
#include "haylen/io/Package.hpp"
#include "support/ArrivingShadersPackage.hpp"
#include "support/DrawingScene.hpp"
#include "support/EngineFixture.hpp"
#include "support/MaterialShaders.hpp"
#include "support/ReadRecordingPackage.hpp"

namespace haylen::graphics3d {

// The shader packages of 3D that an app carries in `haylen-shaders`: read off the frame thread once the app uses 3D, decoded a program at a time, kept by the features of 3D that `haylen.json` declares, and refused for a draw that needs a feature the app left out.
class Shaders3DTest : public ::testing::Test {
  protected:
    [[nodiscard]] static MeshData3D makeTriangle(bool colors) {
        MeshData3D data;
        data.positions = {{-0.5F, -0.5F, 0.0F}, {0.5F, -0.5F, 0.0F}, {0.0F, 0.5F, 0.0F}};
        if (colors) {
            data.colors.assign(3, math::Color::white());
        }

        data.indices = {0, 1, 2};
        return data;
    }

    [[nodiscard]] static Mesh3D makeMesh(core::Engine& engine, bool colors) {
        return Mesh3D::create(engine.getGraphics(), makeTriangle(colors));
    }

    // Draws a world with one mesh in every frame from now on.
    static void drawMesh(test::EngineFixture& fixture, const Mesh3D& mesh) {
        const std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
        static_cast<void>(world->add({.mesh = mesh, .materials = {Material3D::create()}}));
        Camera3D camera;
        camera.position = {0.0F, 0.0F, 10.0F};
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([world, camera](core::Engine& engine) {
            engine.getService<graphics3d::Renderer3D>().render(world, camera);
        }));
        // clang-format on
    }

    // The shader packages of 3D that readers of the package opened so far.
    [[nodiscard]] static std::size_t countPackageReads(const test::ReadRecordingPackage& recording) {
        std::size_t count = 0;
        for (const auto& [path, thread] : recording.getReads()) {
            if (path.starts_with("haylen-shaders/")) {
                ++count;
            }
        }

        return count;
    }

    [[nodiscard]] static std::string features(std::string_view list) {
        return std::string(R"({"name": "Test App", "identifier": "com.haylen.app.tests", "graphics3d": {"features": )") + std::string(list) + "}}";
    }

    // What a frame draws: a mesh, or a triangle without one, with a material of the options, whose shader is the surface of the engine of the name, if any.
    struct Draw {
        Material3D::Options material{};
        std::optional<MeshData3D> mesh{};
        bool outlined = false;
        std::string_view surface{};
    };

    // Draws in an app with the features of the list until the shader packages of 3D read, and two frames more, and returns the sentence of the error of the engine, or nothing.
    [[nodiscard]] static std::string drawFirstFrames(std::string_view list, const Draw& draw) {
        test::EngineFixture fixture({{"haylen.json", features(list)}});
        const Shaders3D& shaders = fixture.engine().getService<graphics3d::Graphics3DPlugin>().getShaders();
        Material3D::Options material = draw.material;
        if (!draw.surface.empty()) {
            material.shader = shaders.getSurface(draw.surface);
        }

        const std::shared_ptr<RenderWorld3D> world = std::make_shared<RenderWorld3D>();
        RenderWorld3D::InstanceOptions instance{.mesh = Mesh3D::create(fixture.engine().getGraphics(), draw.mesh.value_or(makeTriangle(false))), .materials = {Material3D::create(material)}};
        if (draw.outlined) {
            instance.outline = RenderWorld3D::Outline{};
        }

        static_cast<void>(world->add(instance));
        Camera3D camera;
        camera.position = {0.0F, 0.0F, 10.0F};
        // clang-format off
        fixture.engine().getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([world, camera](core::Engine& engine) {
            engine.getService<graphics3d::Renderer3D>().render(world, camera);
        }));
        // clang-format on
        EXPECT_TRUE(fixture.frameUntil([&shaders, &fixture] { return shaders.isLoaded() || fixture.engine().getError() != nullptr; }));
        fixture.frames(2);
        return fixture.engine().getError() != nullptr ? std::string(fixture.engine().getError()->what()) : std::string();
    }
};

// An app reads no shader package of 3D until it uses 3D, and its first view starts the reads on the I/O pool and waits for them without drawing, in frames that are incomplete, so no frame reads or parses a package. `ShaderTest` shows that a view decodes only the chunks of the programs it draws.
TEST_F(Shaders3DTest, ReadsNoPackageBeforeTheFirstViewAndReadsThemOffTheFrameThread) {
    std::shared_ptr<test::ReadRecordingPackage> recording;
    // clang-format off
    test::EngineFixture fixture({}, nullptr, {.wrapPackage = [&recording](std::shared_ptr<io::Package> package) {
        recording = std::make_shared<test::ReadRecordingPackage>(std::move(package));
        return recording;
    }});
    // clang-format on
    const Shaders3D& shaders = fixture.engine().getService<graphics3d::Graphics3DPlugin>().getShaders();
    fixture.frames(3);
    EXPECT_EQ(countPackageReads(*recording), 0U);
    EXPECT_FALSE(shaders.isLoaded());

    // While the packages read, the view draws nothing and its frames are incomplete.
    const Renderer3D& renderer = fixture.engine().getService<graphics3d::Renderer3D>();
    recording->holdReads("haylen-shaders/");
    drawMesh(fixture, makeMesh(fixture.engine(), false));
    fixture.frames(2);
    EXPECT_TRUE(renderer.isReadingShaders());
    EXPECT_FALSE(shaders.isLoaded());
    EXPECT_EQ(renderer.getStats().views, 0U);
    EXPECT_FALSE(fixture.engine().isFrameComplete());

    recording->releaseReads();
    ASSERT_TRUE(fixture.frameUntil([&renderer] { return renderer.getStats().views == 1; }));
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_FALSE(renderer.isReadingShaders());
    EXPECT_EQ(countPackageReads(*recording), Features3D::kPackages.size());
    const std::thread::id frameThread = std::this_thread::get_id();
    for (const auto& [path, thread] : recording->getReads()) {
        EXPECT_FALSE(path.starts_with("haylen-shaders/") && thread == frameThread) << path;
    }
}

// The shader packages of a page come from the network, where a call never waits. The app starts once their index arrived, from which every shader answers before any frame, while the views wait for the code of what the app draws with, and the code of a surface shader comes only for an app that asks for it, also while it plays.
TEST_F(Shaders3DTest, WaitsForThePackagesOfThePageWithoutHoldingACall) {
    using Stage = test::ArrivingShadersPackage::Stage;
    std::shared_ptr<test::ArrivingShadersPackage> arriving;
    // clang-format off
    test::EngineFixture fixture({}, nullptr, {.wrapPackage = [&arriving](std::shared_ptr<io::Package> package) {
        arriving = std::make_shared<test::ArrivingShadersPackage>(std::move(package));
        return arriving;
    }});
    // clang-format on
    fixture.frames(2);
    EXPECT_TRUE(fixture.engine().getStartHolds().isHeld());
    arriving->setStage(Stage::Index);
    fixture.frames(2);
    EXPECT_FALSE(fixture.engine().getStartHolds().isHeld());

    const Shaders3D& shaders = fixture.engine().getService<graphics3d::Graphics3DPlugin>().getShaders();
    for (const auto& [name, needed] : Features3D::kPackages) {
        if (name != "mesh3d") {
            EXPECT_TRUE(shaders.getDeclared(name).isValid()) << name;
        }
    }

    const Material3D water = Material3D::create({.shader = shaders.getSurface("water")});
    const Renderer3D& renderer = fixture.engine().getService<graphics3d::Renderer3D>();
    drawMesh(fixture, makeMesh(fixture.engine(), false));
    fixture.frames(5);
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    EXPECT_EQ(renderer.getStats().views, 0U);
    EXPECT_FALSE(fixture.engine().isFrameComplete());

    arriving->setStage(Stage::Code);
    ASSERT_TRUE(fixture.frameUntil([&renderer] { return renderer.getStats().views == 1; }));
    EXPECT_EQ(fixture.engine().getError(), nullptr);
    const std::set<std::string> asked = arriving->getAsked();
    EXPECT_TRUE(asked.contains("mesh3d"));
    EXPECT_TRUE(asked.contains("water3d"));
    EXPECT_FALSE(asked.contains("retro3d"));

    arriving->setStage(Stage::Index);
    static_cast<void>(shaders.getSurface("retro"));
    fixture.frames(2);
    EXPECT_EQ(renderer.getStats().views, 0U);
    arriving->setStage(Stage::Code);
    EXPECT_TRUE(fixture.frameUntil([&renderer] { return renderer.getStats().views == 1; }));
}

// A part of a world may ask for a surface shader only as it prepares for a view, such as particles that show for the first time, so the view waits for its code without an error.
TEST_F(Shaders3DTest, HoldsAViewWhosePartAsksForAShaderAsItPrepares) {
    using Stage = test::ArrivingShadersPackage::Stage;

    class AskingPart final : public RenderWorld3D::Part {
      public:
        AskingPart(const Shaders3D& packages, Mesh3D shown) : shaders(packages), mesh(std::move(shown)) {}

        void prepare(RenderWorld3D& world) override {
            if (asks && !instance) {
                instance = world.add({.mesh = mesh, .materials = {Material3D::create({.shader = shaders.getSurface("retro")})}});
            }
        }

        void leave(RenderWorld3D& world) noexcept override {
            if (instance) {
                world.remove(*std::exchange(instance, std::nullopt));
            }
        }

        bool asks = false;

      private:
        const Shaders3D& shaders;
        Mesh3D mesh;
        std::optional<MeshInstance3D> instance;
    };

    std::shared_ptr<test::ArrivingShadersPackage> arriving;
    // clang-format off
    test::EngineFixture fixture({}, nullptr, {.wrapPackage = [&arriving](std::shared_ptr<io::Package> package) {
        arriving = std::make_shared<test::ArrivingShadersPackage>(std::move(package));
        arriving->setStage(Stage::Code);
        return arriving;
    }});
    core::Engine& engine = fixture.engine();
    const Renderer3D& renderer = engine.getService<graphics3d::Renderer3D>();
    const auto world = std::make_shared<RenderWorld3D>();
    const auto part = std::make_shared<AskingPart>(engine.getService<graphics3d::Graphics3DPlugin>().getShaders(), makeMesh(engine, false));
    world->addPart(part);
    Camera3D camera;
    camera.position = {0.0F, 0.0F, 10.0F};
    engine.getService<core::SceneManager>().replace(std::make_shared<test::DrawingScene>([world, camera](core::Engine& drawn) {
        drawn.getService<graphics3d::Renderer3D>().render(world, camera);
    }));
    // clang-format on
    ASSERT_TRUE(fixture.frameUntil([&] { return renderer.getStats().views == 1 && engine.isFrameComplete(); }));

    arriving->setStage(Stage::Index);
    part->asks = true;
    fixture.frames(4);
    EXPECT_EQ(engine.getError(), nullptr);
    EXPECT_FALSE(engine.isFrameComplete());
    EXPECT_EQ(renderer.getStats().drawCalls, 0U);

    arriving->setStage(Stage::Code);
    EXPECT_TRUE(fixture.frameUntil([&] { return renderer.getStats().drawCalls > 0 && engine.isFrameComplete(); }));
    EXPECT_EQ(engine.getError(), nullptr);
}

// Packages that could not come fail the first view with the reason, and an app that draws nothing in 3D starts and plays without them.
TEST_F(Shaders3DTest, FailsTheFirstViewWhenThePackagesOfThePageCouldNotCome) {
    std::shared_ptr<test::ArrivingShadersPackage> arriving;
    // clang-format off
    test::EngineFixture fixture({}, nullptr, {.wrapPackage = [&arriving](std::shared_ptr<io::Package> package) {
        arriving = std::make_shared<test::ArrivingShadersPackage>(std::move(package));
        return arriving;
    }});
    // clang-format on
    arriving->setStage(test::ArrivingShadersPackage::Stage::Failed);
    fixture.frames(3);
    EXPECT_FALSE(fixture.engine().getStartHolds().isHeld());
    EXPECT_EQ(fixture.engine().getError(), nullptr);

    drawMesh(fixture, makeMesh(fixture.engine(), false));
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.engine().getError() != nullptr; }));
    EXPECT_EQ(std::string(fixture.engine().getError()->what()), test::ArrivingShadersPackage::kFailure);
}

TEST_F(Shaders3DTest, GivesNoPackageOfAFeatureThatTheAppDidNotDeclare) {
    test::EngineFixture fixture({{"haylen.json", features(R"(["shadows"])")}});
    ASSERT_TRUE(fixture.readShaders3D());
    const Shaders3D& shaders = fixture.engine().getService<graphics3d::Graphics3DPlugin>().getShaders();
    EXPECT_TRUE(shaders.getFeatures().has("shadows"));
    EXPECT_FALSE(shaders.getFeatures().has("vertexColors"));
    EXPECT_THROW(static_cast<void>(shaders.get("weighted3d")), std::invalid_argument);
}

// A draw whose variant needs a feature of 3D that `graphics3d.features` leaves out fails at its first draw with the sentence that names the key, and never draws another variant, while one that needs none of the features left out draws.
TEST_F(Shaders3DTest, RefusesADrawThatNeedsAFeatureTheAppDidNotDeclare) {
    struct Case {
        std::string_view what;
        std::string_view features;
        Draw draw;
        std::string sentence;
    };

    MeshData3D skinned = makeTriangle(false);
    skinned.joints.assign(3, {0, 0, 0, 0});
    skinned.weights.assign(3, {1.0F, 0.0F, 0.0F, 0.0F});
    MeshData3D morphed = makeTriangle(false);
    morphed.morphTargets = {{.name = "lift", .positions = {{0.0F, 0.0F, 0.0F}, {0.0F, 0.0F, 0.0F}, {0.0F, 0.25F, 0.0F}}}};
    const Material3D::Options contoured{.contourWidth = 0.02F};
    const Material3D::Options masked{.projection = Material3D::Projection::Object, .alphaMode = Material3D::AlphaMode::Mask};
    const std::string untiled = "A material that tiles its textures at random along their texture coordinates draws on a mesh with texture coordinates, which the mesh it draws lacks. Give the mesh texture coordinates, or project the textures of the material along the world or the mesh with its \"projection\".";
    const Features3D every;
    const std::vector<Case> cases{
        {"A plain mesh", R"(["shadows"])", {}, ""}, {"A mesh with colors", R"(["shadows"])", {.mesh = makeTriangle(true)}, every.describeMissing("vertexColors")}, {"A skinned mesh", R"(["morphTargets"])", {.mesh = skinned}, every.describeMissing("skinning")}, {"A morphed mesh", R"(["skinning"])", {.mesh = morphed}, every.describeMissing("morphTargets")}, {"An outline that the app declares", R"(["outlines", "screenEffects"])", {.outlined = true}, ""}, {"An outline", R"(["screenEffects"])", {.outlined = true}, every.describeMissing("outlines")}, {"A contour that the app declares", R"(["contours"])", {.material = contoured}, ""}, {"A contour", R"(["shadows"])", {.material = contoured}, every.describeMissing("contours")}, {"Layers that the app declares", R"(["materialExtensions"])", {.material = {.clearcoat = 1.0F, .sheenColor = math::Color::white()}}, ""}, {"A layer", R"(["shadows"])", {.material = {.clearcoat = 1.0F}}, every.describeMissing("materialExtensions")}, {"Dispersion alone", R"(["shadows"])", {.material = {.dispersion = 0.5F}}, ""}, {"Projected textures that the app declares", R"(["materialExtensions"])", {.material = {.projection = Material3D::Projection::World}}, ""}, {"Projected textures with a mask", R"(["materialExtensions", "alphaMask"])", {.material = masked}, ""}, {"Projected textures", R"(["shadows"])", {.material = {.projection = Material3D::Projection::World}}, every.describeMissing("materialExtensions")}, {"Stochastic tiling without texture coordinates", R"(["materialExtensions"])", {.material = {.stochasticTiling = true}}, untiled},
    };
    for (const Case& tried : cases) {
        SCOPED_TRACE(tried.what);
        EXPECT_EQ(drawFirstFrames(tried.features, tried.draw), tried.sentence);
    }
}

// An app folder without shaders of 3D that an app launches draws with those of the first app of the process, over any number of launches, and reaches no other file of it.
TEST_F(Shaders3DTest, DrawsALaunchedFolderWithTheShadersOfTheFirstApp) {
    test::EngineFixture fixture({{"haylen.json", features(R"(["vertexColors"])")}, {"content/private.txt", "Private"}});
    fixture.launch({{"haylen.json", R"({"name": "First Launch"})"}});
    fixture.launch({{"haylen.json", R"({"name": "Second Launch"})"}});
    core::Engine& launched = fixture.engine();
    ASSERT_NE(launched.getShaderHost(), nullptr);
    EXPECT_EQ(launched.getShaderHost()->app, "Test App");
    EXPECT_FALSE(launched.getPackage().exists("content/private.txt"));
    EXPECT_FALSE(launched.getPackage().exists("haylen-shaders/../content/private.txt"));
    EXPECT_FALSE(launched.getPackage().assetExists("private.txt"));
    EXPECT_THROW(static_cast<void>(launched.getShaderHost()->packages->read("content/private.txt")), std::runtime_error);

    drawMesh(fixture, makeMesh(launched, true));
    const Renderer3D& renderer = launched.getService<graphics3d::Renderer3D>();
    ASSERT_TRUE(fixture.frameUntil([&renderer, &launched] { return renderer.getStats().views == 1 || launched.getError() != nullptr; }));
    EXPECT_EQ(launched.getError(), nullptr);
}

// A launched folder that draws with a feature which the first app left out says whose shaders lack it, since its own "haylen.json" keeps the feature.
TEST_F(Shaders3DTest, NamesTheAppWhoseShadersLackAFeatureOfALaunchedFolder) {
    test::EngineFixture fixture({{"haylen.json", features(R"(["shadows"])")}});
    fixture.launch({{"haylen.json", R"({"name": "First Launch"})"}});
    drawMesh(fixture, makeMesh(fixture.engine(), true));
    ASSERT_TRUE(fixture.frameUntil([&fixture] { return fixture.engine().getError() != nullptr; }));
    EXPECT_EQ(std::string(fixture.engine().getError()->what()), "The draw needs the feature of 3D \"vertexColors\". This app brings no shaders of 3D of its own, so it draws with those of the app \"Test App\" around it, whose \"graphics3d.features\" in \"haylen.json\" does not list the feature. Build this app, so its package holds the shaders that it draws with, or add \"vertexColors\" to \"graphics3d.features\" of \"Test App\".");
}

// The package of a material graph or a surface shader holds only the variants that the features of the app and the list of the graph keep, so a draw that needs another fails with the sentence that names each list that lacks the feature, and never draws the mesh without its colors.
TEST_F(Shaders3DTest, RefusesADrawThatNeedsAFeatureThatTheBuildLeftOutOfItsShader) {
    const std::vector<std::uint8_t> glow = test::MaterialShaders::read("surface-glow");
    const Material3D::Options graph{.model = Material3D::Model::Unlit, .shader = graphics::Shader::parse(test::MaterialShaders::without(glow, "color", std::vector<std::string_view>{"shadows"}))};
    const Material3D::Options plain{.model = Material3D::Model::Unlit, .shader = graphics::Shader::parse(test::MaterialShaders::without(glow, "color", std::nullopt))};
    EXPECT_EQ(drawFirstFrames(R"(["shadows", "vertexColors"])", {.material = graph}), "");
    EXPECT_EQ(drawFirstFrames(R"(["shadows", "vertexColors"])", {.material = graph, .mesh = makeTriangle(true)}), Features3D().describeMissingInGraph("vertexColors", "surface-glow.materialgraph"));
    EXPECT_EQ(drawFirstFrames(R"(["shadows"])", {.material = graph, .mesh = makeTriangle(true)}), Features3D::of({}, "The list").describeMissingInGraph("vertexColors", "surface-glow.materialgraph"));
    EXPECT_EQ(drawFirstFrames(R"(["shadows"])", {.material = plain, .mesh = makeTriangle(true)}), Features3D().describeMissing("vertexColors", "surface-glow"));
}

// A surface whose code reads the colors of its mesh while its own lines leave them out never draws the mesh without them: the sentence names the feature that the app leaves out first, and then the line to change.
TEST_F(Shaders3DTest, RefusesASurfaceThatReadsAnAttributeWhichNoneOfItsVariantsTakes) {
    const std::vector<std::uint8_t> painted = test::MaterialShaders::read("surface-painted");
    const Material3D::Options surface{.model = Material3D::Model::Unlit, .shader = graphics::Shader::parse(painted)};
    EXPECT_EQ(drawFirstFrames(R"(["shadows"])", {.material = surface}), "");
    EXPECT_EQ(drawFirstFrames(R"(["shadows"])", {.material = surface, .mesh = makeTriangle(true)}), Features3D().describeMissing("vertexColors", "surface-painted"));
    EXPECT_EQ(drawFirstFrames(R"(["vertexColors"])", {.material = surface, .mesh = makeTriangle(true)}), "The shader \"surface-painted\" reads the vertex colors of its mesh, which none of its variants takes, so the surface would draw without them. Add \"[color]\" to its \"@variants surface3d\" lines.");

    const Material3D::Options lit{.shader = graphics::Shader::parse(test::MaterialShaders::without(painted, "extensions", std::nullopt))};
    EXPECT_EQ(drawFirstFrames(R"(["shadows"])", {.material = lit}), Features3D().describeMissing("materialExtensions", "surface-painted"));
}

// No app edits the variants of a surface of the engine, so a draw that none of them serves fails with what its material and its mesh lack.
TEST_F(Shaders3DTest, NamesWhatADrawLacksForASurfaceOfTheEngine) {
    constexpr std::string_view kList = R"(["alphaMask", "materialExtensions", "materialTextures", "readyMaterials"])";
    EXPECT_EQ(drawFirstFrames(kList, {.material = {.model = Material3D::Model::Unlit}, .surface = "fur"}), "The surface shader \"fur\" of the engine needs a mesh with normals, a mesh with texture coordinates and a material of the alpha mode \"mask\" or \"hashed\", which this draw does not have.");
    EXPECT_EQ(drawFirstFrames(kList, {.surface = "energy"}), "The surface shader \"energy\" of the engine needs a material of the model \"unlit\", which this draw does not have.");
}

// An app that leaves out `contours` carries no shader of them and makes no normals for them, whatever its meshes ask for, while an app without the key makes them where hard edges need them.
TEST_F(Shaders3DTest, KeepsTheNormalsOfContoursOnlyInAnAppThatDeclaresThem) {
    const Features3D shadows = Features3D::readSection(core::Json::parse(R"({"features": ["shadows"]})"));
    EXPECT_EQ(shadows.findMissingPackage("contour3d"), "contours");
    for (const auto& [list, kept] : {std::pair{R"(["shadows"])", false}, std::pair{R"(["contours"])", true}}) {
        test::EngineFixture fixture({{"haylen.json", features(list)}});
        graphics::Device& device = fixture.engine().getGraphics();
        EXPECT_EQ(device.leavesOut(Features3D::kContours), !kept);
        EXPECT_EQ(Mesh3D::create(device, Primitives3D::box({}), {.contour = true}).getContourNormals().isValid(), kept);
    }
}

// An empty list leaves 3D out of the app: no package of 3D reads and a view of 3D fails with the sentence of the empty list.
TEST_F(Shaders3DTest, LeavesThreeDOutOfAnAppWithAnEmptyList) {
    test::EngineFixture fixture({{"haylen.json", features("[]")}});
    const Shaders3D& shaders = fixture.engine().getService<graphics3d::Graphics3DPlugin>().getShaders();
    EXPECT_TRUE(shaders.isLoaded());
    EXPECT_FALSE(shaders.getFeatures().hasAny());
    EXPECT_THROW(static_cast<void>(shaders.get("mesh3d")), std::invalid_argument);

    drawMesh(fixture, makeMesh(fixture.engine(), false));
    fixture.frames(2);
    ASSERT_NE(fixture.engine().getError(), nullptr);
    EXPECT_EQ(std::string(fixture.engine().getError()->what()), Features3D().describeMissing(""));
}

// A debug view needs the features that keep what it reads: the G-buffer for each of them, the outlines for the ones that draw the layers of the surfaces and the motion for the velocity.
TEST_F(Shaders3DTest, RefusesADebugViewWithoutTheFeaturesThatItReads) {
    struct Case {
        std::string_view kept;
        DebugView3D view = DebugView3D::None;
        std::string_view missing;
    };

    const std::array<Case, 6> cases{{
        {R"(["shadows"])", DebugView3D::Roughness, "screenEffects"},
        {R"(["transmission"])", DebugView3D::Roughness, ""},
        {R"(["transmission"])", DebugView3D::Velocity, "screenEffects"},
        {R"(["screenEffects"])", DebugView3D::Overdraw, "outlines"},
        {R"(["screenEffects", "outlines"])", DebugView3D::Overdraw, ""},
        {R"(["shadows"])", DebugView3D::None, ""},
    }};
    for (const Case& tried : cases) {
        SCOPED_TRACE(std::format("{} with {}", core::EnumNames<DebugView3D>::name(tried.view), tried.kept));
        test::EngineFixture fixture({{"haylen.json", features(tried.kept)}});
        ASSERT_TRUE(fixture.readShaders3D());
        Renderer3D& renderer = fixture.engine().getService<Renderer3D>();
        std::string failure;
        try {
            renderer.setDebugView(tried.view);
        } catch (const std::invalid_argument& error) {
            failure = error.what();
        }

        EXPECT_EQ(failure, tried.missing.empty() ? "" : Features3D().describeMissing(tried.missing));
        EXPECT_EQ(renderer.getDebugView(), tried.missing.empty() ? tried.view : DebugView3D::None);
        drawMesh(fixture, makeMesh(fixture.engine(), false));
        fixture.frames(3);
        EXPECT_EQ(fixture.engine().getError(), nullptr);
    }
}

TEST_F(Shaders3DTest, KeepsTheGBufferForTheEffectsOfTheScreenOrForTransmission) {
    const std::vector<std::string_view> gbuffer{"gbuffer", "normal"};
    EXPECT_EQ(Features3D::readSection(core::Json::parse(R"({"features": ["transmission"]})")).findMissing(gbuffer), std::nullopt);
    EXPECT_EQ(Features3D::readSection(core::Json::parse(R"({"features": ["screenEffects"]})")).findMissing(gbuffer), std::nullopt);
    EXPECT_EQ(Features3D::readSection(core::Json::parse(R"({"features": ["shadows"]})")).findMissing(gbuffer), "screenEffects");
    const Features3D app = Features3D::readSection(core::Json::parse(R"({"features": ["shadows", "transmission"]})"));
    const std::vector<std::string_view> shadows{"shadows"};
    EXPECT_EQ(Features3D::of(shadows, "The list").findMissing(gbuffer, app), "transmission");
    const std::vector<std::string_view> motion{"gbuffer", "motion"};
    EXPECT_EQ(Features3D::readSection(core::Json::parse(R"({"features": ["transmission"]})")).findMissing(motion), "screenEffects");
}

TEST_F(Shaders3DTest, ReadsTheFeaturesOfHaylenJson) {
    EXPECT_FALSE(Features3D::readSection(core::Json::object()).isDeclared());
    EXPECT_TRUE(Features3D::readSection(core::Json::object()).has("transmission"));
    const Features3D declared = Features3D::readSection(core::Json::parse(R"({"features": ["materialTextures", "alphaMask"]})"));
    EXPECT_TRUE(declared.isDeclared());
    EXPECT_TRUE(declared.has("alphaMask"));
    EXPECT_FALSE(declared.has("shadows"));
    const std::vector<std::string_view> masked{"lit", "normal", "maps", "mask"};
    EXPECT_EQ(declared.findMissing(masked), std::nullopt);
    const std::vector<std::string_view> shadowed{"lit", "shadows"};
    EXPECT_EQ(declared.findMissing(shadowed), "shadows");
    const std::vector<std::string_view> softened{"lit", "shadows", "pcss"};
    const Features3D shadows = Features3D::readSection(core::Json::parse(R"({"features": ["shadows"]})"));
    EXPECT_EQ(shadows.findMissing(softened), "softShadows");
    const std::vector<std::string_view> lamped{"lit", "shadows", "lampshadows"};
    EXPECT_EQ(shadows.findMissing(lamped), "lampShadows");
    EXPECT_EQ(declared.findMissingPackage("occlusion3d"), "screenEffects");
    EXPECT_EQ(declared.findMissingPackage("mesh3d"), std::nullopt);
    EXPECT_EQ(declared.findMissingPackage("trail3d"), "vertexColors");
    EXPECT_EQ(declared.findMissingPackage("text3d"), "vertexColors");
    EXPECT_EQ(declared.findMissingPackage("effects3d"), "readyMaterials");
    EXPECT_EQ(declared.findMissingPackage("sprite3d"), std::nullopt);
    EXPECT_EQ(Features3D::readSection(core::Json::parse(R"({"features": ["vertexColors"]})")).findMissingPackage("trail3d"), "materialTextures");
    EXPECT_THROW(static_cast<void>(declared.findMissingPackage("missing3d")), std::invalid_argument);

    // clang-format off
    const auto error = [](const char* text) {
        try {
            static_cast<void>(Features3D::readSection(core::Json::parse(text)));
        } catch (const std::invalid_argument& failure) {
            return std::string(failure.what());
        }

        return std::string();
    };
    // clang-format on
    EXPECT_EQ(error(R"({"features": "shadows"})"), "The value of \"graphics3d.features\" in \"haylen.json\" must be a list of the features of 3D the app draws with, such as [\"shadows\", \"materialTextures\"], or [] for an app without 3D.");
    EXPECT_EQ(error(R"({"features": ["shadow"]})"), "Item 1 of \"graphics3d.features\" in \"haylen.json\" must be one of \"alphaMask\", \"contours\", \"displayModels\", \"lampShadows\", \"logarithmicDepth\", \"materialDisplacement\", \"materialExtensions\", \"materialTextures\", \"morphTargets\", \"outlines\", \"pathTracing\", \"readyMaterials\", \"screenEffects\", \"shadows\", \"simpleModels\", \"skinning\", \"softShadows\", \"stereoViews\", \"transmission\", \"transparentViews\", \"vertexColors\", \"weightedTransparency\", \"wireframes\" and \"worldEffects\".");
    EXPECT_EQ(error(R"({"features": ["shadows", "shadows"]})"), "The feature \"shadows\" appears twice in \"graphics3d.features\" in \"haylen.json\".");
}

} // namespace haylen::graphics3d
