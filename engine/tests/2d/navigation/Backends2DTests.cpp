#include <gtest/gtest.h>

#include <cstddef>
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

#include "2d/navigation/ContractTypes2D.hpp"
#include "haylen/2d/navigation/Backend2DClient.hpp"
#include "haylen/2d/navigation/Backend2DProvider.hpp"
#include "haylen/2d/navigation/Backends2DClient.hpp"
#include "haylen/2d/navigation/BakeSettings2D.hpp"
#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/Crowd2DClient.hpp"
#include "haylen/2d/navigation/NavGeometry2D.hpp"
#include "haylen/2d/navigation/NavLink2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavMesh2DClient.hpp"
#include "haylen/2d/navigation/NavObstacle2D.hpp"
#include "haylen/2d/navigation/Navigation2DPlugin.hpp"
#include "haylen/2d/navigation/NavigationCapabilities2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Result.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::navigation2d {

// A plugin adds a backend of 2D navigation of its own through the registry of the contract, which the app picks in `haylen.json`: every build, every `.navmesh2d` file and every crowd of the app goes through it, and it answers as the built-in backend does.
class Backends2DTest : public ::testing::Test {
  protected:
    // A backend of a plugin that hands every build and every file to the built-in backend through the tables of the contract and counts them, so every call of a mesh and a crowd crosses the contract to the plugin and back to the engine.
    class RelayBackend final : public Backend2DProvider {
      public:
        explicit RelayBackend(Backend2DClient inner) noexcept : Backend2DProvider(this), delaunay(inner) {}

        [[nodiscard]] std::string_view getName() noexcept override {
            return "relay";
        }

        [[nodiscard]] NavigationCapabilities2D getCapabilities() noexcept override {
            return delaunay.getCapabilities();
        }

        [[nodiscard]] NavMesh2DClient bake(const NavGeometry2D& geometry, const BakeSettings2D& settings) override {
            ++bakes;
            return delaunay.bake(geometry, settings);
        }

        [[nodiscard]] NavMesh2DClient decode(std::span<const std::byte> bytes, std::string_view file) override {
            ++decodes;
            return delaunay.decode(bytes, file);
        }

        int bakes = 0;
        int decodes = 0;

      private:
        Backend2DClient delaunay;
    };

    // The plugin of the backend, which adds it through the registry of the contract under an owner that ends when the plugin stops or when the test ends it.
    class RelayPlugin final : public core::Plugin {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.relay");
            definition.setName("Relay");
            definition.require(Backends2DClient::kName, backendsObject);
            definition.require(core::LifetimesClient::kName, lifetimesObject);
        }

        void start(core::Engine&) override {
            const Backends2DClient backends(backendsObject);
            owner = core::LifetimesClient(lifetimesObject).create({.parent = 0, .next = nullptr});
            backend = std::make_unique<RelayBackend>(backends.find("delaunay"));
            backends.add(backend->getClient(), owner);
        }

        void stop(core::Engine&) override {
            leave();
        }

        void leave() const noexcept {
            core::LifetimesClient(lifetimesObject).end(owner);
        }

        std::unique_ptr<RelayBackend> backend;

      private:
        HaylenObject backendsObject{};
        HaylenObject lifetimesObject{};
        HaylenOwner owner = 0;
    };

    // A floor of 300 by 200 units split by a wall across x = 150 with a door around y = 100.
    [[nodiscard]] static SourceGeometry2D splitRoom() {
        SourceGeometry2D source;
        source.addBox({150.0F, 100.0F}, {150.0F, 100.0F});
        source.addBox({150.0F, 35.0F}, {5.0F, 35.0F}, {.area = SourceGeometry2D::kNone});
        source.addBox({150.0F, 165.0F}, {5.0F, 35.0F}, {.area = SourceGeometry2D::kNone});
        return source;
    }

    [[nodiscard]] static NavMeshSettings2D settings() {
        NavMeshSettings2D value;
        value.tileSize = 128.0F;
        return value;
    }

    [[nodiscard]] static std::vector<math::Vec2> walk(const NavMesh2D& mesh) {
        return mesh.findPath({20.0F, 20.0F}, {280.0F, 20.0F}).points;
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
    NavMesh2D relayed = NavMesh2D::build(*navigation().getBackends().getSelected(), room, settings());
    NavMesh2D direct = NavMesh2D::build(*navigation().getBackends().get("delaunay"), room, settings());
    EXPECT_EQ(relay->backend->bakes, 1);
    EXPECT_EQ(relayed.encode(), direct.encode());
    EXPECT_EQ(relayed.getSettings(), direct.getSettings());
    EXPECT_EQ(relayed.getAreas(), direct.getAreas());
    EXPECT_EQ(relayed.getPolygonCount(), direct.getPolygonCount());
    EXPECT_EQ(relayed.getTriangles().corners, direct.getTriangles().corners);
    EXPECT_EQ(walk(relayed), walk(direct));
    EXPECT_GT(walk(direct).size(), 2U);

    const NavLink2D jump{.from = {20.0F, 180.0F}, .to = {280.0F, 180.0F}, .radius = 8.0F, .bidirectional = false, .kind = NavLink2D::Kind::Jump, .area = "ground"};
    const std::uint32_t link = relayed.addLink(jump);
    EXPECT_EQ(relayed.getLink(link), jump);
    EXPECT_EQ(relayed.getLinkCount(), 1U);

    const NavObstacle2D crate = NavObstacle2D::polygon({60.0F, 150.0F}, {{-10.0F, -10.0F}, {10.0F, -10.0F}, {0.0F, 10.0F}}, 0.5F);
    const std::uint32_t obstacle = relayed.addObstacle(crate);
    EXPECT_EQ(relayed.getObstacle(obstacle), crate);
    EXPECT_EQ(relayed.getObstacleCount(), 1U);

    Crowd2D crowd(relayed, {.maxAgents = 4});
    const Crowd2D::AgentId agent = crowd.addAgent({.position = {20.0F, 20.0F}, .radius = 8.0F});
    EXPECT_EQ(crowd.getAgents(), (std::vector<Crowd2D::AgentId>{agent}));
    EXPECT_TRUE(crowd.setTarget(agent, {280.0F, 180.0F}));
    EXPECT_TRUE(crowd.getTarget(agent).has_value());
    for (int step = 0; step < 60; ++step) {
        crowd.step(1.0F / 30.0F);
    }
    EXPECT_GT(crowd.getPosition(agent).x, 20.0F);
    EXPECT_EQ(crowd.getState(agent), Crowd2D::AgentState::Walking);
}

