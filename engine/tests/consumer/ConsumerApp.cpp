#include <algorithm>
#include <memory>
#include <span>
#include <string>
#include <string_view>

#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/AppPlugins.hpp"
#include "haylen/core/Application.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/platform/native/AppNativeLibraries.hpp"
#include "haylen/text/Font.hpp"
#include "haylen/text/FontLibrary.hpp"

namespace consumer {

// An app of a project that adds the engine like another repository does, whose scene writes one line in the safe area. Launched with the argument `--quit`, as the run on the headless platform is, it quits once it drew that line.
class ConsumerApp final : public haylen::core::Application {
  public:
    static constexpr std::string_view kQuitArgument = "--quit";

    void start(haylen::core::Engine& engine) override {
        const std::span<const std::string> arguments = engine.getLaunchArguments();
        const bool quits = std::ranges::find(arguments, kQuitArgument) != arguments.end();
        engine.getService<haylen::core::SceneManager>().push(std::make_shared<GreetingScene>(quits));
    }

  private:
    class GreetingScene final : public haylen::core::Scene {
      public:
        explicit GreetingScene(bool value) : quits(value) {}

        void ui(haylen::core::Engine& engine) override {
            haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginScreen();
            renderer.drawText(*engine.getService<haylen::text::FontLibrary>().getDefaultFont(), "Haylen from another project", engine.getService<haylen::graphics::Viewport>().getSafeRect().getMin(), {.size = 48.0F});
            if (quits) {
                engine.quit();
            }
        }

      private:
        bool quits = false;
    };
};

} // namespace consumer

std::unique_ptr<haylen::core::Application> haylen::core::Application::create() {
    return std::make_unique<consumer::ConsumerApp>();
}

void haylen::core::Application::configureProcess(haylen::core::PluginSet&) {}

// The consumer app links no plugin of an app.
std::span<const haylen::core::AppPlugins::Entry> haylen::core::AppPlugins::getEntries() {
    return {};
}

// The consumer app draws in 2D alone, so it links no optional plugin of the engine.
std::span<const haylen::core::AppPlugins::BuiltIn> haylen::core::AppPlugins::getBuiltIns() {
    return {};
}

// The consumer app links no native library.
void haylen::platform::AppNativeLibraries::add(haylen::platform::NativeLibraries&) {}
