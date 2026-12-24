#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>

#include "haylen/2d/navigation/Backend2D.hpp"
#include "haylen/2d/navigation/Backend2DProvider.hpp"
#include "haylen/2d/navigation/Backends2DClient.hpp"
#include "haylen/2d/navigation/BakeSettings2D.hpp"
#include "haylen/2d/navigation/Crowd2D.hpp"
#include "haylen/2d/navigation/NavGeometry2D.hpp"
#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/NavMesh2DProvider.hpp"
#include "haylen/2d/navigation/NavMeshSettings2D.hpp"
#include "haylen/2d/navigation/NavObstacle2D.hpp"
#include "haylen/2d/navigation/Navigation2DPlugin.hpp"
#include "haylen/2d/navigation/NavigationCapabilities2D.hpp"
#include "haylen/2d/navigation/SourceGeometry2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::navigation2d {

// A backend of a plugin that writes only what every backend has, so everything else depends on the capabilities that it names.
class SmallNavigationBackend2DTest : public ::testing::Test {
  protected:
    // An open field, whose paths are straight lines.
    class SmallMesh final : public NavMesh2DProvider {
      public:
        SmallMesh(const BakeSettings2D& baked, int& count) : NavMesh2DProvider(this), settings(baked), releases(count) {}

        [[nodiscard]] NavMesh2DClient::Facts getFacts() noexcept override {
            return {.settings = settings, .bounds = math::Rect2D(-10.0F, -10.0F, 20.0F, 20.0F), .tiles = 1};
        }
        void readAreas(HaylenSink) noexcept override {}
        [[nodiscard]] NavMesh2DClient::Counts getCounts() noexcept override {
            return {.polygons = 1};
        }
        [[nodiscard]] NavMesh2DClient::Location findNearest(math::Vec2 point, const NavMesh2DClient::Query&) override {
            return {.found = true, .position = point, .polygon = 1, .area = 1};
        }
        [[nodiscard]] NavMesh2DClient::PathFacts findPath(math::Vec2 start, math::Vec2 goal, const NavMesh2DClient::Query&, HaylenSink points) override {
            for (const math::Vec2 position : {start, goal}) {
                const auto point = NavMesh2DClient::PathPoint::toC({.position = position});
                points.write(points.user, &point);
            }

            return {.status = NavMesh2DClient::PathStatus::Complete, .length = (goal - start).getLength()};
        }
        void release() noexcept override {
            ++releases;
            delete this;
        }

      private:
        BakeSettings2D settings;
        int& releases;
    };

    class SmallBackend final : public Backend2DProvider {
      public:
        SmallBackend() : Backend2DProvider(this) {}

        [[nodiscard]] std::string_view getName() noexcept override {
            return "small";
        }
        [[nodiscard]] NavigationCapabilities2D getCapabilities() noexcept override {
            return named;
        }
        [[nodiscard]] NavMesh2DClient bake(const NavGeometry2D&, const BakeSettings2D& settings) override {
            return (new SmallMesh(settings, releases))->getClient();
        }

        NavigationCapabilities2D named;
        int releases = 0;
    };

    class SmallPlugin final : public core::Plugin {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.small");
            definition.setName("Small");
            definition.require(Backends2DClient::kName, backendsObject);
        }

        void add(const NavigationCapabilities2D& named) {
            backend.named = named;
            static_cast<void>(Backends2DClient(backendsObject).add(backend.getClient(), getOwner()));
        }

        SmallBackend backend;

      private:
        HaylenObject backendsObject{};
    };

    [[nodiscard]] static SourceGeometry2D field() {
        SourceGeometry2D source;
        source.addBox({}, {10.0F, 10.0F});
        return source;
    }

    [[nodiscard]] const Backend2D& getBackend() {
        return *fixture.engine().getService<Navigation2DPlugin>().getBackends().get("small");
    }

    // The sentence of a call that fails with the result, or an empty text for one that does not.
    [[nodiscard]] static std::string failureOf(HaylenResult result, const std::function<void()>& call) {
        try {
            call();
        } catch (const core::ContractError& error) {
            return error.getResult() == result ? error.what() : "";
        }

        return {};
    }

    SmallPlugin* small = nullptr;
    // clang-format off
    test::EngineFixture fixture{{}, std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) {
        auto plugin = std::make_unique<SmallPlugin>();
        small = plugin.get();
        set.add(std::move(plugin));
    })};
    // clang-format on
};

// The backend shows the function that reads files as it is added, and those of a mesh once it bakes one, which goes back to the plugin on the frame thread, also after a bake on a worker.
TEST_F(SmallNavigationBackend2DTest, RefusesABackendWhoseFunctionsDoNotMatchItsCapabilities) {
    EXPECT_EQ(failureOf(HAYLEN_RESULT_INVALID, [this] { small->add({.files = true}); }), "The 2D navigation backend \"small\" names the capability \"files\", and its table lacks the function \"decode\". Write the function, or leave the capability unnamed.");

    small->add({.links = true});
    EXPECT_EQ(failureOf(HAYLEN_RESULT_FAILED, [this] { static_cast<void>(NavMesh2D::build(getBackend(), field(), {})); }), "The 2D navigation backend \"small\" names the capability \"links\", and its mesh lacks the function \"addLink\". Write the function, or leave the capability unnamed.");
    EXPECT_EQ(small->backend.releases, 1);

    std::optional<core::Result<NavMesh2D>> result;
    NavMesh2D::buildAsync(fixture.engine().getJobs(), getBackend(), std::make_shared<const SourceGeometry2D>(field()), {}, [&result](core::Result<NavMesh2D> value) { result = std::move(value); });
    ASSERT_TRUE(fixture.frameUntil([this, &result] { return result.has_value() && small->backend.releases == 2; }));
    EXPECT_FALSE(result->isOk());
}

// What the geometry and the settings ask of the backend fails before the bake, and a mesh that nothing changes is up to date at once.
TEST_F(SmallNavigationBackend2DTest, AnswersUnsupportedForWhatItsCapabilitiesLeaveOut) {
    small->add({});
    SourceGeometry2D linked = field();
    linked.addLink({.start = {-5.0F, 0.0F}, .end = {5.0F, 0.0F}, .radius = 1.0F});
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { static_cast<void>(NavMesh2D::build(getBackend(), linked, {})); }), "The 2D navigation backend \"small\" crosses no links.");

    NavMesh2D mesh = NavMesh2D::build(getBackend(), field(), {});
    EXPECT_FLOAT_EQ(mesh.findPath({-5.0F, 0.0F}, {5.0F, 0.0F}).length, 10.0F);
    EXPECT_FALSE(mesh.getCapabilities().walls);
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { static_cast<void>(mesh.raycast({-5.0F, 0.0F}, {5.0F, 0.0F})); }), "The backend of the navigation mesh finds no walls.");
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { static_cast<void>(mesh.addObstacle(NavObstacle2D::circle({}, 1.0F))); }), "The backend of the navigation mesh carves no obstacles into its meshes.");
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { const Crowd2D crowd(mesh, {}); }), "The backend of the navigation mesh moves no crowds.");
    EXPECT_FALSE(mesh.removeObstacle(1));

    bool settled = false;
    mesh.whenUpToDate([&settled](const core::Result<void>& result) { settled = result.isOk(); });
    EXPECT_TRUE(settled);
    EXPECT_TRUE(mesh.isUpToDate());
}

} // namespace haylen::navigation2d
