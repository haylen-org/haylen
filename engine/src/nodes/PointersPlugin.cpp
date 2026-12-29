#include "nodes/PointersPlugin.hpp"

#include "haylen/core/Engine.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/ui/Ui.hpp"

namespace haylen::nodes {

void PointersPlugin::define(core::PluginDefinition& definition) {
    definition.setId("haylen.nodes.pointers");
    definition.setName("Pointers of nodes");
    definition.provide(pointers);
    definition.require(ui::Ui::kService, uiObject, core::PluginDefinition::Need::Optional);
    definition.hook<&PointersPlugin::settle>(core::Stages::kPlatform);
    definition.hook<&PointersPlugin::endViews>(core::Stages::kEndFrame);
}

void PointersPlugin::start(core::Engine& engine) {
    if (ui::Ui* ui = engine.findService<ui::Ui>()) {
        pointers.start(engine, *ui, getLifetime());
    }
}

void PointersPlugin::stop(core::Engine&) {
    pointers.stop();
}

void PointersPlugin::settle(core::Engine&, const core::Plugin::StageContext&) {
    pointers.settle();
}

// A frame that draws nothing keeps the views of the one before it, which the person still sees.
void PointersPlugin::endViews(core::Engine& engine, const core::Plugin::StageContext&) {
    if (engine.isDrawing()) {
        pointers.endViews();
    }
}

} // namespace haylen::nodes
