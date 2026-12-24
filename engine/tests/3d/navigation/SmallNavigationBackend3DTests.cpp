#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/3d/navigation/Backend3D.hpp"
#include "haylen/3d/navigation/Backend3DProvider.hpp"
#include "haylen/3d/navigation/Backends3DClient.hpp"
#include "haylen/3d/navigation/BakeSettings3D.hpp"
#include "haylen/3d/navigation/Crowd3D.hpp"
#include "haylen/3d/navigation/NavGeometry3D.hpp"
#include "haylen/3d/navigation/NavMesh3D.hpp"
#include "haylen/3d/navigation/NavMesh3DProvider.hpp"
#include "haylen/3d/navigation/NavMeshSettings3D.hpp"
#include "haylen/3d/navigation/NavObstacle3D.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/3d/navigation/NavigationCapabilities3D.hpp"
#include "haylen/3d/navigation/SourceGeometry3D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/math/Box3D.hpp"
#include "haylen/math/Vec3.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::navigation3d {

// A backend of a plugin that writes only what every backend has, so everything else depends on the capabilities that it names.
class SmallNavigationBackend3DTest : public ::testing::Test {
  protected:
    // An open field, whose paths are straight lines.
    class SmallMesh final : public NavMesh3DProvider {
      public:
        SmallMesh(const BakeSettings3D& baked, int& count) : NavMesh3DProvider(this), settings(baked), releases(count) {}

        [[nodiscard]] NavMesh3DClient::Facts getFacts() noexcept override {
            return {.settings = settings, .bounds = math::Box3D({-10.0F, 0.0F, -10.0F}, {10.0F, 0.0F, 10.0F}), .tiles = 1};
        }
        void readAreas(HaylenSink) noexcept override {}
        [[nodiscard]] NavMesh3DClient::Counts getCounts() noexcept override {
            return {.polygons = 1};
        }
        [[nodiscard]] NavMesh3DClient::Location findNearest(math::Vec3 point, const NavMesh3DClient::Query&) override {
            return {.found = true, .position = point, .polygon = 1, .area = 1};
        }
        [[nodiscard]] NavMesh3DClient::PathFacts findPath(math::Vec3 start, math::Vec3 goal, const NavMesh3DClient::Query&, HaylenSink points) override {
            for (const math::Vec3 position : {start, goal}) {
                const auto point = NavMesh3DClient::PathPoint::toC({.position = position});
                points.write(points.user, &point);
            }

            return {.status = NavMesh3DClient::PathStatus::Complete, .length = (goal - start).getLength()};
        }
        void release() noexcept override {
            ++releases;
            delete this;
        }

      private:
        BakeSettings3D settings;
        int& releases;
    };

    class SmallBackend final : public Backend3DProvider {
      public:
        SmallBackend() : Backend3DProvider(this) {}

        [[nodiscard]] std::string_view getName() noexcept override {
            return "small";
        }
        [[nodiscard]] NavigationCapabilities3D getCapabilities() noexcept override {
            return named;
        }
        [[nodiscard]] NavMesh3DClient bake(const NavGeometry3D&, const BakeSettings3D& settings) override {
            return (new SmallMesh(settings, releases))->getClient();
        }

        NavigationCapabilities3D named;
        int releases = 0;
    };

    class SmallPlugin final : public core::Plugin {
      public:
        void define(core::PluginDefinition& definition) override {
            definition.setId("test.small");
            definition.setName("Small");
            definition.require(Backends3DClient::kName, backendsObject);
        }

        void add(const NavigationCapabilities3D& named) {
            backend.named = named;
            static_cast<void>(Backends3DClient(backendsObject).add(backend.getClient(), getOwner()));
        }

        SmallBackend backend;

      private:
        HaylenObject backendsObject{};
    };

