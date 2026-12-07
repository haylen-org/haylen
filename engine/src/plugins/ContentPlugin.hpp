#pragma once

#include <memory>
#include <string_view>

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"

namespace haylen::content {
class UpdateScreen;
}

namespace haylen::plugins {

// Wires the content manager into the engine: it starts it, which holds the start of the app while its required content downloads, drives its downloads every frame, draws the update screen while the app waits.
class ContentPlugin final : public core::Plugin {
  public:
    ContentPlugin();
    ~ContentPlugin() override;

    static constexpr std::string_view kService = "haylen.content.ContentPlugin";

    void define(core::PluginDefinition& definition) override;

    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;
    void event(core::Engine& engine, const platform::Event& event) override;
    void update(core::Engine& engine, const core::Plugin::StageContext& context);
    void renderOverlay(core::Engine& engine, const core::Plugin::StageContext& context);
    [[nodiscard]] bool isCapturingBack() const override;

    // Whether the update screen shows the progress of the content that the start of the app waits for.
    [[nodiscard]] bool isAnimating() const override;

  private:
    std::unique_ptr<content::UpdateScreen> screen;
};

} // namespace haylen::plugins
