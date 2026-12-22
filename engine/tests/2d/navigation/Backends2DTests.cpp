#include <gtest/gtest.h>

#include <cstdint>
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

#include "haylen/2d/navigation/Backend2D.hpp"
#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavMeshBackend2D.hpp"
#include "haylen/2d/navigation/Navigation2DPlugin.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::navigation2d {

// A plugin adds a backend of 2D navigation of its own, which the app picks in `haylen.json`: every build, every `.navmesh2d` file and every crowd of the app goes through it, and it answers as the built-in backend does.
class Backends2DTest : public ::testing::Test {
  protected:
    // A backend that hands every build and every file to the built-in backend and counts them, with the default build of the task pool.
    class RelayBackend final : public Backend2D {
      public:
        explicit RelayBackend(std::shared_ptr<Backend2D> inner) noexcept : delaunay(std::move(inner)) {}

        [[nodiscard]] std::string_view getName() const noexcept override {
            return "relay";
        }

        [[nodiscard]] std::unique_ptr<NavMeshBackend2D> bake(const SourceGeometry2D& source, const NavMeshSettings2D& settings) const override {
            ++bakes;
            return delaunay->bake(source, settings);
        }

        [[nodiscard]] std::unique_ptr<NavMeshBackend2D> decode(std::span<const std::uint8_t> bytes, std::string_view file) const override {
            ++decodes;
            return delaunay->decode(bytes, file);
        }

        mutable int bakes = 0;
        mutable int decodes = 0;

      private:
        std::shared_ptr<Backend2D> delaunay;
    };

    // The plugin of the backend, which adds it in its `start`, after the plugin of the built-in backend.
    class RelayPlugin final : public core::Plugin {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.relay");
            definition.setName("Relay");
        }

        void start(core::Engine& engine) override {
            BackendRegistry2D& backends = engine.getService<Navigation2DPlugin>().getBackends();
            backend = std::make_shared<RelayBackend>(backends.get("delaunay"));
            backends.add(backend);
        }

        std::shared_ptr<RelayBackend> backend;
    };

    // A floor of 300 by 200 units split by a wall across x = 150 with a door around y = 100.
    [[nodiscard]] static SourceGeometry2D splitRoom() {
        SourceGeometry2D source;
        source.addBox({150.0F, 100.0F}, {150.0F, 100.0F});
        source.addBox({150.0F, 35.0F}, {5.0F, 35.0F}, 0.0F, SourceGeometry2D::kNone);
        source.addBox({150.0F, 165.0F}, {5.0F, 35.0F}, 0.0F, SourceGeometry2D::kNone);
        return source;
    }

    [[nodiscard]] static NavMeshSettings2D settings() {
        NavMeshSettings2D value;
        value.tileSize = 128.0F;
        return value;
    }

    [[nodiscard]] static std::vector<math::Vec2> walk(const NavMesh2D& mesh) {
        return mesh.findPath({20.0F, 20.0F}, {280.0F, 180.0F}).points;
    }

    // Starts an app with the relay plugin whose `haylen.json` names the backend of its meshes.
    void start(std::string_view backend) {
        const std::string app = std::format(R"({{"name": "Test App", "identifier": "com.haylen.app.tests", "navigation2d": {{"backend": "{}"}}}})", backend);

        // clang-format off
        fixture.emplace(std::map<std::string, std::string>{{"haylen.json", app}}, std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) {
            auto plugin = std::make_unique<RelayPlugin>();
            relay = plugin.get();
            set.add(std::move(plugin));
        }));
        // clang-format on
    }

    [[nodiscard]] Navigation2DPlugin& navigation() {
        return fixture->engine().getService<Navigation2DPlugin>();
    }

    RelayPlugin* relay = nullptr;
    std::optional<test::EngineFixture> fixture;
};

TEST_F(Backends2DTest, TheBackendOfAPluginThatTheAppPicksBuildsReadsAndWalksAsTheBuiltInBackend) {
    start("relay");
    ASSERT_NE(relay, nullptr);
    ASSERT_NE(relay->backend, nullptr);
    EXPECT_EQ(navigation().getBackends().getSelected()->getName(), "relay");
    EXPECT_EQ(navigation().getBackends().getNames(), (std::vector<std::string>{"delaunay", "relay"}));

    const SourceGeometry2D room = splitRoom();
    const NavMesh2D relayed = NavMesh2D::build(*navigation().getBackends().getSelected(), room, settings());
    const NavMesh2D direct = NavMesh2D::build(*navigation().getBackends().get("delaunay"), room, settings());
    EXPECT_EQ(relay->backend->bakes, 1);
    EXPECT_EQ(relayed.encode(), direct.encode());
    EXPECT_EQ(walk(relayed), walk(direct));
    EXPECT_GT(walk(direct).size(), 2U);

    Crowd2D crowd(relayed, {.maxAgents = 4});
    const Crowd2D::AgentId agent = crowd.addAgent({.position = {20.0F, 20.0F}, .radius = 8.0F});
    EXPECT_TRUE(crowd.setTarget(agent, {280.0F, 180.0F}));
    for (int step = 0; step < 60; ++step) {
        crowd.step(1.0F / 30.0F);
    }
    EXPECT_GT(crowd.getPosition(agent).x, 20.0F);
}

TEST_F(Backends2DTest, TheBackendOfAPluginBuildsOnTheTaskPoolAndReadsTheNavMeshFilesOfTheApp) {
    start("relay");
    ASSERT_NE(relay, nullptr);
    const auto room = std::make_shared<const SourceGeometry2D>(splitRoom());
    std::optional<core::JobSystem::Result<NavMesh2D>> result;
    NavMesh2D::buildAsync(fixture->engine().getJobs(), *navigation().getBackends().getSelected(), room, settings(), [&result](core::JobSystem::Result<NavMesh2D> value) { result = std::move(value); });
    ASSERT_TRUE(fixture->frameUntil([&result] { return result.has_value(); }));
    ASSERT_TRUE(result->isOk()) << result->error;
    EXPECT_EQ(relay->backend->bakes, 1);

    const std::vector<std::uint8_t> bytes = result->value->encode();
    const NavMesh2D read = NavMesh2D::decode(*navigation().getBackends().getSelected(), bytes, "levels/room.navmesh2d");
    EXPECT_EQ(relay->backend->decodes, 1);
    EXPECT_EQ(read.encode(), bytes);
}

TEST_F(Backends2DTest, AMeshOutlivesTheBackendThatBuiltIt) {
    start("relay");
    ASSERT_NE(relay, nullptr);
    const NavMesh2D mesh = NavMesh2D::build(*navigation().getBackends().getSelected(), splitRoom(), settings());
    navigation().getBackends().remove("relay");
    relay->backend.reset();

    EXPECT_GT(walk(mesh).size(), 2U);
    try {
        static_cast<void>(navigation().getBackends().getSelected());
        FAIL() << "A build took another backend in place of the one that the app picked.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The 2D navigation backend \"relay\" that new navigation meshes take is not registered. The registered backends are \"delaunay\".");
    }
}

TEST_F(Backends2DTest, AnAppThatNamesABackendThatNoPluginAddsBuildsNoMesh) {
    start("grid");
    try {
        static_cast<void>(navigation().getBackends().getSelected());
        FAIL() << "A build took the built-in backend in place of the one that the app named.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The 2D navigation backend \"grid\" that new navigation meshes take is not registered. The registered backends are \"delaunay\", \"relay\".");
    }
}

} // namespace haylen::navigation2d
