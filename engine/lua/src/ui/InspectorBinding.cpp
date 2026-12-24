#include "ui/InspectorBinding.hpp"

#include <lua.hpp>

#include <array>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/FocusNavigator.hpp"
#include "haylen/ui/Gui.hpp"
#include "haylen/ui/Surface.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/tools/GuiInspector.hpp"
#include "ui/SurfaceBinding.hpp"
#include "ui/UiBinding.hpp"

namespace haylen::lua::ui {

void InspectorBinding::addTo(lua_State* L, int module) {
    const int target = lua_absindex(L, module);
    // clang-format off
    const auto functions = std::to_array<luaL_Reg>({
        {"inspecting", &lua::Binding::native<&inspecting>},
        {"setInspecting", &lua::Binding::native<&setInspecting>},
        {"layoutBoundsVisible", &lua::Binding::native<&layoutBoundsVisible>},
        {"setLayoutBoundsVisible", &lua::Binding::native<&setLayoutBoundsVisible>},
        {"focusPath", &lua::Binding::native<&focusPath>},
        {"focusTargets", &lua::Binding::native<&focusTargets>},
        {"eventLog", &lua::Binding::native<&eventLog>},
        {"clearEventLog", &lua::Binding::native<&clearEventLog>},
        {"counters", &lua::Binding::native<&counters>},
        {nullptr, nullptr},
    });
    // clang-format on
    for (const luaL_Reg* entry = functions.data(); entry->name != nullptr; ++entry) {
        lua_pushcfunction(L, entry->func);
        lua_setfield(L, target, entry->name);
    }
}

// Returns the nodes of the GUI in the order of its tree, each a table with its `depth`, `kind`, `id`, `bounds`, `clip`, `constraints`, `measured`, `margin`, `padding`, `states`, `visible`, `enabled` and the `details` that its kind adds.
int InspectorBinding::inspectGui(lua_State* L) {
    const haylen::ui::Gui& gui = UiBinding::checkGui(L);
    haylen::ui::Context& context = UiBinding::getUi(L).getContext(gui);
    std::vector<haylen::ui::GuiInspector::Node> nodes;
    context.getInspector().collectNodes(context, gui, nodes);

    lua_createtable(L, static_cast<int>(nodes.size()), 0);
    lua_Integer index = 0;
    for (const haylen::ui::GuiInspector::Node& node : nodes) {
        lua_createtable(L, 0, 12);
        lua_pushinteger(L, static_cast<lua_Integer>(node.depth));
        lua_setfield(L, -2, "depth");
        lua::Stack::push(L, node.kind);
        lua_setfield(L, -2, "kind");
        if (!node.id.empty()) {
            lua::Stack::push(L, node.id);
            lua_setfield(L, -2, "id");
        }

        lua::Stack::push(L, context.toDesign(node.bounds));
        lua_setfield(L, -2, "bounds");
        if (node.clip) {
            lua::Stack::push(L, context.toDesign(*node.clip));
            lua_setfield(L, -2, "clip");
        }

        if (node.constraints) {
            pushConstraints(L, context, *node.constraints);
            lua_setfield(L, -2, "constraints");
        }

        if (node.measured) {
            const float scale = getDesignScale(context);
            lua_createtable(L, 0, 2);
            lua::Stack::push(L, node.measured->x * scale);
            lua_setfield(L, -2, "width");
            lua::Stack::push(L, node.measured->y * scale);
            lua_setfield(L, -2, "height");
            lua_setfield(L, -2, "measured");
        }

        lua::Stack::push(L, toDesignInsets(context, node.margin));
        lua_setfield(L, -2, "margin");
        lua::Stack::push(L, toDesignInsets(context, node.padding));
        lua_setfield(L, -2, "padding");
        pushStates(L, node.states);
        lua_setfield(L, -2, "states");
        lua::Stack::push(L, node.visible);
        lua_setfield(L, -2, "visible");
        lua::Stack::push(L, node.enabled);
        lua_setfield(L, -2, "enabled");
        if (!node.details.empty()) {
            lua::JsonConverter::push(L, node.details);
            lua_setfield(L, -2, "details");
        }

        lua_rawseti(L, -2, ++index);
    }

    return 1;
}

// Returns the style of the node with the id as `{key, values, motions}`, where each value names its `part`, `key`, `value`, `layer`, `name`, `block` and whether it is `applied`, and each motion its `part`, `property`, `elapsed` and transition.
int InspectorBinding::inspectStyle(lua_State* L) {
    const haylen::ui::Gui& gui = UiBinding::checkGui(L);
    const std::string_view id = lua::Stack::read<std::string_view>(L, 2);
    const haylen::ui::Component* node = gui.find(id);
    if (node == nullptr) {
        throw std::invalid_argument("The GUI has no node with the id \"" + std::string(id) + "\".");
    }

    const haylen::ui::GuiInspector::NodeStyle style = haylen::ui::GuiInspector::inspectStyle(UiBinding::getUi(L).getContext(gui), *node);
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, std::string_view(style.key));
    lua_setfield(L, -2, "key");

