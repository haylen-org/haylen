#include "ui/NodeBinding.hpp"

#include <lua.hpp>

#include <stdexcept>
#include <string>
#include <string_view>

#include "haylen/core/Variant.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/lua/VariantConverter.hpp"
#include "haylen/ui/KindDescriptor.hpp"

namespace haylen::lua::ui {

void NodeBinding::push(lua_State* L, const std::shared_ptr<haylen::ui::Gui>& gui, const haylen::ui::Component& component) {
    lua::Userdata::emplace<Node>(L, Node{.gui = gui, .handle = component.getHandle()});
}

void NodeBinding::install(lua_State* L) {
    lua::ClassBuilder<Node>(L).property("kind", &lua::Binding::native<&kind>).property("id", &lua::Binding::native<&id>).named(&lua::Binding::native<&get>, &lua::Binding::native<&set>).install();
}

haylen::ui::Component& NodeBinding::checkComponent(lua_State* L) {
    const Node& node = lua::Userdata::check<Node>(L, 1);
    const std::shared_ptr<haylen::ui::Gui> gui = node.gui.lock();
    haylen::ui::Component* component = gui != nullptr ? gui->findNode(node.handle) : nullptr;
    if (component == nullptr) {
        throw std::invalid_argument("The node of this handle left its GUI. Take the handle of the node that replaced it with \"gui:node(id)\".");
    }

    return *component;
}

// The registry holds the properties whose values a variant holds, while lists and tables, such as the items of a list, change only through `gui:set`.
const haylen::core::TypeDescriptor::Property& NodeBinding::checkProperty(lua_State* L, const haylen::ui::Component& component) {
    const std::string_view name = lua::Stack::read<std::string_view>(L, 2);
    const haylen::ui::KindDescriptor& kindDescriptor = component.getKindDescriptor();
    if (const haylen::core::TypeDescriptor::Property* property = kindDescriptor.getType().findProperty(name)) {
        return *property;
    }

    const std::string kindName(component.getKind());
    const std::string propertyName(name);
    if (kindDescriptor.findProperty(name) != nullptr) {
        throw std::invalid_argument("The property \"" + propertyName + "\" of a \"" + kindName + "\" node holds a list or a table. Change it with \"gui:set\".");
    }

    throw std::invalid_argument("A \"" + kindName + "\" node has no property \"" + propertyName + "\".");
}

int NodeBinding::get(lua_State* L) {
    const haylen::ui::Component& component = checkComponent(L);
    const haylen::core::TypeDescriptor::Property& property = checkProperty(L, component);
    lua::VariantConverter::pushProperty(L, property, property.read(component.getTarget()));
    return 1;
}

int NodeBinding::set(lua_State* L) {
    haylen::ui::Component& component = checkComponent(L);
    const haylen::core::TypeDescriptor::Property& property = checkProperty(L, component);
    component.writeProperty(property, lua::VariantConverter::read(L, 3, property.getKind()));
    return 0;
}

int NodeBinding::kind(lua_State* L) {
    lua::Stack::push(L, checkComponent(L).getKind());
    return 1;
}

int NodeBinding::id(lua_State* L) {
    lua::Stack::push(L, checkComponent(L).getId());
    return 1;
}

} // namespace haylen::lua::ui
