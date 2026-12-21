#pragma once

#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/ui/Ui.hpp"
#include "ui/AccessibilityProvidersService.hpp"
#include "ui/ComponentKindsService.hpp"
#include "ui/GuisService.hpp"
#include "ui/LayersService.hpp"
#include "ui/NavigationService.hpp"
#include "ui/TextInputSessionsService.hpp"
#include "ui/ThemesService.hpp"

namespace haylen::ui {

// The built-in plugin `haylen.ui`, which owns the UI of an engine and runs it in the stages of the frame. C++ reaches the UI as the source-only service `ui::Ui`, and plugins of every language reach the GUIs, the themes, the navigation, the kinds of nodes, the layers, the accessibility providers and the fields they draw themselves through `haylen.ui.Guis`, `haylen.ui.Themes`, `haylen.ui.Navigation`, `haylen.ui.ComponentKinds`, `haylen.ui.Layers`, `haylen.ui.AccessibilityProviders` and `haylen.ui.TextInputSessions`.
class UiPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& stage);
    void handleInput(core::Engine& engine, const core::Plugin::StageContext& stage);
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& stage);
    void update(core::Engine& engine, const core::Plugin::StageContext& stage);
    void render(core::Engine& engine, const core::Plugin::StageContext& stage);
    void renderUi(core::Engine& engine, const core::Plugin::StageContext& stage);
    void endFrame(core::Engine& engine, const core::Plugin::StageContext& stage);

  private:
    Ui ui;
    GuisService guisService{ui};
    ThemesService themesService{ui};
    NavigationService navigationService{ui};
    ComponentKindsService componentKindsService{ui};
    LayersService layersService{ui};
    AccessibilityProvidersService accessibilityProvidersService{ui};
    TextInputSessionsService textInputSessionsService{ui};
};

} // namespace haylen::ui