    [[nodiscard]] static SourceGeometry3D field() {
        SourceGeometry3D source;
        const std::vector<math::Vec3> corners{{-10.0F, 0.0F, -10.0F}, {-10.0F, 0.0F, 10.0F}, {10.0F, 0.0F, 10.0F}, {10.0F, 0.0F, -10.0F}};
        const std::vector<std::uint32_t> indices{0, 1, 2, 0, 2, 3};
        source.addMesh(corners, indices);
        return source;
    }

    [[nodiscard]] const Backend3D& getBackend() {
        return *fixture.engine().getService<Navigation3DPlugin>().getBackends().get("small");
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
TEST_F(SmallNavigationBackend3DTest, RefusesABackendWhoseFunctionsDoNotMatchItsCapabilities) {
    EXPECT_EQ(failureOf(HAYLEN_RESULT_INVALID, [this] { small->add({.files = true}); }), "The 3D navigation backend \"small\" names the capability \"files\", and its table lacks the function \"decode\". Write the function, or leave the capability unnamed.");

    small->add({.links = true});
    EXPECT_EQ(failureOf(HAYLEN_RESULT_FAILED, [this] { static_cast<void>(NavMesh3D::build(getBackend(), field(), {})); }), "The 3D navigation backend \"small\" names the capability \"links\", and its mesh lacks the function \"addLink\". Write the function, or leave the capability unnamed.");
    EXPECT_EQ(small->backend.releases, 1);

    std::optional<core::Result<NavMesh3D>> result;
    NavMesh3D::buildAsync(fixture.engine().getJobs(), getBackend(), std::make_shared<const SourceGeometry3D>(field()), {}, [&result](core::Result<NavMesh3D> value) { result = std::move(value); });
    ASSERT_TRUE(fixture.frameUntil([this, &result] { return result.has_value() && small->backend.releases == 2; }));
    EXPECT_FALSE(result->isOk());
}

// What the geometry and the settings ask of the backend fails before the bake, and a mesh that nothing changes is up to date at once.
TEST_F(SmallNavigationBackend3DTest, AnswersUnsupportedForWhatItsCapabilitiesLeaveOut) {
    small->add({});
    SourceGeometry3D linked = field();
    linked.addLink({.start = {-5.0F, 0.0F, 0.0F}, .end = {5.0F, 0.0F, 0.0F}, .radius = 1.0F});
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { static_cast<void>(NavMesh3D::build(getBackend(), linked, {})); }), "The 3D navigation backend \"small\" crosses no links.");

    NavMeshSettings3D carved;
    carved.obstacles = true;
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { static_cast<void>(NavMesh3D::build(getBackend(), field(), carved)); }), "The 3D navigation backend \"small\" carves no obstacles into its meshes.");

    NavMesh3D mesh = NavMesh3D::build(getBackend(), field(), {});
    EXPECT_FLOAT_EQ(mesh.findPath({-5.0F, 0.0F, 0.0F}, {5.0F, 0.0F, 0.0F}).length, 10.0F);
    EXPECT_FALSE(mesh.getCapabilities().walls);
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { static_cast<void>(mesh.raycast({-5.0F, 0.0F, 0.0F}, {5.0F, 0.0F, 0.0F})); }), "The backend of the navigation mesh finds no walls.");
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { static_cast<void>(mesh.addObstacle(NavObstacle3D::cylinder({}, 1.0F, 2.0F))); }), "The backend of the navigation mesh carves no obstacles into its meshes.");
    EXPECT_EQ(failureOf(HAYLEN_RESULT_UNSUPPORTED, [&] { const Crowd3D crowd(mesh, {}); }), "The backend of the navigation mesh moves no crowds.");
    EXPECT_FALSE(mesh.removeObstacle(1));

    bool settled = false;
    mesh.whenUpToDate([&settled](const core::Result<void>& result) { settled = result.isOk(); });
    EXPECT_TRUE(settled);
    EXPECT_TRUE(mesh.isUpToDate());
}

} // namespace haylen::navigation3d
