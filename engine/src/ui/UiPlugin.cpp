#include "ui/UiPlugin.hpp"

#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/audio/MixerClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/graphics/TextureAssetOptions.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/ActionMaps.hpp"
#include "haylen/input/AppTextField.hpp"
#include "haylen/input/Input.hpp"
#include "haylen/input/PointerEmulation.hpp"
#include "haylen/input/VirtualInput.hpp"
#include "haylen/localization/CatalogsClient.hpp"
#include "haylen/localization/FormatterClient.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "haylen/storage/ResumeStoreClient.hpp"
#include "haylen/text/FontLibrary.hpp"
#include "haylen/text/TextPlugin.hpp"
#include "haylen/ui/AccessibilityProvidersClient.hpp"
#include "haylen/ui/ComponentKindsClient.hpp"
#include "haylen/ui/FilePreviewsClient.hpp"
#include "haylen/ui/GuisClient.hpp"
#include "haylen/ui/LanguageProvidersClient.hpp"
#include "haylen/ui/LayersClient.hpp"
#include "haylen/ui/MessageStylesClient.hpp"
#include "haylen/ui/NavigationClient.hpp"
#include "haylen/ui/NavigationEffectsClient.hpp"
#include "haylen/ui/PresentationStylesClient.hpp"
#include "haylen/ui/PropertyEditorsClient.hpp"
#include "haylen/ui/RoutersClient.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/SurfacesClient.hpp"
#include "haylen/ui/TextInputSessionsClient.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/ThemesClient.hpp"

namespace haylen::ui {

void UiPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.ui");
    definition.setName("UI");
    definition.provide(ui);
    definition.provide(GuisClient::kName, guisService.getObject());
    definition.provide(SurfacesClient::kName, surfacesService.getObject());
    definition.provide(ThemesClient::kName, themesService.getObject());
    definition.provide(NavigationClient::kName, navigationService.getObject());
    definition.provide(RoutersClient::kName, routersService.getObject());
    definition.provide(NavigationEffectsClient::kName, navigationEffectsService.getObject());
    definition.provide(PresentationStylesClient::kName, presentationStylesService.getObject());
    definition.provide(FilePreviewsClient::kName, filePreviewsService.getObject());
    definition.provide(PropertyEditorsClient::kName, propertyEditorsService.getObject());
    definition.provide(MessageStylesClient::kName, messageStylesService.getObject());
    definition.provide(ComponentKindsClient::kName, componentKindsService.getObject());
    definition.provide(LayersClient::kName, layersService.getObject());
    definition.provide(AccessibilityProvidersClient::kName, accessibilityProvidersService.getObject());
    definition.provide(LanguageProvidersClient::kName, languageProvidersService.getObject());
    definition.provide(TextInputSessionsClient::kName, textInputSessionsService.getObject());
    definition.require(graphics::Viewport::kService, viewportObject);
    definition.require(input::Input::kService, inputObject);
    definition.require(graphics2d::Renderer2D::kService, rendererObject);
    definition.require(graphics::RenderTargetsClient::kName, renderTargetsObject);
    definition.require(text::FontLibrary::kService, fontsObject);
    definition.require(text::TextPlugin::kService, textObject);
    definition.require(input::ActionMaps::kService, actionsObject);
    definition.require(input::VirtualInput::kService, virtualInputObject);
    definition.require(input::AppTextField::kService, textFieldObject);
    definition.require(input::PointerEmulation::kService, pointerEmulationObject);
    definition.require(audio::MixerClient::kName, mixerObject, core::PluginDefinition::Need::Optional);
    definition.require(storage::ResumeStoreClient::kName, resumeStoreObject, core::PluginDefinition::Need::Optional);
    definition.require(localization::CatalogsClient::kName, catalogsObject, core::PluginDefinition::Need::Optional);
    definition.require(platform::NativeViewsClient::kName, nativeViewsObject, core::PluginDefinition::Need::Optional);
    definition.require(localization::FormatterClient::kName, formatterObject, core::PluginDefinition::Need::Optional);
    definition.hook<&UiPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&UiPlugin::handleInput>(core::Stages::kInput);
    definition.hook<&UiPlugin::beginFrame>(core::Stages::kPreUpdate);
    definition.hook<&UiPlugin::update>(core::Stages::kUpdate);
    definition.hook<&UiPlugin::drawSurfaces>(core::Stages::kPrepareRender);
    definition.hook<&UiPlugin::render>(core::Stages::kRender);
    definition.hook<&UiPlugin::renderUi>(core::Stages::kUi);
    definition.hook<&UiPlugin::endFrame>(core::Stages::kEndFrame);
}

void UiPlugin::start(core::Engine& engine) {
    engine.getTypes().add<Surface>();
    guisService.start(engine.getKernel().getLifetimes());
    surfacesService.start(engine, graphics::RenderTargetsClient(renderTargetsObject));
    navigationService.start(engine.getKernel().getLifetimes());
    routersService.start(engine.getKernel().getLifetimes());
    navigationEffectsService.start(engine);
    presentationStylesService.start(engine);
    filePreviewsService.start(engine);
    propertyEditorsService.start(engine);
    messageStylesService.start(engine);
    themesService.start(engine);
    componentKindsService.start(engine);
    layersService.start(engine);
    accessibilityProvidersService.start(engine);
    languageProvidersService.start(engine);
    ui.start(engine, getLifetime(), platform::NativeViewsClient(nativeViewsObject), localization::FormatterClient(formatterObject));
    textInputSessionsService.start(engine, getLifetime());
    addThemeType(engine);
}

