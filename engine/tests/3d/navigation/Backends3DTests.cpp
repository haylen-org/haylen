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

#include "3d/navigation/ContractTypes3D.hpp"
#include "haylen/3d/navigation/Backend3DClient.hpp"
#include "haylen/3d/navigation/Backend3DProvider.hpp"
#include "haylen/3d/navigation/Backends3DClient.hpp"
#include "haylen/3d/navigation/BakeSettings3D.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/Crowd3DClient.hpp"
#include "haylen/3d/navigation/NavGeometry3D.hpp"
#include "haylen/3d/navigation/NavLink3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/NavMesh3DClient.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/3d/navigation/NavigationCapabilities3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/math/Quat.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::navigation3d {

// A plugin adds a backend of 3D navigation of its own through the registry of the contract, which the app picks in `haylen.json`: every bake, every `.navmesh3d` file and every crowd of the app goes through it, and it answers as the built-in backend does.
class Backends3DTest : public ::testing::Test {
  protected:
    // A backend of a plugin that hands every bake and every file to the built-in backend through the tables of the contract and counts them, so every call of a mesh and a crowd crosses the contract to the plugin and back to the engine.
    class RelayBackend final : public Backend3DProvider {
      public:
        explicit RelayBackend(Backend3DClient inner) noexcept : Backend3DProvider(this), recast(inner) {}

        [[nodiscard]] std::string_view getName() noexcept override {
            return "relay";
        }

        [[nodiscard]] NavigationCapabilities3D getCapabilities() noexcept override {
            return recast.getCapabilities();
        }

        [[nodiscard]] NavMesh3DClient bake(const NavGeometry3D& geometry, const BakeSettings3D& settings) override {
            ++bakes;
            return recast.bake(geometry, settings);
        }

        [[nodiscard]] NavMesh3DClient decode(std::span<const std::byte> bytes, std::string_view file) override {
            ++decodes;
            return recast.decode(bytes, file);
        }

        int bakes = 0;
        int decodes = 0;

      private:
        Backend3DClient recast;
    };

    // The plugin of the backend, which adds it through the registry of the contract under an owner that ends when the plugin stops or when the test ends it.
    class RelayPlugin final : public core::Plugin {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.relay");
            definition.setName("Relay");
            definition.require(Backends3DClient::kName, backendsObject);
            definition.require(core::LifetimesClient::kName, lifetimesObject);
        }

