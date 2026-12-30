#include "haylen/ui/ComponentRegistry.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/VariantJson.hpp"
#include "haylen/core/BuiltInName.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/ui/KindEvent.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"

namespace haylen::ui {

ComponentRegistry::ComponentRegistry(core::TypeRegistry& typeRegistry, const assets::Manager& assets) : types(typeRegistry), common(std::make_shared<KindDescriptor>("component", nullptr)), filePreviews(assets) {
    KindBuilder<Component> builder(*common, types);
    Component::describe(builder);
    common->type = &types.add(builder.take());
    types.add<KindEvent>();
}

std::string ComponentRegistry::describeTaken(std::string_view kind) {
    return "The component kind \"" + std::string(kind) + "\" is already registered.";
}

const std::string& ComponentRegistry::requireFree(const std::string& kind, const Kinds& held) {
    if (kind.empty()) {
        throw std::invalid_argument("A component kind needs a name.");
    }

    if (held.contains(kind)) {
        throw std::invalid_argument(describeTaken(kind));
    }

    return kind;
}

const std::string& ComponentRegistry::requireReplaceable(const std::string& kind) const {
    if (!builtIns.contains(kind)) {
        throw std::invalid_argument("The component kind \"" + kind + "\" replaces a built-in kind, but no built-in kind has that name.");
    }

    if (replacements.contains(kind)) {
        throw std::invalid_argument("The built-in component kind \"" + kind + "\" is already replaced by another kind.");
    }

    return kind;
}

bool ComponentRegistry::canAdd(std::string_view kind) const {
    return !additions.contains(kind) || added.canWait(kind);
}

core::Connection ComponentRegistry::add(std::string kind, Kind description, const core::Lifetime& lifetime) {
    if (description.type == nullptr || !description.create) {
        throw std::invalid_argument("The component kind \"" + kind + "\" needs the registered type of its properties and the function that makes its nodes.");
    }

    core::BuiltInName::refuse(kind);
    const std::string fullName = description.replaces ? core::BuiltInName::write(kind) : std::string();

    // A kind that waits for the one that holds its name takes the name only once that one left.
    if (!added.canWait(description.replaces ? fullName : kind)) {
        static_cast<void>(description.replaces ? requireReplaceable(kind) : requireFree(kind, additions));
    }

    auto descriptor = std::make_shared<KindDescriptor>(kind, common.get());
    descriptor->fullName = fullName;
    descriptor->type = description.type;
    descriptor->parts = common->parts;
    descriptor->parts.insert(descriptor->parts.end(), description.parts.begin(), description.parts.end());
    descriptor->states = std::move(description.states);
    descriptor->nameEvents(std::move(description.events), *types.find<KindEvent>());
    descriptor->styleProperties = std::move(description.styleProperties);
    descriptor->checkStyleProperties();
    if (description.styles.style) {
        description.styles.style->requireKind(*descriptor, kind + ".style");
    }

    for (const auto& [variant, style] : description.styles.variants) {
        style->requireKind(*descriptor, kind + ".variants." + variant);
    }

    descriptor->styles = std::move(description.styles);
    for (const core::TypeDescriptor::Property& typed : description.type->getProperties()) {
        if (common->findProperty(typed.getName()) != nullptr) {
            throw std::invalid_argument("The property \"" + typed.getName() + "\" of the component kind \"" + kind + "\" is a property of every node. Give it another name.");
        }

        const std::optional<core::TypeDescriptor::Range>& range = typed.getRange();
        const KindDescriptor::Options options{
            .invalidation = Invalidation::kLayout,
            .min = range ? range->min : -std::numeric_limits<double>::infinity(),
            .max = range ? range->max : std::numeric_limits<double>::infinity(),
            .unit = typed.getUnit(),
            .flags = typed.getFlags(),
            .readOnly = typed.isReadOnly(),
        };
        descriptor->properties.emplace_back(typed.getName(), options, &readTyped, &writeTyped, &typed);
    }

    descriptor->markPlayerProperties(description.playerProperties);

    return added.add(std::make_shared<RegisteredKind>(RegisteredKind{.name = std::move(kind), .descriptor = std::move(descriptor), .create = std::move(description.create), .shared = std::move(description.shared), .replaces = description.replaces}), lifetime);
}

void ComponentRegistry::addEntry(const std::shared_ptr<RegisteredKind>& entry) {
    if (entry->replaces) {
        replacements.emplace(requireReplaceable(entry->name), entry);
    } else {
        Kinds& held = entry->builtIn ? builtIns : additions;
        held.emplace(requireFree(entry->name, held), entry);
    }

    tellCovered(entry->name);
}

void ComponentRegistry::removeEntry(const RegisteredKind& entry) {
    const std::string name = entry.name;
    if (entry.replaces) {
        replacements.erase(name);
    } else {
        (entry.builtIn ? builtIns : additions).erase(name);
    }

    tellCovered(name);
}

// The nodes of the kind resolve their styles again, since the short name in a theme now means the other kind.
void ComponentRegistry::tellCovered(std::string_view kind) {
    const bool covered = additions.contains(kind);
    for (const Kinds* held : {&builtIns, &replacements}) {
        const auto found = held->find(kind);
        if (found != held->end() && found->second->descriptor->covered != covered) {
            found->second->descriptor->covered = covered;
            ++found->second->descriptor->getThemeUse().revision;
        }
    }
}

// The nodes that show keep the values of their properties, their style by the names of the parts, and the description, which takes the events, the properties that the person changes and the styles of the added kind.
bool ComponentRegistry::takeOver(RegisteredKind& held, RegisteredKind& fresh) {
    if (held.replaces != fresh.replaces || held.shared == nullptr || fresh.shared == nullptr || held.descriptor->type != fresh.descriptor->type) {
        return false;
    }

    if (!held.descriptor->declares(fresh.descriptor->getOwnParts(), fresh.descriptor->states, fresh.descriptor->styleProperties) || !held.shared->takeOver(*fresh.shared)) {
        return false;
    }

    held.descriptor->takeEvents(*fresh.descriptor);
    held.descriptor->styleProperties = std::move(fresh.descriptor->styleProperties);
    held.descriptor->styles = std::move(fresh.descriptor->styles);
    ++held.descriptor->getThemeUse().revision;
    held.descriptor->reload = ++reload;
    return true;
}

void ComponentRegistry::removeAdded() noexcept {
    added.clear();
    propertyEditors.clear();
}

void ComponentRegistry::readTyped(const KindDescriptor::Property& property, PropertyReader& reader, Component& component) {
    const auto& typed = *static_cast<const core::TypeDescriptor::Property*>(property.getContext());
    if (!reader.has(property.getName())) {
        return;
    }

    if (typed.isReadOnly()) {
        reader.fail(property.getName(), "is read-only");
    }

    const core::Variant read = readValue(typed, property, reader);
    try {
        typed.write(component.getTarget(), read);
    } catch (const std::invalid_argument&) {
        reader.fail(property.getName(), "takes a value of the kind \"" + std::string(core::EnumNames<core::Variant::Kind>::name(typed.getKind())) + "\"");
    }
}

void ComponentRegistry::writeTyped(const KindDescriptor::Property& property, const Component& component, core::Json& values) {
    const auto& typed = *static_cast<const core::TypeDescriptor::Property*>(property.getContext());
    const core::Variant value = typed.read(component.getTarget());
    if (typed.isEnum() && value.getKind() == core::Variant::Kind::Integer) {
        values[property.getName()] = std::string(typed.getEnumName(value.getInteger()));
        return;
    }

    if (value.getKind() == core::Variant::Kind::Color) {
        values[property.getName()] = value.getColor().toHex();
        return;
    }

    values[property.getName()] = core::VariantJson::toJson(value);
}

// A color takes the forms of every color of the UI, such as `#ff8800`, an enum the name of a value, a vector takes a list of its numbers, and every other value takes the JSON form of its kind.
core::Variant ComponentRegistry::readValue(const core::TypeDescriptor::Property& typed, const KindDescriptor::Property& property, PropertyReader& reader) {
    const std::string_view name = property.getName();
    const core::Variant::Kind kind = typed.getKind();
    if (kind == core::Variant::Kind::Color) {
        math::Color color;
        reader.read(name, property.getInvalidation(), color);
        return core::Variant::fromColor(color);
    }

    const core::Json& value = *reader.take(name, property.getInvalidation());
    if (typed.isEnum()) {
        const std::optional<std::int64_t> chosen = value.is_string() ? typed.findEnumValue(value.get<std::string>()) : std::nullopt;
        if (!chosen) {
            reader.fail(name, "takes the name of one of its values");
        }

        return core::Variant::fromInteger(*chosen);
    }

    const std::array<std::size_t, 3> sizes{2, 3, 4};
    const bool vector = kind == core::Variant::Kind::Vec2 || kind == core::Variant::Kind::Vec3 || kind == core::Variant::Kind::Vec4;
    if (vector) {
        const std::size_t size = sizes[static_cast<std::size_t>(kind) - static_cast<std::size_t>(core::Variant::Kind::Vec2)];
        if (!value.is_array() || value.size() != size || !std::ranges::all_of(value, [](const core::Json& item) { return item.is_number(); })) {
            reader.fail(name, "takes a list of " + std::to_string(size) + " numbers");
        }

        const auto at = [&value](std::size_t index) { return value[index].get<float>(); };
        if (size == 2) {
            return core::Variant::fromVec2({at(0), at(1)});
        }

        return size == 3 ? core::Variant::fromVec3({at(0), at(1), at(2)}) : core::Variant::fromVec4({at(0), at(1), at(2), at(3)});
    }

    if (value.is_string() && !typed.isChoice(value.get_ref<const std::string&>())) {
        reader.fail(name, "takes one of its options");
    }

    return core::VariantJson::fromJson(value);
}

const RegisteredKind* ComponentRegistry::findEntry(std::string_view kind) const {
    const std::optional<std::string_view> full = core::BuiltInName::read(kind);
    if (!full) {
        if (const auto addition = additions.find(kind); addition != additions.end()) {
            return addition->second.get();
        }
    }

    const std::string_view name = full.value_or(kind);
    if (const auto replaced = replacements.find(name); replaced != replacements.end()) {
        return replaced->second.get();
    }

    const auto found = builtIns.find(name);
    return found != builtIns.end() ? found->second.get() : nullptr;
}

std::unique_ptr<Component> ComponentRegistry::create(std::string_view kind) const {
    const RegisteredKind* entry = findEntry(kind);
    if (entry == nullptr) {
        throw std::invalid_argument("There is no UI component kind named \"" + std::string(kind) + "\".");
    }

    std::unique_ptr<Component> component = entry->create();
    component->kindDescriptor = entry->descriptor;
    return component;
}

bool ComponentRegistry::contains(std::string_view kind) const {
    return findEntry(kind) != nullptr;
}

std::vector<std::string> ComponentRegistry::getKinds() const {
    std::vector<std::string> names;
    for (const Kinds* held : {&builtIns, &additions}) {
        for (const auto& [name, entry] : *held) {
            names.push_back(entry->descriptor->getKey());
        }
    }

    std::ranges::sort(names);
    return names;
}

const KindDescriptor* ComponentRegistry::findKind(std::string_view kind) const {
    const RegisteredKind* entry = findEntry(kind);
    return entry != nullptr ? entry->descriptor.get() : nullptr;
}

std::vector<const KindDescriptor*> ComponentRegistry::findReporting(std::string_view kind, const core::Json& templates) const {
    const KindDescriptor* found = findKind(kind);
    if (found == nullptr) {
        return {};
    }

    std::vector<const KindDescriptor*> reporting{found};
    if (found->isBuiltIn() && found->getName() == "collection") {
        collectKinds(templates, reporting);
    }

    return reporting;
}

void ComponentRegistry::collectKinds(const core::Json& tree, std::vector<const KindDescriptor*>& reporting) const {
    if (tree.is_object()) {
        const auto kind = tree.find("kind");
        const KindDescriptor* found = kind != tree.end() && kind->is_string() ? findKind(kind->get<std::string>()) : nullptr;
        if (found != nullptr) {
            reporting.push_back(found);
        }
    }

    for (const core::Json& inner : tree) {
        if (inner.is_structured()) {
            collectKinds(inner, reporting);
        }
    }
}

void ComponentRegistry::changeTheme(const Theme::Changes& changes) {
    for (const Kinds* held : {&builtIns, &replacements, &additions}) {
        for (const auto& [name, entry] : *held) {
            KindDescriptor::ThemeUse& use = entry->descriptor->getThemeUse();
            const bool styled = std::ranges::any_of(changes.kinds, [&name](std::string_view kind) { return core::BuiltInName::read(kind).value_or(kind) == name; });
            if (styled || use.reads.intersects(changes.tokens)) {
                ++use.revision;
            }
        }
    }
}

} // namespace haylen::ui
