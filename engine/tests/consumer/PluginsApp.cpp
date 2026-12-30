#include <array>
#include <cmath>
#include <format>
#include <memory>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/2d/navigation/NavMesh2D.hpp"
#include "haylen/2d/navigation/Navigation2DPlugin.hpp"
#include "haylen/2d/navigation/SourceGeometry2D.hpp"
#include "haylen/2d/navigation/delaunay/Delaunay2DPlugin.hpp"
#include "haylen/2d/physics/Body2D.hpp"
#include "haylen/2d/physics/CollisionShape2D.hpp"
#include "haylen/2d/physics/Physics2DPlugin.hpp"
#include "haylen/2d/physics/PhysicsWorld2D.hpp"
#include "haylen/2d/physics/box2d/Box2DPlugin.hpp"
#include "haylen/core/AppPlugins.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/native/AppNativeLibraries.hpp"

namespace consumer {

// An app that runs two built-in plugins which its own project compiled against the installed SDK, and a plugin of a library that `--plugins` lists, whose compiler or options are others than those of the SDK. Its scene walks around a wall, walks over the field of the library and lets a ball fall on a floor, and it quits once the ball rests there, while anything else ends the server with an error.
class PluginsApp final : public haylen::core::Application {
  public:
    void start(haylen::core::Engine& engine) override {
        engine.getService<haylen::core::SceneManager>().push(std::make_shared<PluginsScene>());
    }

  private:
    class PluginsScene final : public haylen::core::Scene {
      public:
        void enter(haylen::core::Engine& engine, const haylen::core::Variant&) override {
            findPathAroundTheWall(engine);
            walkOverTheField(engine);
            dropTheBall(engine);
        }

        void fixedUpdate(haylen::core::Engine&, float stepSeconds) override {
            world->step(stepSeconds);
        }

        void update(haylen::core::Engine& engine, float deltaSeconds) override {
            elapsed += deltaSeconds;
            if (elapsed > kFallSeconds) {
                throw std::runtime_error(std::format("The ball of the consumer app did not come to rest within {} seconds.", kFallSeconds));
            }

            if (ball.isAwake()) {
                return;
            }

            const float height = ball.getPosition().y;
            if (std::fabs(height - kRestHeight) > kTolerance) {
                throw std::runtime_error(std::format("The ball of the consumer app rests at {}, not on the floor at {}.", height, kRestHeight));
            }

            engine.quit();
        }

      private:
        static constexpr float kFallSeconds = 20.0F;
        static constexpr float kRadius = 16.0F;
        static constexpr haylen::math::Vec2 kFloor{0.0F, 400.0F};
        static constexpr haylen::math::Vec2 kFloorSize{800.0F, 40.0F};
        static constexpr float kRestHeight = kFloor.y - kFloorSize.y * 0.5F - kRadius;
        static constexpr float kTolerance = 2.0F;

        // The wall stands between both ends of the path, so a straight line never joins them.
        static void findPathAroundTheWall(haylen::core::Engine& engine) {
            haylen::navigation2d::SourceGeometry2D geometry;
            geometry.addBox({0.0F, 0.0F}, {200.0F, 200.0F});
            geometry.addBox({0.0F, 0.0F}, {50.0F, 150.0F}, {.area = haylen::navigation2d::SourceGeometry2D::kNone});

            const auto backend = engine.getService<haylen::navigation2d::Navigation2DPlugin>().getBackends().getSelected();
            const auto mesh = haylen::navigation2d::NavMesh2D::build(*backend, geometry, {});
            const haylen::math::Vec2 start{-150.0F, 0.0F};
            const haylen::math::Vec2 goal{150.0F, 0.0F};
            const haylen::navigation2d::NavMesh2D::Path path = mesh.findPath(start, goal);
            if (path.status != haylen::navigation2d::NavMesh2D::Path::Status::Complete || path.length <= goal.x - start.x) {
                throw std::runtime_error("The path of the consumer app does not lead around the wall.");
            }
        }