    lua_createtable(L, static_cast<int>(style.values.size()), 0);
    lua_Integer index = 0;
    for (const haylen::ui::GuiInspector::StyleValue& value : style.values) {
        lua_createtable(L, 0, 7);
        for (const auto& [field, text] : {std::pair{"part", &value.part}, std::pair{"name", &value.name}, std::pair{"block", &value.block}}) {
            if (!text->empty()) {
                lua::Stack::push(L, std::string_view(*text));
                lua_setfield(L, -2, field);
            }
        }

        lua::Stack::push(L, std::string_view(value.key));
        lua_setfield(L, -2, "key");
        lua::JsonConverter::push(L, value.value);
        lua_setfield(L, -2, "value");
        lua::Stack::push(L, haylen::core::EnumNames<haylen::ui::StyleLayer>::name(value.layer));
        lua_setfield(L, -2, "layer");
        lua::Stack::push(L, value.applied);
        lua_setfield(L, -2, "applied");
        lua_rawseti(L, -2, ++index);
    }

    lua_setfield(L, -2, "values");

    lua_createtable(L, static_cast<int>(style.motions.size()), 0);
    index = 0;
    for (const haylen::ui::GuiInspector::Motion& motion : style.motions) {
        pushTransition(L, motion.transition);
        if (!motion.part.empty()) {
            lua::Stack::push(L, std::string_view(motion.part));
            lua_setfield(L, -2, "part");
        }

        lua::Stack::push(L, std::string_view(motion.property));
        lua_setfield(L, -2, "property");
        lua::Stack::push(L, motion.elapsed);
        lua_setfield(L, -2, "elapsed");
        lua_rawseti(L, -2, ++index);
    }

    lua_setfield(L, -2, "motions");
    return 1;
}

int InspectorBinding::inspecting(lua_State* L) {
    lua::Stack::push(L, UiBinding::getUi(L).getContext().getInspector().isInspecting());
    return 1;
}

int InspectorBinding::setInspecting(lua_State* L) {
    UiBinding::getUi(L).getContext().getInspector().setInspecting(lua::Stack::read<bool>(L, 1));
    return 0;
}

int InspectorBinding::layoutBoundsVisible(lua_State* L) {
    lua::Stack::push(L, UiBinding::getUi(L).getContext().getInspector().isLayoutBoundsVisible());
    return 1;
}

int InspectorBinding::setLayoutBoundsVisible(lua_State* L) {
    UiBinding::getUi(L).getContext().getInspector().setLayoutBoundsVisible(lua::Stack::read<bool>(L, 1));
    return 0;
}

// Returns the GUI that holds the focus and its nodes from the root to the focused node as `{gui, nodes, item, part}`, each node `{kind, id}`, or `nil` while no node holds the focus.
int InspectorBinding::focusPath(lua_State* L) {
    const haylen::ui::Ui& plugin = UiBinding::getUi(L);
    const haylen::ui::FocusNavigator& focus = plugin.getKeysFocus();
    const std::shared_ptr<haylen::ui::Gui> gui = plugin.findMounted(focus.getFocusedGui());
    if (!gui) {
        lua_pushnil(L);
        return 1;
    }

    std::vector<const haylen::ui::Component*> path;
    haylen::ui::GuiInspector::collectFocusPath(*gui, path);
    lua_createtable(L, 0, 4);
    UiBinding::pushGui(L, gui);
    lua_setfield(L, -2, "gui");
    lua_createtable(L, static_cast<int>(path.size()), 0);
    lua_Integer index = 0;
    for (const haylen::ui::Component* node : path) {
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, node->getKind());
        lua_setfield(L, -2, "kind");
        if (!node->getId().empty()) {
            lua::Stack::push(L, std::string_view(node->getId()));
            lua_setfield(L, -2, "id");
        }

        lua_rawseti(L, -2, ++index);
    }

    lua_setfield(L, -2, "nodes");
    for (const auto& [key, value] : {std::pair{"item", focus.getFocusedItem()}, std::pair{"part", focus.getFocusedPart()}}) {
        if (!value.empty()) {
            lua::Stack::push(L, value);
            lua_setfield(L, -2, key);
        }
    }

    return 1;
}

