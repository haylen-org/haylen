#pragma once

#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Json.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/ui/Ui.hpp"
#include "ui/AccessibilityProvidersService.hpp"
#include "ui/ComponentKindsService.hpp"
#include "ui/FilePreviewsService.hpp"
#include "ui/GuisService.hpp"
#include "ui/LanguageProvidersService.hpp"
#include "ui/LayersService.hpp"
#include "ui/MessageStylesService.hpp"
#include "ui/NavigationEffectsService.hpp"
#include "ui/NavigationService.hpp"
#include "ui/PresentationStylesService.hpp"
#include "ui/PropertyEditorsService.hpp"
#include "ui/RoutersService.hpp"
#include "ui/SurfacesService.hpp"
#include "ui/TextInputSessionsService.hpp"
#include "ui/ThemesService.hpp"

namespace haylen::ui {

// The built-in plugin `haylen.ui`, which owns the UI of an engine and runs it in the stages of the frame. C++ reaches the UI as the source-only service `ui::Ui`, and plugins of every language reach the GUIs, the themes, the navigation, the kinds of nodes, the layers, the accessibility providers, the language providers of code editors and the fields they draw themselves through `haylen.ui.Guis`, `haylen.ui.Themes`, `haylen.ui.Navigation`, `haylen.ui.ComponentKinds`, `haylen.ui.Layers`, `haylen.ui.AccessibilityProviders`, `haylen.ui.LanguageProviders` and `haylen.ui.TextInputSessions`. The `nativeView` nodes show their views through `haylen.platform.NativeViews` where the platform provides it.
class UiPlugin final : public core::Plugin {
  public:
    void define(core::PluginDefinition& definition) override;
    void start(core::Engine& engine) override;
    void stop(core::Engine& engine) override;

    void requestFrames(core::Engine& engine, const core::Plugin::StageContext& stage);
    void handleInput(core::Engine& engine, const core::Plugin::StageContext& stage);
    void beginFrame(core::Engine& engine, const core::Plugin::StageContext& stage);
    void update(core::Engine& engine, const core::Plugin::StageContext& stage);
    void drawSurfaces(core::Engine& engine, const core::Plugin::StageContext& stage);
    void render(core::Engine& engine, const core::Plugin::StageContext& stage);
    void renderUi(core::Engine& engine, const core::Plugin::StageContext& stage);
    void endFrame(core::Engine& engine, const core::Plugin::StageContext& stage);

  private:
    // Adds the asset type `theme`, whose loads register the theme of a file on top of the theme that the option `base` names, with the images of its surfaces and its font files as dependencies, and build it again in place as the file changes.
    void addThemeType(core::Engine& engine);

    [[nodiscard]] static core::Json readTheme(const assets::Manager::Request& request);
    [[nodiscard]] static std::vector<assets::Manager::Dependency> findThemeFiles(const assets::Manager& assets, const core::Json& document, const assets::Manager::Request& request);

    Ui ui;
    HaylenObject viewportObject{};
    HaylenObject inputObject{};
    HaylenObject rendererObject{};
    HaylenObject renderTargetsObject{};
    HaylenObject fontsObject{};
    HaylenObject textObject{};
    HaylenObject actionsObject{};
    HaylenObject virtualInputObject{};
    HaylenObject textFieldObject{};
    HaylenObject pointerEmulationObject{};
    HaylenObject mixerObject{};
    HaylenObject resumeStoreObject{};
    HaylenObject catalogsObject{};
    HaylenObject nativeViewsObject{};
    HaylenObject formatterObject{};
    SurfacesService surfacesService{ui};
    GuisService guisService{ui, surfacesService};
    ThemesService themesService{ui};
    NavigationService navigationService{ui, guisService};
    RoutersService routersService{ui, navigationService};
    NavigationEffectsService navigationEffectsService{ui};
    PresentationStylesService presentationStylesService{ui};
    FilePreviewsService filePreviewsService{ui};
    PropertyEditorsService propertyEditorsService{ui};
    MessageStylesService messageStylesService{ui};
    ComponentKindsService componentKindsService{ui};
    LayersService layersService{ui};
    AccessibilityProvidersService accessibilityProvidersService{ui};
    LanguageProvidersService languageProvidersService{ui};
    TextInputSessionsService textInputSessionsService{ui};
};

} // namespace haylen::ui
