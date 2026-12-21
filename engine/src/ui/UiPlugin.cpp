#include "ui/UiPlugin.hpp"

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/ui/AccessibilityProvidersClient.hpp"
#include "haylen/ui/ComponentKindsClient.hpp"
#include "haylen/ui/GuisClient.hpp"
#include "haylen/ui/LayersClient.hpp"
#include "haylen/ui/NavigationClient.hpp"
#include "haylen/ui/TextInputSessionsClient.hpp"
#include "haylen/ui/ThemesClient.hpp"

namespace haylen::ui {

void UiPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.ui");
    definition.setName("UI");
    definition.provide(ui);
    definition.provide(GuisClient::kName, guisService.getObject());
    definition.provide(ThemesClient::kName, themesService.getObject());
    definition.provide(NavigationClient::kName, navigationService.getObject());
    definition.provide(ComponentKindsClient::kName, componentKindsService.getObject());
    definition.provide(LayersClient::kName, layersService.getObject());
    definition.provide(AccessibilityProvidersClient::kName, accessibilityProvidersService.getObject());
    definition.provide(TextInputSessionsClient::kName, textInputSessionsService.getObject());
    definition.hook<&UiPlugin::requestFrames>(core::Stages::kPlatform);
    definition.hook<&UiPlugin::handleInput>(core::Stages::kInput);
    definition.hook<&UiPlugin::beginFrame>(core::Stages::kPreUpdate);
    definition.hook<&UiPlugin::update>(core::Stages::kUpdate);
    definition.hook<&UiPlugin::render>(core::Stages::kRender);
    definition.hook<&UiPlugin::renderUi>(core::Stages::kUi);
    definition.hook<&UiPlugin::endFrame>(core::Stages::kEndFrame);
}

void UiPlugin::start(core::Engine& engine) {
    guisService.start(engine.getKernel().getLifetimes());
    componentKindsService.start(engine);
    layersService.start(engine);
    accessibilityProvidersService.start(engine);
    ui.start(engine, getLifetime());
    textInputSessionsService.start(engine, getLifetime());
}

void UiPlugin::stop(core::Engine& engine) {
    guisService.clear();
    textInputSessionsService.stop();
    ui.stop(engine);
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