        // The library frees each mesh that the engine gives back, and counts the ones that live as the polygons of a mesh, so a second mesh of one polygon shows that the first one came back.
        static void walkOverTheField(haylen::core::Engine& engine) {
            const auto backend = engine.getService<haylen::navigation2d::Navigation2DPlugin>().getBackends().get("consumer-field");
            haylen::navigation2d::SourceGeometry2D geometry;
            geometry.addBox({0.0F, 0.0F}, {200.0F, 200.0F});
            for (int round = 0; round < 2; ++round) {
                const auto mesh = haylen::navigation2d::NavMesh2D::build(*backend, geometry, {});
                if (mesh.getPolygonCount() != 1) {
                    throw std::runtime_error("The consumer library never got the mesh back that the engine let go.");
                }

                walkOver(mesh);
            }
        }

        // The library writes the points of the path and throws for a goal outside its field, each with the runtime of its own.
        static void walkOver(const haylen::navigation2d::NavMesh2D& mesh) {
            const haylen::math::Vec2 start{-150.0F, 0.0F};
            const haylen::math::Vec2 goal{150.0F, 0.0F};
            const haylen::navigation2d::NavMesh2D::Path path = mesh.findPath(start, goal);
            if (path.status != haylen::navigation2d::NavMesh2D::Path::Status::Complete || path.points.size() != 2 || path.length != goal.x - start.x) {
                throw std::runtime_error("The path of the consumer library does not cross its field in a straight line.");
            }

            std::string failure;
            try {
                static_cast<void>(mesh.findPath(start, {900.0F, 0.0F}));
            } catch (const haylen::core::ContractError& error) {
                failure = error.what();
            }

            if (failure != "The path leaves the field of the consumer library.") {
                throw std::runtime_error(std::format("The consumer library failed with \"{}\", not with its own sentence.", failure));
            }
        }

        void dropTheBall(haylen::core::Engine& engine) {
            using haylen::physics2d::Body2D;
            using haylen::physics2d::CollisionShape2D;
            world = engine.getService<haylen::physics2d::Physics2DPlugin>().getWorld(*getWorld());
            static_cast<void>(world->addBody({.type = Body2D::Type::Static, .shape = CollisionShape2D::make(CollisionShape2D::Box{kFloorSize}), .position = kFloor}));
            ball = world->addBody({.shape = CollisionShape2D::make(CollisionShape2D::Circle{kRadius})});
        }

        std::shared_ptr<haylen::physics2d::PhysicsWorld2D> world;
        haylen::physics2d::Body2D ball;
        float elapsed = 0.0F;
    };
};

} // namespace consumer

std::unique_ptr<haylen::core::Application> haylen::core::Application::create() {
    return std::make_unique<consumer::PluginsApp>();
}

void haylen::core::Application::configureProcess(haylen::core::PluginSet&) {}

// The app links no plugin of an app.
std::span<const haylen::core::AppPlugins::Entry> haylen::core::AppPlugins::getEntries() {
    return {};
}

// The project compiles the 2D physics and the 2D navigation with its backend, and the backend of the physics comes from the SDK, whose headers hold nothing of Box2D.
std::span<const haylen::core::AppPlugins::BuiltIn> haylen::core::AppPlugins::getBuiltIns() {
    static constexpr std::array<BuiltIn, 4> kPlugins{{
        {.id = "haylen.physics2d", .create = &createBuiltIn<haylen::physics2d::Physics2DPlugin>},
        {.id = "haylen.physics2d.box2d", .create = &createBuiltIn<haylen::physics2d::box2d::Box2DPlugin>},
        {.id = "haylen.navigation2d", .create = &createBuiltIn<haylen::navigation2d::Navigation2DPlugin>},
        {.id = "haylen.navigation2d.delaunay", .create = &createBuiltIn<haylen::navigation2d::delaunay::Delaunay2DPlugin>},
    }};
    return kPlugins;
}

// The app links no native library.
void haylen::platform::AppNativeLibraries::add(haylen::platform::NativeLibraries&) {}
