#include <format>
#include <memory>
#include <string>
#include <string_view>

#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/AppConfig.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/platform/Bridge.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontLibrary.hpp"

namespace app {

// The starter C++ app. Its scene shows the logo and the name of the app, calls `app.greet` through the platform bridge and shows the answer of the native code of the platform with the count of the `app.greeted` events that it sends, and how long the app runs, which a plugin of the app counts.
class App final : public haylen::core::Application {
  public:
    void configurePlugins(haylen::core::PluginSet& set) override {
        set.add(std::make_unique<Uptime>());
    }

    void start(haylen::core::Engine& engine) override {
        registerDesktopHandlers(engine);
        engine.getService<haylen::core::SceneManager>().push(std::make_shared<HomeScene>());
    }

  private:
    using Bridge = haylen::platform::Bridge;

    // A plugin of the app, which joins the engine through the same contract as the plugins of the engine. It hooks the update stage of the frame to count how long the app runs, and offers that time to the scene as its service.
    class Uptime final : public haylen::core::Plugin {
      public:
        static constexpr std::string_view kService = "app.uptime.Uptime";

        void define(haylen::core::PluginDefinition& definition) override {
            definition.setId("app.uptime");
            definition.setName("Uptime");
            definition.setVersion("1.0.0");
            definition.provide(*this);
            definition.hook<&Uptime::update>(haylen::core::Stages::kUpdate);
        }

        [[nodiscard]] double getSeconds() const noexcept {
            return seconds;
        }

      private:
        void update(haylen::core::Engine&, const StageContext& context) {
            seconds += context.delta;
        }

        double seconds = 0.0;
    };

    class HomeScene final : public haylen::core::Scene {
      public:
        void enter(haylen::core::Engine& engine, const haylen::core::Variant&) override {
            logo = engine.getAssets().load<haylen::graphics::Texture>("texture", "logo.png");

            // The listener ends with the scene, and the call holds the greeting weakly, so neither runs once the scene is gone.
            Bridge& bridge = engine.getPlatform();
            // clang-format off
            bridge.on("app.greeted", [current = greeting.get()](const Bridge::Payload& event) {
                current->greetings = event.json.value("count", 0);
                current->show();
            }, getLifetime());
            bridge.call("app.greet", {.json = {{"name", "C++"}}}, [target = std::weak_ptr(greeting)](Bridge::Result result) {
                if (const std::shared_ptr<Greeting> current = target.lock()) {
                    current->answer = result.ok ? result.value.json.value("message", std::string()) : std::format("The native code did not answer: {}", result.error.message);
                    current->show();
                }
            });
            // clang-format on
        }

        void ui(haylen::core::Engine& engine) override {
            haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Graphics2DPlugin>().getRenderer();
            haylen::text::Font& font = *engine.getService<haylen::text::FontLibrary>().getDefaultFont();
            const haylen::math::Vec2 center = engine.getService<haylen::graphics::Viewport>().getSafeRect().getCenter();
            renderer.beginScreen();
            renderer.draw({.texture = logo, .position = center + haylen::math::Vec2{0.0F, -180.0F}, .size = {256.0F, 256.0F}});
            renderer.drawText(font, engine.getConfig().name, center + haylen::math::Vec2{0.0F, 20.0F}, {.size = 64.0F, .anchor = {0.5F, 0.0F}});
            renderer.drawText(font, greeting->text, center + haylen::math::Vec2{0.0F, 140.0F}, {.size = 32.0F, .color = kMuted, .anchor = {0.5F, 0.0F}});
            renderer.drawText(font, describeUptime(engine.getService<Uptime>()), center + haylen::math::Vec2{0.0F, 200.0F}, {.size = 32.0F, .color = kMuted, .anchor = {0.5F, 0.0F}});
        }

      private:
        // Writes the text of the time again only when a whole second passed, so the frames between draw the same text without allocating.
        const std::string& describeUptime(const Uptime& uptime) {
            const auto whole = static_cast<long long>(uptime.getSeconds());
            if (whole != shownSeconds) {
                shownSeconds = whole;
                uptimeText = std::format("Running for {} {}.", whole, whole == 1 ? "second" : "seconds");
            }
            return uptimeText;
        }

        struct Greeting {
            std::string answer = "Asking the native code of the platform.";
            int greetings = 0;
            std::string text = answer;

            void show() {
                text = greetings == 0 ? answer : std::format("{} It sent {} {}.", answer, greetings, greetings == 1 ? "event" : "events");
            }
        };

        static constexpr haylen::math::Color kMuted = haylen::math::Color::fromHex(0xA7B0BEFFU);

        haylen::graphics::Texture logo;
        std::shared_ptr<Greeting> greeting = std::make_shared<Greeting>();
        long long shownSeconds = -1;
        std::string uptimeText;
    };

    // Windows and Linux have no handler table in the language of the platform, so the app answers `app.greet` there in C++. A handler of the engine answers before the native code, so the other platforms leave the method to their native handlers.
    static void registerDesktopHandlers(haylen::core::Engine& engine) {
        if (engine.getPlatformName() != "windows" && engine.getPlatformName() != "linux") {
            return;
        }

        Bridge& bridge = engine.getPlatform();
        // clang-format off
        bridge.registerHandler("app.greet", [&bridge, greetings = 0](const Bridge::Payload& params, const Bridge::Reply& reply) mutable {
            greetings += 1;
            reply({.ok = true, .value = {.json = {{"message", std::format("Hello, {}, from C++.", params.json.value("name", std::string()))}}}});
            bridge.emit("app.greeted", haylen::core::Json{{"count", greetings}}.dump());
        });
        // clang-format on
    }
};

} // namespace app

std::unique_ptr<haylen::core::Application> haylen::core::Application::create() {
    return std::make_unique<app::App>();
}

void haylen::core::Application::configureProcess(haylen::core::PluginSet&) {}