void UiPlugin::stop(core::Engine& engine) {
    guisService.clear();
    surfacesService.stop();
    routersService.stop();
    navigationService.clear();
    textInputSessionsService.stop();
    ui.stop(engine);
}

// A theme builds on the frame thread, where its base and the fonts of the library live, and takes its images and fonts from the cache, where its dependencies loaded them.
void UiPlugin::addThemeType(core::Engine& engine) {
    // clang-format off
    engine.getAssets().addType<std::shared_ptr<const ui::Theme>, core::Json, ui::Theme>({
        .name = "theme",
        .options = {"base"},
        .normalize = [](const core::Json& options) {
            const core::Json base = options.value("base", core::Json("dark"));
            if (!base.is_string()) {
                throw std::invalid_argument("The option \"base\" of a theme names the theme it starts from, such as \"dark\", not " + core::JsonValidator::quote(base) + ".");
            }

            return core::Json{{"base", base}};
        },
        .decode = [](assets::Manager::Request& request) { return readTheme(request); },
        .finalize = [this, &engine](core::Json document, const assets::Manager::Request& request) {
            auto theme = std::make_shared<ui::Theme>(ui.readTheme(engine, core::JsonReader(document, request.path), request.options.at("base").get<std::string>()));
            ui.addTheme(*theme);
            return theme;
        },
        .view = [](std::shared_ptr<ui::Theme> theme) { return std::shared_ptr<const ui::Theme>(std::move(theme)); },
        .reload = [this, &engine](const std::shared_ptr<ui::Theme>& theme, assets::Manager::Request& request) {
            const core::Json document = readTheme(request);
            ui::Theme changed = ui.readTheme(engine, core::JsonReader(document, request.path), request.options.at("base").get<std::string>());
            ui.addTheme(changed);
            *theme = std::move(changed);
        },
        .dependencies = [&engine](const core::Json& document, const assets::Manager::Request& request) { return findThemeFiles(engine.getAssets(), document, request); },
    }, getLifetime());
    // clang-format on
}

core::Json UiPlugin::readTheme(const assets::Manager::Request& request) {
    const std::string_view text(reinterpret_cast<const char*>(request.bytes.data()), request.bytes.size());
    return core::JsonReader::parse(text, request.path);
}

// The images of the surfaces, besides the vector images that raster as they draw, and the font files load first. A surface without an image loads nothing, and a file that breaks the format of themes fails with the sentence that reading it gives.
std::vector<assets::Manager::Dependency> UiPlugin::findThemeFiles(const assets::Manager& assets, const core::Json& document, const assets::Manager::Request& request) {
    const core::JsonReader theme(document, request.path);
    std::vector<assets::Manager::Dependency> files;
    if (const std::optional<core::JsonReader> surfaces = theme.find("surfaces"); surfaces && surfaces->isObject()) {
        for (const auto& item : surfaces->getValue().items()) {
            const core::JsonReader surface = surfaces->at(item.key());
            const std::optional<core::JsonReader> image = surface.isObject() ? surface.find("image") : std::nullopt;
            if (!image) {
                continue;
            }

            const std::string path = image->readText();
            if (assets.findTypeForPath(path) == "vectorImage") {
                continue;
            }

            graphics::Texture::Options options;
            surface.readInto("filter", options.filter);
            files.push_back({.type = "texture", .path = path, .options = graphics::TextureAssetOptions::write(options)});
        }
    }

    if (const std::optional<core::JsonReader> fonts = theme.find("fontFiles"); fonts && fonts->isObject()) {
        for (const auto& item : fonts->getValue().items()) {
            files.push_back({.type = "font", .path = fonts->at(item.key()).readText(), .options = core::Json::object()});
        }
    }

    return files;
}

void UiPlugin::requestFrames(core::Engine& engine, const core::Plugin::StageContext& stage) {
    ui.requestFrames(engine, stage);
}

void UiPlugin::handleInput(core::Engine& engine, const core::Plugin::StageContext& stage) {
    ui.handleInput(engine, stage);
}

void UiPlugin::beginFrame(core::Engine& engine, const core::Plugin::StageContext& stage) {
    ui.beginFrame(engine, stage);
}

void UiPlugin::update(core::Engine& engine, const core::Plugin::StageContext& stage) {
    textInputSessionsService.update();
    ui.update(engine, stage);
}

void UiPlugin::drawSurfaces(core::Engine& engine, const core::Plugin::StageContext& stage) {
    ui.drawSurfaces(engine, stage);
}

void UiPlugin::render(core::Engine& engine, const core::Plugin::StageContext& stage) {
    ui.render(engine, stage);
}

void UiPlugin::renderUi(core::Engine& engine, const core::Plugin::StageContext& stage) {
    ui.renderUi(engine, stage);
}

void UiPlugin::endFrame(core::Engine& engine, const core::Plugin::StageContext& stage) {
    ui.endFrame(engine, stage);
}

} // namespace haylen::ui
