#include "3d/graphics/GuiPanelComponent3D.hpp"

#include <utility>

#include "3d/graphics/GuiPanels3D.hpp"
#include "haylen/3d/nodes/NodeTree3D.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/nodes/ComponentStore.hpp"
#include "haylen/nodes/NodeTree.hpp"

namespace haylen::graphics3d {

GuiPanelComponent3D::GuiPanelComponent3D(core::TypeRegistry& types, std::shared_ptr<const MeshComponent3D> meshType, std::shared_ptr<GuiPanels3D> sharedPanels) : ComponentType(types.add<Settings>()), meshes(std::move(meshType)), panels(std::move(sharedPanels)) {}

void GuiPanelComponent3D::Settings::describe(core::TypeBuilder<Settings>& type) {
    using Options = GuiPanel3D::Options;
    const core::TypeDescriptor::Flags saved{.serialize = true, .inspect = true};
    const core::TypeDescriptor::Flags animated{.serialize = true, .animate = true, .inspect = true};
    type.name("GuiPanelComponent3D");
    type.defaults();
    type.nested<&Settings::panel, &Options::size>("size", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::panel, &Options::unitsPerMeter>("unitsPerMeter", {.flags = saved});
    type.nested<&Settings::panel, &Options::curveRadius>("curveRadius", {.flags = saved, .unit = "meters"});
    type.nested<&Settings::panel, &Options::resolution>("resolution", {.flags = saved});
    type.nested<&Settings::panel, &Options::maxSide>("maxSide", {.flags = saved});
    type.nested<&Settings::panel, &Options::clearColor>("clearColor", {.flags = saved});
    type.nested<&Settings::panel, &Options::color>("color", {.flags = animated});
    type.nested<&Settings::panel, &Options::interactive>("interactive", {.flags = saved});
    type.nested<&Settings::panel, &Options::focusOnPress>("focusOnPress", {.flags = saved});
    type.nested<&Settings::panel, &Options::decorative>("decorative", {.flags = saved});
    type.nested<&Settings::panel, &Options::depthTest>("depthTest", {.flags = saved});
    type.nested<&Settings::panel, &Options::lit>("lit", {.flags = saved});
    type.nested<&Settings::panel, &Options::toneMapped>("toneMapped", {.flags = saved});
    type.nested<&Settings::panel, &Options::fog>("fog", {.flags = saved});
    type.nested<&Settings::panel, &Options::renderOrder>("renderOrder", {.flags = saved});
    type.nested<&Settings::panel, &Options::layers>("layers", {.flags = saved});
    type.nested<&Settings::panel, &Options::castsShadows>("castsShadows", {.flags = saved});
    type.nested<&Settings::panel, &Options::receivesShadows>("receivesShadows", {.flags = saved});
    type.nested<&Settings::panel, &Options::visible>("visible", {.flags = saved});
}

std::shared_ptr<GuiPanel3D> GuiPanelComponent3D::getPanel(const nodes::Component& component) {
    const nodes::Node& node = component.getNode();
    const nodes::ComponentStore::Place place = node.getTree().getComponents().locate(node, *component.getType());
    return static_cast<Pool&>(place.pool).getPanel(place.index);
}

// The store makes pools only for the trees of the dimensions that the type supports, which is 3D alone.
std::unique_ptr<nodes::ComponentPool> GuiPanelComponent3D::createPool(nodes::NodeTree& tree) const {
    return std::make_unique<Pool>(*this, static_cast<nodes3d::NodeTree3D&>(tree));
}

GuiPanelComponent3D::Pool::Pool(const GuiPanelComponent3D& panelType, nodes3d::NodeTree3D& owner) : BillboardPool3D(panelType, panelType.meshes, owner), panels(panelType.panels) {}

const std::shared_ptr<GuiPanel3D>& GuiPanelComponent3D::Pool::getPanel(std::size_t index) {
    Entry& entry = getEntry(index);
    if (!entry.drawn) {
        refresh(entry);
    }

    return entry.drawn;
}

void GuiPanelComponent3D::Pool::refresh(Entry& entry) {
    GuiPanel3D::Options options = entry.settings.panel;
    options.transform = entry.placed;
    if (entry.drawn) {
        entry.drawn->setOptions(options);
        return;
    }

    entry.drawn = std::make_shared<GuiPanel3D>(panels, options, core::Lifetime{});
}

} // namespace haylen::graphics3d