// Returns the targets that the search of the focus saw in the last frame, those of the screen and then those of every surface, each `{gui, surface, id, item, part, bounds, focused, playArea, shown, editable}`.
int InspectorBinding::focusTargets(lua_State* L) {
    std::vector<haylen::ui::Ui::View> views;
    UiBinding::getUi(L).collectViews(views);
    lua_newtable(L);
    for (const haylen::ui::Ui::View& view : views) {
        addTargets(L, view);
    }

    return 1;
}

// Appends the targets of the screen or of a surface to the list at the top of the stack.
void InspectorBinding::addTargets(lua_State* L, const haylen::ui::Ui::View& view) {
    const haylen::ui::Ui& plugin = UiBinding::getUi(L);
    const haylen::ui::Context& context = *view.context;
    std::vector<haylen::ui::FocusNavigator::DrawnTarget> targets;
    context.getFocus().collectTargets(targets);

    auto index = static_cast<lua_Integer>(lua_rawlen(L, -1));
    for (const haylen::ui::FocusNavigator::DrawnTarget& target : targets) {
        lua_createtable(L, 0, 10);
        if (view.surface) {
            lua::Userdata::emplace<haylen::ui::Surface>(L, view.surface);
            lua_setfield(L, -2, "surface");
        }

        UiBinding::pushGui(L, plugin.findMounted(target.gui));
        lua_setfield(L, -2, "gui");
        for (const auto& [key, value] : {std::pair{"id", target.node}, std::pair{"item", target.item}, std::pair{"part", target.part}}) {
            if (!value.empty()) {
                lua::Stack::push(L, value);
                lua_setfield(L, -2, key);
            }
        }

        lua::Stack::push(L, context.toDesign(target.bounds));
        lua_setfield(L, -2, "bounds");
        for (const auto& [key, value] : {std::pair{"focused", target.focused}, std::pair{"playArea", target.play}, std::pair{"shown", target.shown}, std::pair{"editable", target.inputable}}) {
            lua::Stack::push(L, value);
            lua_setfield(L, -2, key);
        }

        lua_rawseti(L, -2, ++index);
    }
}

// Returns the events that the nodes reported while the inspector inspected, the oldest first, each `{frame, kind, id, name, value, item, index}`.
int InspectorBinding::eventLog(lua_State* L) {
    const auto& events = UiBinding::getUi(L).getContext().getInspector().getEvents();
    lua_createtable(L, static_cast<int>(events.size()), 0);
    lua_Integer index = 0;
    for (const haylen::ui::GuiInspector::Event& event : events) {
        lua_createtable(L, 0, 7);
        lua_pushinteger(L, static_cast<lua_Integer>(event.frame));
        lua_setfield(L, -2, "frame");
        for (const auto& [key, value] : {std::pair{"kind", &event.kind}, std::pair{"id", &event.node}, std::pair{"name", &event.name}, std::pair{"item", &event.item}}) {
            if (!value->empty()) {
                lua::Stack::push(L, std::string_view(*value));
                lua_setfield(L, -2, key);
            }
        }

        lua::JsonConverter::push(L, event.value);
        lua_setfield(L, -2, "value");
        if (event.index) {
            lua_pushinteger(L, static_cast<lua_Integer>(*event.index) + 1);
            lua_setfield(L, -2, "index");
        }

        lua_rawseti(L, -2, ++index);
    }

    return 1;
}

int InspectorBinding::clearEventLog(lua_State* L) {
    UiBinding::getUi(L).getContext().getInspector().clearEvents();
    return 0;
}

