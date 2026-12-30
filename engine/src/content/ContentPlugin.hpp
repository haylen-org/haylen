#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "content/ContractTransport.hpp"
#include "content/DownloadsService.hpp"
#include "content/UpdateScreensService.hpp"
#include "haylen/assets/Source.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::content {
class ContentManager;
class UpdateScreen;
} // namespace haylen::content

namespace haylen::content {

// Wires the content manager into the engine: it starts it with the transport that the provider of `haylen.content.Transport` of the plugin contract gives, which holds the start of the app while its required content downloads, makes it the source of the assets, drives its downloads every frame and shows the update screen while the app waits, its own or the one that a plugin adds to `haylen.content.UpdateScreens`.
class ContentPlugin final : public core::Plugin {
  public:
    ContentPlugin();
    ~ContentPlugin() override;

    static constexpr std::string_view kService = "haylen.content.Content";

    void define(core::PluginDefinition& definition) override;

    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void update(core::Engine& engine, const core::Plugin::StageContext& context);
    void renderOverlay(core::Engine& engine, const core::Plugin::StageContext& context);

    // Asks an app that redraws on change for the next frame in the stage `haylen.stage.platform` while what the plugin shows moves.
    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& context);

  private:
    // Brings the assets whose bytes are not on the device through the content manager.
    class AssetSource final : public assets::Source {
      public:
        explicit AssetSource(ContentManager& contentManager) : manager(contentManager) {}

        [[nodiscard]] bool isLocal(std::string_view path) const override;
        void acquire(std::vector<std::string> paths, Progress progress, Completion done) override;

      private:
        ContentManager& manager;
    };

    // Whether a screen shows the progress of the content that the start of the app waits for.
    [[nodiscard]] bool isMoving() const;

    // Hands the progress to the screen of the platform that still covers the app, unless a plugin brings an update screen of its own, and answers whether it shows there.
    [[nodiscard]] bool showOnStartScreen(const ContentManager& manager) const;

    // The progress that the screen of a plugin receives, from the content manager.
    [[nodiscard]] static UpdateScreenClient::Progress describe(core::Engine& engine, const std::string& status);

    HaylenObject transportObject{};
    HaylenObject lifetimesObject{};
    HaylenObject inputObject{};
    HaylenObject viewportObject{};
    HaylenObject fontsObject{};
    HaylenObject startScreenObject{};
    std::optional<ContractTransport> transport;
    std::unique_ptr<UpdateScreen> screen;

    // Whether the screen of the platform shows the progress, which asks for the frames that move it.
    bool covered = false;
    bool appStarted = false;
    UpdateScreensService screens;
    DownloadsService downloads;
};

} // namespace haylen::content
