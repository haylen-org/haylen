#include "haylen/ui/ComponentRegistry.hpp"

#include <algorithm>
#include <stdexcept>

namespace haylen::ui {

ComponentRegistry::ComponentRegistry(core::TypeRegistry& typeRegistry) : types(typeRegistry), common(std::make_unique<KindDescriptor>("component", nullptr)) {
    KindBuilder<Component> builder(*common, types);
    Component::describe(builder);
    common->type = &types.add(builder.take());
}

const std::string& ComponentRegistry::checkName(const std::string& kind) const {
    if (kind.empty()) {
        throw std::invalid_argument("A component kind needs a name.");
    }

    if (kinds.contains(kind)) {
        throw std::invalid_argument("The component kind \"" + kind + "\" is already registered.");
    }

    return kind;
}

std::unique_ptr<Component> ComponentRegistry::create(std::string_view kind) const {
    const auto found = kinds.find(kind);
    if (found == kinds.end()) {
        throw std::invalid_argument("There is no UI component kind named \"" + std::string(kind) + "\".");
    }

    std::unique_ptr<Component> component = found->second.create();
    component->kindDescriptor = found->second.descriptor.get();
    return component;
}

bool ComponentRegistry::contains(std::string_view kind) const {
    return kinds.contains(kind);
}

std::vector<std::string> ComponentRegistry::getKinds() const {
    std::vector<std::string> names;
    for (const auto& [kind, entry] : kinds) {
        names.push_back(kind);
    }

    return names;
}

const KindDescriptor* ComponentRegistry::findKind(std::string_view kind) const {
    const auto found = kinds.find(kind);
    return found != kinds.end() ? found->second.descriptor.get() : nullptr;
}

void ComponentRegistry::changeTheme(const Theme::Changes& changes, std::uint64_t revision) {
    for (const auto& [name, entry] : kinds) {
        KindDescriptor::ThemeUse& use = entry.descriptor->getThemeUse();
        const bool styled = std::ranges::find(changes.kinds, name) != changes.kinds.end();
        if (styled || use.reads.intersects(changes.tokens)) {
            use.revision = revision;
        }
    }
}

} // namespace haylen::ui
