#include <gtest/gtest.h>

#include <format>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/navigation/Backend3D.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/NavMeshBackend3D.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/math/Quat.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::navigation3d {

// A plugin adds a backend of 3D navigation of its own, which the app picks in `haylen.json`: every bake, every `.navmesh` file and every crowd of the app goes through it, and it answers as the built-in backend does.
class Backends3DTest : public ::testing::Test {
  protected:
    // A backend that hands every bake and every file to the built-in backend and counts them, with the default bake of the task pool.
    class RelayBackend final : public Backend3D {
      public:
        explicit RelayBackend(std::shared_ptr<Backend3D> inner) noexcept : recast(std::move(inner)) {}

        [[nodiscard]] std::string_view getName() const noexcept override {
            return "relay";
        }

        [[nodiscard]] std::unique_ptr<NavMeshBackend3D> bake(const SourceGeometry3D& source, const NavMeshSettings3D& settings) const override {
            ++bakes;
            return recast->bake(source, settings);
        }

        [[nodiscard]] std::unique_ptr<NavMeshBackend3D> decode(std::span<const std::uint8_t> bytes, std::string_view file) const override {
            ++decodes;
            return recast->decode(bytes, file);
        }

        mutable int bakes = 0;
        mutable int decodes = 0;

      private:
        std::shared_ptr<Backend3D> recast;
    };

    // The plugin of the backend, which adds it in its `start`, after the plugin of the built-in backend.
    class RelayPlugin final : public core::Plugin {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.relay");
            definition.setName("Relay");
        }

        void start(core::Engine& engine) override {
            BackendRegistry3D& backends = engine.getService<Navigation3DPlugin>().getBackends();
            backend = std::make_shared<RelayBackend>(backends.get("recast"));
            backends.add(backend);
        }

        std::shared_ptr<RelayBackend> backend;
    };

    // A floor of 30 meters split by a wall across x = 0 with a door of 2 meters around z = 0.
    [[nodiscard]] static SourceGeometry3D splitRoom() {
        SourceGeometry3D source;
        const std::vector<math::Vec3> corners{{-15.0F, 0.0F, -15.0F}, {-15.0F, 0.0F, 15.0F}, {15.0F, 0.0F, 15.0F}, {15.0F, 0.0F, -15.0F}};
        const std::vector<std::uint32_t> indices{0, 1, 2, 0, 2, 3};
        source.addMesh(corners, indices);
        source.addBox({.center = {0.0F, 1.5F, -8.5F}, .rotation = math::Quat::identity(), .halfExtents = {0.25F, 1.5F, 7.0F}});
        source.addBox({.center = {0.0F, 1.5F, 8.5F}, .rotation = math::Quat::identity(), .halfExtents = {0.25F, 1.5F, 7.0F}});
        return source;
    }

    [[nodiscard]] static NavMeshSettings3D settings() {
        NavMeshSettings3D value;
        value.tileSize = 9.6F;
        value.agentRadius = 0.4F;
        return value;
    }

    [[nodiscard]] static std::vector<math::Vec3> walk(const NavMesh3D& mesh) {
        return mesh.findPath({-10.0F, 0.0F, -10.0F}, {10.0F, 0.0F, 10.0F}).points;
    }

    // Starts an app with the relay plugin whose `haylen.json` names the backend of its meshes.
    void start(std::string_view backend) {
        const std::string app = std::format(R"({{"name": "Test App", "identifier": "com.haylen.app.tests", "navigation3d": {{"backend": "{}"}}}})", backend);

        // clang-format off
        fixture.emplace(std::map<std::string, std::string>{{"haylen.json", app}}, std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) {
            auto plugin = std::make_unique<RelayPlugin>();
            relay = plugin.get();
            set.add(std::move(plugin));
        }));
        // clang-format on
    }

    [[nodiscard]] Navigation3DPlugin& navigation() {
        return fixture->engine().getService<Navigation3DPlugin>();
    }

    RelayPlugin* relay = nullptr;
    std::optional<test::EngineFixture> fixture;
};

