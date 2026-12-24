#include "debug/GuiCommands.hpp"

#include <format>
#include <memory>
#include <stdexcept>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/InteractionState.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/layout/LayoutStats.hpp"
#include "haylen/ui/paint/PaintStats.hpp"
#include "haylen/ui/style/StyleLayer.hpp"
#include "haylen/ui/style/StyleStats.hpp"
#include "haylen/ui/tools/GuiInspector.hpp"

namespace haylen::debug {

// Each GUI says the surface it is on, whose units its bounds are in, and each node takes one line, indented by its depth, with its kind, its id, its bounds in UI units, the states it holds and how many times it recorded its paint.
std::string GuiCommands::describeTree(ui::Ui& ui) {
    std::vector<std::shared_ptr<ui::Gui>> guis;
    ui.collectMounted(guis);
    if (guis.empty()) {
        return "No GUI is mounted.";
    }

    std::vector<ui::GuiInspector::Node> nodes;
    std::string text;
    for (std::size_t index = 0; index < guis.size(); ++index) {
        ui::Context& context = ui.getContext(*guis[index]);
        appendLine(text, std::format("GUI {}{}", index + 1, describeSurface(ui.findSurface(*guis[index]))));
        context.getInspector().collectNodes(context, *guis[index], nodes);
        for (const ui::GuiInspector::Node& node : nodes) {
            std::string states;
            for (const auto& [name, state] : core::EnumNames<ui::InteractionState::State>::kNames) {
                if (node.states.has(state)) {
                    states += std::format(" {}", name);
                }
            }

            const ui::Component* component = node.id.empty() ? nullptr : guis[index]->find(node.id);
            const std::string records = component != nullptr ? std::format(", painted {} times", component->getPaintRecords()) : std::string();
            const std::string id = node.id.empty() ? std::string() : std::format(" \"{}\"", node.id);
            std::string details;
            for (const auto& [key, value] : node.details.items()) {
                details += std::format(", {} {}", key, value.is_string() ? value.get<std::string>() : value.dump());
            }

            appendLine(text, std::format("{:{}}{}{} at {:g}, {:g}, {:g} by {:g}{}{}{}{}", "", (node.depth + 1) * 2, node.kind, id, node.bounds.x, node.bounds.y, node.bounds.width, node.bounds.height, node.visible ? "" : ", hidden", node.enabled ? "" : ", disabled", records + states, details));
        }
    }

    return text;
}

// Every value of every layer, in the order they apply, with the layer, the block and whether a later value sets the key over it.
std::string GuiCommands::describeStyle(ui::Ui& ui, std::string_view id) {
    std::vector<std::shared_ptr<ui::Gui>> guis;
    ui.collectMounted(guis);
    for (const std::shared_ptr<ui::Gui>& gui : guis) {
        const ui::Component* node = gui->find(id);
        if (node == nullptr) {
            continue;
        }

        const ui::GuiInspector::NodeStyle style = ui::GuiInspector::inspectStyle(ui.getContext(*gui), *node);
        std::string text = std::format("The node \"{}\" resolves its style for \"{}\".", id, style.key.empty() ? "base" : style.key);
        for (const ui::GuiInspector::StyleValue& value : style.values) {
            const std::string part = value.part.empty() ? std::string() : value.part + ".";
            const std::string layer = value.name.empty() ? std::string(core::EnumNames<ui::StyleLayer>::name(value.layer)) : std::format("{} \"{}\"", core::EnumNames<ui::StyleLayer>::name(value.layer), value.name);
            const std::string block = value.block.empty() ? std::string() : std::format(" in \"{}\"", value.block);
            appendLine(text, std::format("  {}{} = {} from {}{}{}", part, value.key, value.value.dump(), layer, block, value.applied ? "" : ", set over"));
        }

        for (const ui::GuiInspector::Motion& motion : style.motions) {
            appendLine(text, std::format("  {}{} moves, {:.2f} s in", motion.part.empty() ? "" : motion.part + ".", motion.property, motion.elapsed));
        }

        return text;
    }

    throw std::invalid_argument(std::format("No mounted GUI has a node with the id \"{}\".", id));
}

// The nodes from the root of the GUI to the one with the focus, then the targets of the last frame that the search of the focus saw.
std::string GuiCommands::describeFocus(ui::Ui& ui) {
    const ui::FocusNavigator& focus = ui.getKeysFocus();
    const std::shared_ptr<ui::Gui> gui = ui.findMounted(focus.getFocusedGui());
    std::string text;
    if (!gui) {
        text = "No node holds the focus.";
    } else {
        std::vector<const ui::Component*> path;
        ui::GuiInspector::collectFocusPath(*gui, path);
        text = "The focus is on";
        for (const ui::Component* node : path) {
            text += node->getId().empty() ? std::format(" > {}", node->getKind()) : std::format(" > {} \"{}\"", node->getKind(), node->getId());
        }

        text += ".";
    }

    std::vector<ui::Ui::View> views;
    ui.collectViews(views);
    std::vector<ui::FocusNavigator::DrawnTarget> targets;
    for (const ui::Ui::View& view : views) {
        view.context->getFocus().collectTargets(targets);
        appendLine(text, std::format("The search of the focus saw {} targets{}.", targets.size(), describeSurface(view.surface.get())));
        for (const ui::FocusNavigator::DrawnTarget& target : targets) {
            const math::Rect2D& bounds = target.bounds;
            const std::string item = target.item.empty() ? std::string() : std::format(", item \"{}\"", target.item);
            appendLine(text, std::format("  \"{}\"{} at {:g}, {:g}, {:g} by {:g}{}{}{}", target.node, item, bounds.x, bounds.y, bounds.width, bounds.height, target.focused ? ", focused" : "", target.play ? ", play area" : "", target.shown ? "" : ", out of view"));
        }
    }

    return text;
}

// A surface without a name reads by its size.
std::string GuiCommands::describeSurface(const ui::Surface* surface) {
    if (surface == nullptr) {
        return {};
    }

    const math::Vec2 size = surface->getPixelSize();
    return surface->getName().empty() ? std::format(" on a surface of {:g} by {:g} pixels", size.x, size.y) : std::format(" on the surface \"{}\"", surface->getName());
}

std::string GuiCommands::describeEvents(ui::Ui& ui) {
    const ui::GuiInspector& inspector = ui.getContext().getInspector();
    if (inspector.getEvents().empty()) {
        return inspector.isInspecting() ? "No node reported an event yet." : "The log of the events is off. Turn it on with \"guiEvents true\".";
    }

    std::string text;
    for (const ui::GuiInspector::Event& event : inspector.getEvents()) {
        const std::string item = event.item.empty() ? std::string() : std::format(" of the item \"{}\"", event.item);
        appendLine(text, std::format("Frame {}: {} \"{}\"{} reported \"{}\" {}", event.frame, event.kind, event.node, item, event.name, event.value.dump()));
    }

    return text;
}

// One line for each counter of the last frame: the layout with the reasons that laid subtrees out again, the style and the paint.
std::string GuiCommands::describeCounters(ui::Ui& ui) {
    const auto [layout, style, paint] = ui.getLastStats();
    std::string text = std::format("Layout: {} measures, {} from the cache, {} arranges.", layout.measures, layout.cacheHits, layout.arranges);
    appendLine(text, std::format("Layout again: {} for an area, {} for the environment, {} for a change of a node.", layout.roots.area, layout.roots.environment, layout.roots.change));
    appendLine(text, std::format("Style: {} changes, {} resolves, {} from the cache.", style.changes, style.resolves, style.cacheHits));
    appendLine(text, std::format("Paint: {} records, {} kept, {} highlights.", paint.records, paint.kept, paint.highlights));
    return text;
}

void GuiCommands::appendLine(std::string& text, std::string_view line) {
    if (!text.empty()) {
        text += '\n';
    }

    text += line;
}

} // namespace haylen::debug
