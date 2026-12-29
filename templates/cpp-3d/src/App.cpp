#include <cstdint>
#include <memory>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/CameraControl3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/OrbitControl3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/3d/lighting/Environment3D.hpp"
#include "haylen/3d/lighting/Light3D.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/Device.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat3.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontLibrary.hpp"

namespace app {

// The starter 3D app in C++: a block that turns on a round stand under a sky, with the name of the app over it. A drag, a stick or two fingers turn the camera, and the wheel or a pinch brings it closer.
class App final : public haylen::core::Application {
  public:
    void start(haylen::core::Engine& engine) override {
        engine.getService<haylen::core::SceneManager>().push(std::make_shared<HomeScene>());
    }

  private:
    class HomeScene final : public haylen::core::Scene {
      public:
        void enter(haylen::core::Engine& engine, const haylen::core::Variant&) override {
            view = engine.getService<haylen::graphics3d::Graphics3DPlugin>().getRenderWorld(*getWorld());
            view->setEnvironment(haylen::lighting3d::Environment3D::create({.sky = haylen::lighting3d::Environment3D::Sky::Atmosphere, .intensity = 0.6F}));

            haylen::lighting3d::Light3D sun;
            sun.type = haylen::lighting3d::Light3D::Type::Directional;
            sun.color = haylen::math::Color::fromHex(0xFFF1DCFFU);
            sun.intensity = 5.0F;
            sun.direction = haylen::math::Vec3{-0.5F, -0.8F, -0.6F}.getNormalized();
            sun.castsShadows = true;
            view->addLight(sun);

            // One unit is one meter, y points up, and a mesh lies around its middle.
            using haylen::graphics3d::Primitives3D;
            haylen::graphics::Device& device = engine.getGraphics();
            add(device, Primitives3D::cylinder({.topRadius = 40.0F, .bottomRadius = 40.0F, .height = 0.2F, .radialSegments = 96}), 0x7FA65AFFU, 0.95F, -0.5F);
            add(device, Primitives3D::cylinder({.topRadius = 1.7F, .bottomRadius = 1.9F, .height = 0.4F, .radialSegments = 64}), 0xD9C3A0FFU, 0.8F, -0.2F);
            block = add(device, Primitives3D::roundedBox({.size = {1.3F, 1.3F, 1.3F}, .radius = 0.14F, .segments = 6}), 0xF2703DFFU, 0.35F, kBlockHeight);

            camera.position = {0.0F, 2.4F, 6.0F};
            camera.clear = haylen::graphics3d::Camera3D::Clear::Environment;
            camera.lookAt(kTarget);
            orbit.attach(camera);
        }

        void update(haylen::core::Engine& engine, float deltaTime) override {
            angle += deltaTime * 0.6F;
            view->setTransform(block, haylen::math::Mat4::compose({0.0F, kBlockHeight, 0.0F}, haylen::math::Quat::fromAxisAngle(haylen::math::Vec3::up(), angle), {1.0F, 1.0F, 1.0F}));
            orbit.update(camera, haylen::graphics3d::CameraControl3D::readInput(engine.getService<haylen::input::Input>(), {}, deltaTime), deltaTime);
        }

        void render(haylen::core::Engine& engine) override {
            engine.getService<haylen::graphics3d::Renderer3D>().render(view, camera);
        }

        // The canvases of 2D draw over the view, such as the score and the menus of a game.
        void ui(haylen::core::Engine& engine) override {
            haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
            const haylen::math::Rect2D safe = engine.getService<haylen::graphics::Viewport>().getSafeRect();
            renderer.beginScreen({.order = 1});
            renderer.drawText(*engine.getService<haylen::text::FontLibrary>().getDefaultFont(), engine.getConfig().name, {safe.getCenter().x, safe.getTop() + 48.0F}, {.size = 72.0F, .anchor = {0.5F, 0.0F}});
        }

      private:
        static constexpr float kBlockHeight = 0.65F;
        static constexpr haylen::math::Vec3 kTarget{0.0F, 0.6F, 0.0F};

        haylen::graphics3d::MeshInstance3D add(haylen::graphics::Device& device, const haylen::graphics3d::MeshData3D& data, std::uint32_t color, float roughness, float height) {
            const haylen::graphics3d::Material3D material = haylen::graphics3d::Material3D::create({.baseColor = haylen::math::Color::fromHex(color), .roughness = roughness});
            return view->add({.mesh = haylen::graphics3d::Mesh3D::create(device, data), .materials = {material}, .transform = haylen::math::Mat4::fromLinear(haylen::math::Mat3::identity(), {0.0F, height, 0.0F})});
        }

        std::shared_ptr<haylen::graphics3d::RenderWorld3D> view;
        haylen::graphics3d::MeshInstance3D block;
        haylen::graphics3d::Camera3D camera;
        haylen::graphics3d::OrbitControl3D orbit{{.target = kTarget, .minDistance = 3.0F, .maxDistance = 14.0F, .maxPitch = -0.05F}};
        float angle = 0.6F;
    };
};

} // namespace app

std::unique_ptr<haylen::core::Application> haylen::core::Application::create() {
    return std::make_unique<app::App>();
}

void haylen::core::Application::configureProcess(haylen::core::PluginSet&) {}
