#include <memory>
#include <string>

#include "RetroScreen.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/3d/graphics/Camera3D.hpp"
#include "haylen/3d/graphics/Graphics3DPlugin.hpp"
#include "haylen/3d/graphics/Material3D.hpp"
#include "haylen/3d/graphics/Mesh3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/Primitives3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/3d/graphics/Renderer3D.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Quat.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontLibrary.hpp"

namespace retro {

// An app of C++ that draws a 3D scene through the C++ API of the engine and adds a pass of its own to the 3D renderer through a plugin: a knot turns on a pedestal in the sun, and the camera runs the retro screen of the plugin on its view.
class RetroApp final : public haylen::core::Application {
  public:
    void configurePlugins(haylen::core::PluginSet& set) override {
        set.add(std::make_unique<RetroScreen>());
    }

    void start(haylen::core::Engine& engine) override {
        engine.getService<haylen::core::SceneManager>().push(std::make_shared<KnotScene>());
    }

  private:
    class KnotScene final : public haylen::core::Scene {
      public:
        // The knot turns this many radians each second, and the light of the view is scaled by the exposure, which shows a floor in the sun in its base color.
        static constexpr float kTurnSpeed = 0.6F;
        static constexpr float kExposure = 0.35F;

        void enter(haylen::core::Engine& engine, const haylen::core::Variant&) override {
            using haylen::graphics3d::Material3D;
            using haylen::graphics3d::Mesh3D;
            using haylen::graphics3d::Primitives3D;
            using haylen::math::Color;
            using haylen::math::Mat4;
            using haylen::math::Quat;
            haylen::graphics::Device& graphics = engine.getGraphics();

            const Material3D stone = Material3D::create({.baseColor = Color::fromHex(0x8A8F9CFFU), .roughness = 0.85F});
            const Material3D brass = Material3D::create({.baseColor = Color::fromHex(0xE0B25AFFU), .metallic = 1.0F, .roughness = 0.3F});
            const Mesh3D floor = Mesh3D::create(graphics, Primitives3D::plane({.size = {14.0F, 14.0F}}));
            const Mesh3D pedestal = Mesh3D::create(graphics, Primitives3D::cylinder({.topRadius = 0.9F, .bottomRadius = 1.0F, .height = 0.5F}));
            const Mesh3D knotMesh = Mesh3D::create(graphics, Primitives3D::torusKnot({.radius = 0.7F, .tube = 0.22F}));
            world->add({.mesh = floor, .materials = {stone}});
            world->add({.mesh = pedestal, .materials = {stone}, .transform = Mat4::compose({0.0F, 0.25F, 0.0F}, Quat::identity(), {1.0F, 1.0F, 1.0F})});
            knot = world->add({.mesh = knotMesh, .materials = {brass}, .transform = getKnotTransform()});
            addLights();

            const haylen::math::Vec3 target{0.0F, 1.2F, 0.0F};
            camera.position = {0.0F, 2.6F, 5.6F};
            camera.rotation = Quat::lookRotation(target - camera.position);
            camera.exposure = kExposure;
            camera.clearColor = Color::fromHex(0x1B1E2BFFU);
            camera.post.toneMapping = "neutral";
            camera.post.effects = {{std::string(RetroScreen::kEffect)}};
        }

        void update(haylen::core::Engine&, float deltaSeconds) override {
            time += deltaSeconds;
            world->setTransform(knot, getKnotTransform());
        }

        void render(haylen::core::Engine& engine) override {
            engine.getService<haylen::graphics3d::Graphics3DPlugin>().getRenderer().render(world, camera);
        }

        void ui(haylen::core::Engine& engine) override {
            using haylen::math::Color;
            using haylen::math::Vec2;
            haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
            haylen::text::Font& font = *engine.getService<haylen::text::FontLibrary>().getDefaultFont();
            const haylen::math::Rect2D safe = engine.getService<haylen::graphics::Viewport>().getSafeRect();
            renderer.beginScreen();
            renderer.drawText(font, "Haylen 3D from C++", safe.getMin() + Vec2{64.0F, 56.0F}, {.size = 56.0F});
            renderer.drawText(font, "A plugin of the app adds the retro screen as a pass of the 3D renderer.", safe.getMin() + Vec2{64.0F, 132.0F}, {.size = 28.0F, .color = Color::fromHex(0x9AA3B8FFU)});
        }

      private:
        // A sky over a warm ground fills the shade, and a warm sun from the front left casts the shadows.
        void addLights() {
            using haylen::graphics3d::RenderWorld3D;
            using haylen::math::Color;
            world->addLight({.type = RenderWorld3D::LightType::Hemisphere, .color = Color::fromHex(0xCCD4E0FFU), .groundColor = Color::fromHex(0xB8AD9EFFU), .intensity = 3.2F});
            world->addLight({.type = RenderWorld3D::LightType::Directional, .color = Color::fromHex(0xFFF5E6FFU), .intensity = 4.7F, .direction = {0.5F, -0.8F, -0.4F}, .castsShadows = true, .shadowCascades = 2, .shadowDistance = 20.0F});
        }

        [[nodiscard]] haylen::math::Mat4 getKnotTransform() const {
            const haylen::math::Quat turn = haylen::math::Quat::fromAxisAngle(haylen::math::Vec3::up(), time * kTurnSpeed);
            return haylen::math::Mat4::compose({0.0F, 1.5F, 0.0F}, turn, {1.0F, 1.0F, 1.0F});
        }

        std::shared_ptr<haylen::graphics3d::RenderWorld3D> world = std::make_shared<haylen::graphics3d::RenderWorld3D>();
        haylen::graphics3d::MeshInstance3D knot{};
        haylen::graphics3d::Camera3D camera;
        float time = 0.0F;
    };
};

} // namespace retro

std::unique_ptr<haylen::core::Application> haylen::core::Application::create() {
    return std::make_unique<retro::RetroApp>();
}

void haylen::core::Application::configureProcess(haylen::core::PluginSet&) {}
