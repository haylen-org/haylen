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
#include "haylen/core/EnumNames.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/ui/style/ComponentStyle.hpp"

namespace haylen::ui {

ComponentRegistry::ComponentRegistry(core::TypeRegistry& typeRegistry, const assets::Manager& assets) : types(typeRegistry), common(std::make_shared<KindDescriptor>("component", nullptr)), filePreviews(assets) {
    KindBuilder<Component> builder(*common, types);
    Component::describe(builder);
    common->type = &types.add(builder.take());
}

void ComponentRegistry::Added::setBlocked(bool) {
    throw std::logic_error("A component kind cannot be blocked. Disconnect it to remove it.");
}

// The name of a kind whose connection ended is free again, such as for a module that reloads and adds its kind once more.
const std::string& ComponentRegistry::checkName(const std::string& kind) {
    if (kind.empty()) {
        throw std::invalid_argument("A component kind needs a name.");
    }

    const auto found = kinds.find(kind);
    if (found != kinds.end() && !found->second.isLive()) {
        kinds.erase(found);
    } else if (found != kinds.end()) {
        throw std::invalid_argument("The component kind \"" + kind + "\" is already registered.");
    }

    return kind;
}

// A replacement whose connection ended gives the name back to the built-in kind, which another kind may then replace.
const std::string& ComponentRegistry::checkReplaced(const std::string& kind) {
    const auto builtIn = kinds.find(kind);
    if (builtIn == kinds.end() || builtIn->second.added != nullptr) {
        throw std::invalid_argument("The component kind \"" + kind + "\" replaces a built-in kind, but no built-in kind has that name.");
    }

    const auto found = replacements.find(kind);
    if (found != replacements.end() && !found->second.isLive()) {
        replacements.erase(found);
    } else if (found != replacements.end()) {
        throw std::invalid_argument("The built-in component kind \"" + kind + "\" is already replaced by another kind.");
    }

    return kind;
}

core::Connection ComponentRegistry::add(std::string kind, Kind description, core::Lifetime lifetime) {
    if (description.type == nullptr || !description.create) {
        throw std::invalid_argument("The component kind \"" + kind + "\" needs the registered type of its properties and the function that makes its nodes.");
    }

    const std::string& name = description.replaces ? checkReplaced(kind) : checkName(kind);
    auto descriptor = std::make_shared<KindDescriptor>(name, common.get());
    descriptor->type = description.type;
    descriptor->parts = common->parts;
    descriptor->parts.insert(descriptor->parts.end(), description.parts.begin(), description.parts.end());
    descriptor->states = std::move(description.states);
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
            .minimum = range ? range->min : -std::numeric_limits<double>::infinity(),
            .maximum = range ? range->max : std::numeric_limits<double>::infinity(),
            .unit = typed.getUnit(),
            .flags = typed.getFlags(),
            .readOnly = typed.isReadOnly(),
        };
        descriptor->properties.emplace_back(typed.getName(), options, &readTyped, &writeTyped, &typed);
    }

    auto added = std::make_shared<Added>();
    added->owner = std::move(lifetime);
    std::map<std::string, Entry, std::less<>>& entries = description.replaces ? replacements : kinds;
    entries.emplace(std::move(kind), Entry{.descriptor = std::move(descriptor), .create = std::move(description.create), .added = added});
    return core::Connection(added);
}

void ComponentRegistry::removeAdded() noexcept {
    std::erase_if(kinds, [](const auto& entry) { return entry.second.added != nullptr; });
    replacements.clear();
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

const ComponentRegistry::Entry* ComponentRegistry::findLive(std::string_view kind) const {
    const auto replaced = replacements.find(kind);
    if (replaced != replacements.end() && replaced->second.isLive()) {
        return &replaced->second;
    }

    const auto found = kinds.find(kind);
    if (found == kinds.end() || !found->second.isLive()) {
        return nullptr;
    }

    return &found->second;
}

std::unique_ptr<Component> ComponentRegistry::create(std::string_view kind) const {
    const Entry* entry = findLive(kind);
    if (entry == nullptr) {
        throw std::invalid_argument("There is no UI component kind named \"" + std::string(kind) + "\".");
    }

    std::unique_ptr<Component> component = entry->create();
    component->kindDescriptor = entry->descriptor;
    return component;
}

bool ComponentRegistry::contains(std::string_view kind) const {
    return findLive(kind) != nullptr;
}

std::vector<std::string> ComponentRegistry::getKinds() const {
    std::vector<std::string> names;
    for (const auto& [kind, entry] : kinds) {
        if (entry.isLive()) {
            names.push_back(kind);
        }
    }

    return names;
}

const KindDescriptor* ComponentRegistry::findKind(std::string_view kind) const {
    const Entry* entry = findLive(kind);
    return entry != nullptr ? entry->descriptor.get() : nullptr;
}

void ComponentRegistry::changeTheme(const Theme::Changes& changes, std::uint64_t revision) {
    for (const auto* entries : {&kinds, &replacements}) {
        for (const auto& [name, entry] : *entries) {
            KindDescriptor::ThemeUse& use = entry.descriptor->getThemeUse();
            const bool styled = std::ranges::find(changes.kinds, name) != changes.kinds.end();
            if (styled || use.reads.intersects(changes.tokens)) {
                use.revision = revision;
            }
        }
    }
}

} // namespace haylen::ui