        void start(core::Engine&) override {
            const Backends3DClient backends(backendsObject);
            owner = core::LifetimesClient(lifetimesObject).create({.parent = 0, .next = nullptr});
            backend = std::make_unique<RelayBackend>(backends.find("recast"));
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

    // The way from one half of the room to the place across the wall, which bends at the door.
    [[nodiscard]] static std::vector<math::Vec3> walk(const NavMesh3D& mesh) {
        return mesh.findPath({-10.0F, 0.0F, -10.0F}, {10.0F, 0.0F, -10.0F}).points;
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
    NavMesh3D relayed = NavMesh3D::build(*navigation().getBackends().getSelected(), room, settings());
    NavMesh3D direct = NavMesh3D::build(*navigation().getBackends().get("recast"), room, settings());
    EXPECT_EQ(relay->backend->bakes, 1);
    EXPECT_EQ(relayed.encode(), direct.encode());
    EXPECT_EQ(relayed.getSettings(), direct.getSettings());
    EXPECT_EQ(relayed.getAreas(), direct.getAreas());
    EXPECT_EQ(relayed.getPolygonCount(), direct.getPolygonCount());
    EXPECT_EQ(relayed.getTriangles().corners, direct.getTriangles().corners);
    EXPECT_EQ(walk(relayed), walk(direct));
    EXPECT_GT(walk(direct).size(), 2U);

    const NavLink3D jump{.start = {-10.0F, 0.0F, 10.0F}, .end = {10.0F, 0.0F, 10.0F}, .radius = 0.5F, .bidirectional = false, .kind = NavLink3D::Kind::Jump, .area = "ground"};
    const std::uint32_t link = relayed.addLink(jump);
    EXPECT_EQ(relayed.getLink(link), jump);
    EXPECT_EQ(relayed.getLinkCount(), 1U);

    Crowd3D crowd(relayed, {.maxAgents = 4});
    const Crowd3D::AgentId agent = crowd.addAgent({.position = {-10.0F, 0.0F, -10.0F}});
    EXPECT_EQ(crowd.getAgents(), (std::vector<Crowd3D::AgentId>{agent}));
    EXPECT_TRUE(crowd.setTarget(agent, {10.0F, 0.0F, 10.0F}));
    EXPECT_TRUE(crowd.getTarget(agent).has_value());
    for (int step = 0; step < 60; ++step) {
        crowd.step(1.0F / 30.0F);
    }
    EXPECT_GT(crowd.getPosition(agent).x, -10.0F);
    EXPECT_EQ(crowd.getState(agent), Crowd3D::AgentState::Walking);
}

TEST_F(Backends3DTest, TheBackendOfAPluginBakesOnTheTaskPoolAndReadsTheNavMeshFilesOfTheApp) {
    start("relay");
    ASSERT_NE(relay, nullptr);
    const auto room = std::make_shared<const SourceGeometry3D>(splitRoom());
    std::optional<core::Result<NavMesh3D>> result;
    NavMesh3D::buildAsync(fixture->engine().getJobs(), *navigation().getBackends().getSelected(), room, settings(), [&result](core::Result<NavMesh3D> value) { result = std::move(value); });
    ASSERT_TRUE(fixture->frameUntil([&result] { return result.has_value(); }));
    ASSERT_TRUE(result->isOk()) << result->getFailure().message;
    EXPECT_EQ(relay->backend->bakes, 1);

    const std::vector<std::uint8_t> bytes = result->getValue().encode();
    const NavMesh3D read = NavMesh3D::decode(*navigation().getBackends().getSelected(), bytes, "levels/room.navmesh3d");
    EXPECT_EQ(relay->backend->decodes, 1);
    EXPECT_EQ(read.encode(), bytes);
}

TEST_F(Backends3DTest, AMeshOutlivesTheBackendThatBakedIt) {
    start("relay");
    ASSERT_NE(relay, nullptr);
    const NavMesh3D mesh = NavMesh3D::build(*navigation().getBackends().getSelected(), splitRoom(), settings());
    relay->leave();
    EXPECT_FALSE(navigation().getBackends().contains("relay"));

    EXPECT_GT(walk(mesh).size(), 2U);
    try {
        static_cast<void>(navigation().getBackends().getSelected());
        FAIL() << "A bake took another backend in place of the one that the app picked.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The 3D navigation backend \"relay\" that new navigation meshes take is not registered. The registered backends are \"recast\".");
    }
}

TEST_F(Backends3DTest, FindsOnlyTheBackendsThatAreRegistered) {
    start("relay");
    const Backends3DClient backends = fixture->engine().getClient<Backends3DClient>();
    EXPECT_EQ(backends.find("recast").getName(), "recast");
    EXPECT_EQ(backends.find("relay").getName(), "relay");
    try {
        static_cast<void>(backends.find("town"));
        FAIL() << "An unknown backend was found.";
    } catch (const core::ContractError& refusal) {
        EXPECT_EQ(refusal.getResult(), HAYLEN_RESULT_NOT_FOUND);
    }

    RelayBackend twin(backends.find("recast"));
    const core::LifetimesClient lifetimes = fixture->engine().getClient<core::LifetimesClient>();
    try {
        backends.add(twin.getClient(), lifetimes.create({.parent = 0, .next = nullptr}));
        FAIL() << "A second backend of one name was added.";
    } catch (const core::ContractError& refusal) {
        EXPECT_EQ(refusal.getResult(), HAYLEN_RESULT_INVALID);
    }
}

// The built-in backend checks what a plugin hands it as it checks what a script hands it.
TEST_F(Backends3DTest, TheBuiltInBackendRefusesWhatAPluginGetsWrong) {
    start("relay");
    const Backend3DClient recast = fixture->engine().getClient<Backends3DClient>().find("recast");
    const std::vector<HaylenString> areas{core::ContractValues::toC(std::string_view("ground"))};
    const std::vector<float> vertices{-5.0F, 0.0F, -5.0F, -5.0F, 0.0F, 5.0F, 5.0F, 0.0F, 5.0F, 5.0F, 0.0F, -5.0F};
    const std::vector<std::uint32_t> wrongTriangles{0, 1, 7};
    const std::vector<std::uint32_t> triangles{0, 1, 2, 0, 2, 3};
    const std::vector<std::uint32_t> triangleAreas{1, 1};
    const BakeSettings3D baking = ContractTypes3D::toContract(settings());
    try {
        static_cast<void>(recast.bake({.areas = areas, .vertices = vertices, .triangles = wrongTriangles, .triangleAreas = std::span(triangleAreas).first(1)}, baking));
        FAIL() << "A triangle that names a missing vertex was baked.";
    } catch (const core::ContractError& refusal) {
        EXPECT_EQ(refusal.getResult(), HAYLEN_RESULT_INVALID);
        EXPECT_STREQ(refusal.what(), "Triangle 1 of the geometry of a navigation mesh names vertex 8, but the vertex count of the geometry is 4.");
    }

    const NavMesh3DClient mesh = recast.bake({.areas = areas, .vertices = vertices, .triangles = triangles, .triangleAreas = triangleAreas}, baking);
    EXPECT_GT(mesh.getCounts().polygons, 0U);
    const Crowd3DClient crowd = mesh.createCrowd({.maxAgents = 2, .maxAgentRadius = 0.6F, .pathBudget = 100});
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