TEST_F(Backends3DTest, TheBackendOfAPluginThatTheAppPicksBakesReadsAndWalksAsTheBuiltInBackend) {
    start("relay");
    ASSERT_NE(relay, nullptr);
    ASSERT_NE(relay->backend, nullptr);
    EXPECT_EQ(navigation().getBackends().getSelected()->getName(), "relay");
    EXPECT_EQ(navigation().getBackends().getNames(), (std::vector<std::string>{"recast", "relay"}));

    const SourceGeometry3D room = splitRoom();
    const NavMesh3D relayed = NavMesh3D::build(*navigation().getBackends().getSelected(), room, settings());
    const NavMesh3D direct = NavMesh3D::build(*navigation().getBackends().get("recast"), room, settings());
    EXPECT_EQ(relay->backend->bakes, 1);
    EXPECT_EQ(relayed.encode(), direct.encode());
    EXPECT_EQ(walk(relayed), walk(direct));
    EXPECT_GT(walk(direct).size(), 2U);

    Crowd3D crowd(relayed, {.maxAgents = 4});
    const Crowd3D::AgentId agent = crowd.addAgent({.position = {-10.0F, 0.0F, -10.0F}});
    EXPECT_TRUE(crowd.setTarget(agent, {10.0F, 0.0F, 10.0F}));
    for (int step = 0; step < 60; ++step) {
        crowd.step(1.0F / 30.0F);
    }
    EXPECT_GT(crowd.getPosition(agent).x, -10.0F);
}

TEST_F(Backends3DTest, TheBackendOfAPluginBakesOnTheTaskPoolAndReadsTheNavMeshFilesOfTheApp) {
    start("relay");
    ASSERT_NE(relay, nullptr);
    const auto room = std::make_shared<const SourceGeometry3D>(splitRoom());
    std::optional<core::JobSystem::Result<NavMesh3D>> result;
    NavMesh3D::buildAsync(fixture->engine().getJobs(), *navigation().getBackends().getSelected(), room, settings(), [&result](core::JobSystem::Result<NavMesh3D> value) { result = std::move(value); });
    ASSERT_TRUE(fixture->frameUntil([&result] { return result.has_value(); }));
    ASSERT_TRUE(result->isOk()) << result->error;
    EXPECT_EQ(relay->backend->bakes, 1);

    const std::vector<std::uint8_t> bytes = result->value->encode();
    const NavMesh3D read = NavMesh3D::decode(*navigation().getBackends().getSelected(), bytes, "levels/room.navmesh");
    EXPECT_EQ(relay->backend->decodes, 1);
    EXPECT_EQ(read.encode(), bytes);
}

TEST_F(Backends3DTest, AMeshOutlivesTheBackendThatBakedIt) {
    start("relay");
    ASSERT_NE(relay, nullptr);
    const NavMesh3D mesh = NavMesh3D::build(*navigation().getBackends().getSelected(), splitRoom(), settings());
    navigation().getBackends().remove("relay");
    relay->backend.reset();

    EXPECT_GT(walk(mesh).size(), 2U);
    try {
        static_cast<void>(navigation().getBackends().getSelected());
        FAIL() << "A bake took another backend in place of the one that the app picked.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The 3D navigation backend \"relay\" that new navigation meshes take is not registered. The registered backends are \"recast\".");
    }
}

TEST_F(Backends3DTest, AnAppThatNamesABackendThatNoPluginAddsBakesNoMesh) {
    start("town");
    try {
        static_cast<void>(navigation().getBackends().getSelected());
        FAIL() << "A bake took the built-in backend in place of the one that the app named.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The 3D navigation backend \"town\" that new navigation meshes take is not registered. The registered backends are \"recast\", \"relay\".");
    }
}

} // namespace haylen::navigation3d
