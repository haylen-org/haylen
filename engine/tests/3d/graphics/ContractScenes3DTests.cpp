#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "ScenePlugin.h"
#include "haylen/3d/graphics/Materials3DClient.hpp"
#include "haylen/3d/graphics/Model3D.hpp"
#include "haylen/3d/graphics/Models3DClient.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/RenderWorlds3DClient.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/math/Mat4.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::graphics3d {

// The scene of a plugin of C, whose instances the plugin moves in every frame and whose files load as models of the engine.
class ContractScenes3DTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.frames(1);
        object = fixture.engine().findObject(core::Names::intern(TEST_SCENE_SERVICE));
        const std::vector<std::uint8_t> file = test::GltfFiles::glb(test::GltfFiles::triangle());
        ASSERT_EQ(getScene().decodeModel(object.self, reinterpret_cast<const char*>(file.data()), file.size(), &error), HAYLEN_RESULT_OK) << refusal;
        ASSERT_TRUE(fixture.frameUntil([&] { return getScene().hasModel(object.self); }));
    }

    [[nodiscard]] const TestSceneTable& getScene() const {
        return *static_cast<const TestSceneTable*>(object.table);
    }

    [[nodiscard]] HaylenResult moveTo(float x) {
        return getScene().move(object.self, {x, 0.0F, 0.0F}, {x, 1.0F, 0.0F}, &error);
    }

    static void keep(void* user, HaylenString message, HaylenString) {
        static_cast<ContractScenes3DTest*>(user)->refusal.assign(message.data, message.size);
    }

    test::EngineFixture fixture{{{"content/models/garden.wall", "3"}}, nullptr, {.appPlugins = {{.id = "c-scene", .entry = &haylen_plugin_c_scene}}}};
    HaylenObject object{};
    std::string refusal;
    HaylenError error{.user = this, .write = &keep};
};

TEST_F(ContractScenes3DTest, MovesAMeshAndAModelInEveryFrameWithoutAllocating) {
    ASSERT_EQ(moveTo(0.0F), HAYLEN_RESULT_OK) << refusal;
    fixture.frames(1);
    std::size_t allocations = 0;
    for (int frame = 1; frame <= 8; ++frame) {
        {
            const test::AllocationTracker tracker;
            EXPECT_EQ(moveTo(static_cast<float>(frame)), HAYLEN_RESULT_OK) << refusal;
            allocations += tracker.getAllocations();
        }

        fixture.frames(1);
    }

    EXPECT_EQ(allocations, 0U);
}

TEST_F(ContractScenes3DTest, TheInstancesOfAnOwnerThatEndedSayWhatHappened) {
    getScene().retire(object.self);
    EXPECT_EQ(moveTo(1.0F), HAYLEN_RESULT_STALE);
    EXPECT_NE(refusal.find("was removed or its owner ended."), std::string::npos) << refusal;
}

// What a refused call left in the world would draw until the world ends, since no handle names it.
TEST_F(ContractScenes3DTest, AnOwnerThatEndedPlacesNothingInTheWorld) {
    core::Engine& engine = fixture.engine();
    const auto worlds = engine.getClient<RenderWorlds3DClient>();
    const auto models = engine.getClient<Models3DClient>();
    const auto paints = engine.getClient<Materials3DClient>();
    const auto lifetimes = engine.getClient<core::LifetimesClient>();
    auto wall = engine.getAssets().load<Model3D>("model3d", "models/garden.wall");
    const HaylenHandle model = models.fromInstance({.type = engine.getTypes().get<Model3D>().getId(), .pointer = &wall}, 0);
    const HaylenHandle mesh = models.getMesh(model, 0, 0);
    const HaylenHandle world = worlds.create(0, {});
    const auto& shown = *static_cast<const RenderWorld3D*>(worlds.getInstance(world).pointer);

    // A mesh takes at least one material, which the defaults of an instance leave to the plugin.
    const std::array<HaylenHandle, 1> materials{paints.create(0, paints.getDefaults())};
    RenderWorlds3DClient::Options options = worlds.getDefaults();
    options.materials = materials;

    const HaylenOwner owner = lifetimes.create({});
    static_cast<void>(worlds.addMesh(world, mesh, math::Mat4::identity(), options, owner));
    static_cast<void>(worlds.addLight(world, worlds.getDefaultLight(), owner));
    static_cast<void>(worlds.holdLoading(world, owner));
    EXPECT_EQ(shown.size(), 1U);
    EXPECT_EQ(shown.getLightCount(), 1U);
    EXPECT_TRUE(shown.isLoading());

    lifetimes.end(owner);
    EXPECT_THROW(static_cast<void>(worlds.addMesh(world, mesh, math::Mat4::identity(), options, owner)), core::ContractError);
    EXPECT_THROW(static_cast<void>(worlds.addModel(world, model, math::Mat4::identity(), options, owner)), core::ContractError);
    EXPECT_THROW(static_cast<void>(worlds.addLight(world, worlds.getDefaultLight(), owner)), core::ContractError);
    EXPECT_THROW(static_cast<void>(worlds.holdLoading(world, owner)), core::ContractError);
    EXPECT_EQ(shown.size(), 0U);
    EXPECT_EQ(shown.getLightCount(), 0U);
    EXPECT_FALSE(shown.isLoading());
}

// A load that names the type of the engine takes the model that the plugin made, and a changed file with other nodes gives the live model its contents.
TEST_F(ContractScenes3DTest, ATypeOfAPluginLoadsAsAModelOfTheEngine) {
    constexpr std::string_view kLonger = "5";
    assets::Manager& manager = fixture.engine().getAssets();
    {
        const auto wall = manager.load<Model3D>("model3d", "models/garden.wall");
        ASSERT_EQ(wall.getNodes().size(), 3U);
        EXPECT_EQ(wall.getMeshes().size(), 1U);
        EXPECT_EQ(wall.getNodes()[2].parent, 1U);

        fixture.package().setFile("content/models/garden.wall", {kLonger.begin(), kLonger.end()});
        EXPECT_EQ(manager.reload("models/garden.wall"), (assets::Manager::Reload{.inPlace = 1}));
        EXPECT_EQ(wall.getNodes().size(), 5U);
        EXPECT_EQ(getScene().getReleases(object.self), 1U);
    }

    EXPECT_EQ(getScene().getReleases(object.self), 2U);
}

} // namespace haylen::graphics3d