TEST_F(Backends2DTest, TheBackendOfAPluginBuildsOnTheTaskPoolAndReadsTheNavMeshFilesOfTheApp) {
    start("relay");
    ASSERT_NE(relay, nullptr);
    const auto room = std::make_shared<const SourceGeometry2D>(splitRoom());
    std::optional<core::Result<NavMesh2D>> result;
    NavMesh2D::buildAsync(fixture->engine().getJobs(), *navigation().getBackends().getSelected(), room, settings(), [&result](core::Result<NavMesh2D> value) { result = std::move(value); });
    ASSERT_TRUE(fixture->frameUntil([&result] { return result.has_value(); }));
    ASSERT_TRUE(result->isOk()) << result->getFailure().message;
    EXPECT_EQ(relay->backend->bakes, 1);

    const std::vector<std::uint8_t> bytes = result->getValue().encode();
    const NavMesh2D read = NavMesh2D::decode(*navigation().getBackends().getSelected(), bytes, "levels/room.navmesh2d");
    EXPECT_EQ(relay->backend->decodes, 1);
    EXPECT_EQ(read.encode(), bytes);
}

TEST_F(Backends2DTest, AMeshOutlivesTheBackendThatBuiltIt) {
    start("relay");
    ASSERT_NE(relay, nullptr);
    const NavMesh2D mesh = NavMesh2D::build(*navigation().getBackends().getSelected(), splitRoom(), settings());
    relay->leave();
    EXPECT_FALSE(navigation().getBackends().contains("relay"));

    EXPECT_GT(walk(mesh).size(), 2U);
    try {
        static_cast<void>(navigation().getBackends().getSelected());
        FAIL() << "A build took another backend in place of the one that the app picked.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The 2D navigation backend \"relay\" that new navigation meshes take is not registered. The registered backends are \"delaunay\".");
    }
}

TEST_F(Backends2DTest, FindsOnlyTheBackendsThatAreRegistered) {
    start("relay");
    const Backends2DClient backends = fixture->engine().getClient<Backends2DClient>();
    EXPECT_EQ(backends.find("delaunay").getName(), "delaunay");
    EXPECT_EQ(backends.find("relay").getName(), "relay");
    try {
        static_cast<void>(backends.find("grid"));
        FAIL() << "An unknown backend was found.";
    } catch (const core::ContractError& refusal) {
        EXPECT_EQ(refusal.getResult(), HAYLEN_RESULT_NOT_FOUND);
    }

    RelayBackend twin(backends.find("delaunay"));
    const core::LifetimesClient lifetimes = fixture->engine().getClient<core::LifetimesClient>();
    try {
        backends.add(twin.getClient(), lifetimes.create({.parent = 0, .next = nullptr}));
        FAIL() << "A second backend of one name was added.";
    } catch (const core::ContractError& refusal) {
        EXPECT_EQ(refusal.getResult(), HAYLEN_RESULT_INVALID);
    }
}

// The built-in backend checks what a plugin hands it as it checks what a script hands it.
TEST_F(Backends2DTest, TheBuiltInBackendRefusesWhatAPluginGetsWrong) {
    start("relay");
    const Backend2DClient delaunay = fixture->engine().getClient<Backends2DClient>().find("delaunay");
    const std::vector<HaylenString> areas{core::ContractValues::toC(std::string_view("ground"))};
    const std::vector<float> points{-50.0F, -50.0F, 50.0F, -50.0F, 50.0F, 50.0F, -50.0F, 50.0F};
    const std::vector<std::uint32_t> wrongPolygons{5};
    const std::vector<std::uint32_t> polygons{4};
    const std::vector<std::uint32_t> polygonAreas{1};
    const BakeSettings2D baking = ContractTypes2D::toContract(settings());
    try {
        static_cast<void>(delaunay.bake({.areas = areas, .points = points, .polygons = wrongPolygons, .polygonAreas = polygonAreas}, baking));
        FAIL() << "A polygon that names more points than the geometry holds was built.";
    } catch (const core::ContractError& refusal) {
        EXPECT_EQ(refusal.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_STREQ(refusal.what(), "Polygon 1 of the geometry of a navigation mesh names 5 points, but only 4 points follow the polygons before it.");
    }

    const NavMesh2DClient mesh = delaunay.bake({.areas = areas, .points = points, .polygons = polygons, .polygonAreas = polygonAreas}, baking);
    EXPECT_GT(mesh.getCounts().polygons, 0U);
    const Crowd2DClient crowd = mesh.createCrowd({.maxAgents = 2, .maxAgentRadius = 16.0F, .pathBudget = 100});
    try {
        static_cast<void>(crowd.getAgent(7));
        FAIL() << "A crowd answered for an agent that it does not hold.";
    } catch (const core::ContractError& refusal) {
        EXPECT_EQ(refusal.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_STREQ(refusal.what(), "The crowd has no agent 7.");
    }
    crowd.release();
    mesh.release();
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