// Returns the counters of the last frame as `{layout, style, paint}`.
int InspectorBinding::counters(lua_State* L) {
    const auto [layout, style, paint] = UiBinding::getUi(L).getLastStats();
    lua_createtable(L, 0, 3);

    lua_createtable(L, 0, 4);
    for (const auto& [key, value] : {std::pair{"measures", layout.measures}, std::pair{"cacheHits", layout.cacheHits}, std::pair{"arranges", layout.arranges}}) {
        lua_pushinteger(L, value);
        lua_setfield(L, -2, key);
    }

    lua_createtable(L, 0, 3);
    for (const auto& [key, value] : {std::pair{"area", layout.roots.area}, std::pair{"environment", layout.roots.environment}, std::pair{"change", layout.roots.change}}) {
        lua_pushinteger(L, value);
        lua_setfield(L, -2, key);
    }

    lua_setfield(L, -2, "roots");
    lua_setfield(L, -2, "layout");

    lua_createtable(L, 0, 3);
    for (const auto& [key, value] : {std::pair{"changes", style.changes}, std::pair{"resolves", style.resolves}, std::pair{"cacheHits", style.cacheHits}}) {
        lua_pushinteger(L, value);
        lua_setfield(L, -2, key);
    }

    lua_setfield(L, -2, "style");

    lua_createtable(L, 0, 3);
    for (const auto& [key, value] : {std::pair{"records", paint.records}, std::pair{"kept", paint.kept}, std::pair{"highlights", paint.highlights}}) {
        lua_pushinteger(L, value);
        lua_setfield(L, -2, key);
    }

    lua_setfield(L, -2, "paint");
    return 1;
}

void InspectorBinding::pushStates(lua_State* L, const haylen::ui::InteractionState& states) {
    lua_createtable(L, 0, 2);
    for (const auto& [name, state] : haylen::core::EnumNames<haylen::ui::InteractionState::State>::kNames) {
        if (states.has(state)) {
            lua::Stack::push(L, name);
            lua_pushboolean(L, 1);
            lua_rawset(L, -3);
        }
    }
}

void InspectorBinding::pushConstraints(lua_State* L, const haylen::ui::Context& context, const haylen::ui::Constraints& constraints) {
    const float scale = getDesignScale(context);
    lua_createtable(L, 0, 2);
    pushAxis(L, constraints.getWidthMode(), constraints.getMinWidth(), constraints.getAvailableWidth(), scale);
    lua_setfield(L, -2, "width");
    pushAxis(L, constraints.getHeightMode(), constraints.getMinHeight(), constraints.getAvailableHeight(), scale);
    lua_setfield(L, -2, "height");
}

// An axis without a maximum leaves it out.
void InspectorBinding::pushAxis(lua_State* L, haylen::ui::Constraints::Mode mode, float minimum, float maximum, float scale) {
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, haylen::core::EnumNames<haylen::ui::Constraints::Mode>::name(mode));
    lua_setfield(L, -2, "mode");
    lua::Stack::push(L, minimum * scale);
    lua_setfield(L, -2, "min");
    if (mode != haylen::ui::Constraints::Mode::Unbounded) {
        lua::Stack::push(L, maximum * scale);
        lua_setfield(L, -2, "max");
    }
}

// A transition reads as its `timing`, `duration` and `delay` in seconds and its `motion`, where a spring has no duration.
void InspectorBinding::pushTransition(lua_State* L, const haylen::ui::Transition& transition) {
    lua_createtable(L, 0, 7);
    lua::Stack::push(L, haylen::core::EnumNames<haylen::ui::Transition::Timing>::name(transition.timing));
    lua_setfield(L, -2, "timing");
    if (transition.timing == haylen::ui::Transition::Timing::Curve) {
        lua::Stack::push(L, transition.duration);
        lua_setfield(L, -2, "duration");
    }

    lua::Stack::push(L, transition.delay);
    lua_setfield(L, -2, "delay");
    lua::Stack::push(L, haylen::core::EnumNames<haylen::ui::Transition::Category>::name(transition.category));
    lua_setfield(L, -2, "motion");
}

haylen::math::Insets InspectorBinding::toDesignInsets(const haylen::ui::Context& context, const haylen::math::Insets& insets) {
    const float scale = getDesignScale(context);
    return {.left = insets.left * scale, .top = insets.top * scale, .right = insets.right * scale, .bottom = insets.bottom * scale};
}

// Design units are UI units times one scale, the width of a unit of the UI in design units.
float InspectorBinding::getDesignScale(const haylen::ui::Context& context) {
    return context.toDesign(haylen::math::Rect2D{0.0F, 0.0F, 1.0F, 1.0F}).width;
}

} // namespace haylen::lua::ui
