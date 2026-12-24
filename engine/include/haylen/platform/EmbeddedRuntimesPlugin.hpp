#pragma once

#include <cstdint>
#include <memory>
#include <string_view>
#include <vector>

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/platform/EmbeddedRuntime.hpp"

namespace haylen::platform {

class EmbeddedAppsService;

// The apps that an app runs inside it, as `EmbeddedRuntime` describes. The plugin runs a frame of each embedded app that runs at the start of every frame of the app, in the stage `haylen.stage.preUpdate`, so the app draws the texture of each one in the same frame, ends those frames in the stage `haylen.stage.endFrame`, once the frame of the app that rendered them was submitted, asks for the frames that they need while one runs, sends them to the background with the app, takes the input of the player from the embedded app that has it while the window of the app loses the focus destroys every one it made as it stops, and provides `haylen.platform.EmbeddedApps`, through which plugins of any language run apps.
class EmbeddedRuntimesPlugin final : public core::Plugin {
  public:
    static constexpr std::string_view kService = "haylen.platform.EmbeddedRuntimes";

    EmbeddedRuntimesPlugin();
    ~EmbeddedRuntimesPlugin() override;

    EmbeddedRuntimesPlugin(const EmbeddedRuntimesPlugin&) = delete;
    EmbeddedRuntimesPlugin& operator=(const EmbeddedRuntimesPlugin&) = delete;

    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    // Makes an embedded app, which starts with `EmbeddedRuntime::start` and lives while its caller keeps it. Its scripts reach native code only when the options ask for it and those of the app do. Throws as the constructor of `EmbeddedRuntime` does, and `std::logic_error` before the plugin started.
    [[nodiscard]] std::shared_ptr<EmbeddedRuntime> create(EmbeddedRuntime::Options options);

    // Returns the embedded app of a number of `EmbeddedRuntime::getId`, or null once its caller let it go or for a number that names none.
    [[nodiscard]] std::shared_ptr<EmbeddedRuntime> find(std::uint64_t id) const;

    // The embedded apps that were not destroyed, in the order they were made.
    [[nodiscard]] std::vector<std::shared_ptr<EmbeddedRuntime>> getRuntimes() const;

  private:
    void run(core::Engine& engine, const core::Plugin::StageContext& context);
    void complete(core::Engine& engine, const core::Plugin::StageContext& context);
    void setBackground(bool value);
    void followWindowFocus(bool value);

    core::Engine* owner = nullptr;
    std::unique_ptr<EmbeddedAppsService> apps;
    HaylenObject inputObject{};
    std::vector<std::weak_ptr<EmbeddedRuntime>> runtimes;
    std::vector<std::shared_ptr<EmbeddedRuntime>> running;
    core::ScopedConnection background;
    core::ScopedConnection active;
    core::ScopedConnection focusGained;
    core::ScopedConnection focusLost;
    bool inBackground = false;
    std::uint64_t lastId = 0;
};

} // namespace haylen::platform
