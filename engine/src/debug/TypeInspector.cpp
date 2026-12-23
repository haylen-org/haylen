#include "haylen/debug/TypeInspector.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <system_error>
#include <utility>

#include <fast_float/fast_float.h>

namespace haylen::debug {

// Writes the shortest text that reads back as the number through a buffer on the stack, since the standard formatting of a floating point number may allocate, and the inspector lists the same values again four times per second.
template <typename Number> void TypeInspector::appendNumber(std::string& text, Number value) {
    std::array<char, 32> buffer{};
    const std::to_chars_result written = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value);
    text.append(buffer.data(), written.ptr);
}

void TypeInspector::appendTuple(std::string& text, std::initializer_list<float> values) {
    text += '(';
    bool first = true;
    for (const float value : values) {
        if (!first) {
            text += ", ";
        }

        appendNumber(text, value);
        first = false;
    }

    text += ')';
}

void TypeInspector::watch(std::string name, const core::TypeDescriptor& type, void* object, core::Lifetime owner) {
    if (name.empty()) {
        throw std::invalid_argument("A watched object needs a name.");
    }

    if (owner.isEnded()) {
        throw std::invalid_argument(std::format("The owner of the object \"{}\" already ended, so the inspector cannot watch it.", name));
    }

    dropEnded();
    const bool taken = std::ranges::any_of(objects, [&name](const Watched& watched) { return watched.name == name; });
    if (taken) {
        throw std::invalid_argument(std::format("The inspector already watches an object named \"{}\". Give each watched object a name of its own.", name));
    }

    const auto place = std::ranges::lower_bound(objects, name, {}, &Watched::name);
    objects.insert(place, {.name = std::move(name), .type = &type, .object = object, .owner = std::move(owner)});
}

void TypeInspector::unwatch(std::string_view name) noexcept {
    std::erase_if(objects, [name](const Watched& watched) { return watched.name == name; });
}

core::Connection TypeInspector::addRoot(std::string name, std::shared_ptr<Inspector::Root> root, core::Lifetime owner) {
    if (name.empty() || name == kRoot || name.find('.') != std::string::npos) {
        throw std::invalid_argument(std::format("The inspector cannot add a root named \"{}\". Name a root with one key that is not \"{}\", such as \"csharp\".", name, kRoot));
    }

    if (owner.isEnded()) {
        throw std::invalid_argument(std::format("The owner of the root \"{}\" already ended, so the inspector cannot add it.", name));
    }

    dropEnded();
    if (findRoot(name) != nullptr) {
        throw std::invalid_argument(std::format("The inspector already has a root named \"{}\" of a plugin. Give each root a name of its own.", name));
    }

    auto entry = std::make_shared<RootEntry>();
    entry->inspector = this;
    entry->name = std::move(name);
    entry->root = std::move(root);
    entry->owner = std::move(owner);
    roots.push_back(entry);
    return core::Connection(std::weak_ptr<core::Connection::Link>(entry));
}

void TypeInspector::RootEntry::disconnect() {
    if (inspector != nullptr) {
        std::erase_if(inspector->roots, [this](const std::shared_ptr<RootEntry>& entry) { return entry.get() == this; });
        inspector = nullptr;
    }
}

// The listing fills its storage before, so listing the same objects again allocates nothing.
void TypeInspector::list(std::span<const std::string> path, Inspector::Listing& listing) {
    dropEnded();
    if (path.empty()) {
        listRoots(path, listing);
        return;
    }

    if (Inspector::Root* root = findRoot(path.front())) {
        root->list(path.subspan(1), listing);
        return;
    }

    if (path.front() != kRoot) {
        requireScripts(path).list(path, listing);
        return;
    }

    if (path.size() == 1) {
        listObjects(listing);
        return;
    }

    const Watched& watched = at(path[1]);
    if (path.size() > 2) {
        throw std::invalid_argument(std::format("The value at \"{}\" holds nothing to list.", Inspector::joinPath(path)));
    }

    listProperties(watched, listing);
}

void TypeInspector::set(std::span<const std::string> path, std::string_view text) {
    dropEnded();
    if (Inspector::Root* root = path.empty() ? nullptr : findRoot(path.front())) {
        root->set(path.subspan(1), text);
        return;
    }

    if (!path.empty() && path.front() != kRoot) {
        requireScripts(path).set(path, text);
        return;
    }

    if (path.size() != 3) {
        throw std::invalid_argument(std::format("The inspector sets only a property of a watched object, such as \"{}.player.speed\".", kRoot));
    }

    Watched& watched = at(path[1]);
    const core::TypeDescriptor::Property& property = findInspected(watched, path[2]);
    if (!isEditable(property)) {
        throw std::invalid_argument(std::format("The property \"{}\" of \"{}\" cannot be edited in the inspector.", property.getName(), watched.name));
    }

    watched.type->write(watched.object, property, readText(property, text));
}

// Native objects have no pick tags, which only the draws of scripts carry, so the selection stays with the scripts.
bool TypeInspector::select(const Picking::Tag& tag) {
    return scripts != nullptr && scripts->select(tag);
}

void TypeInspector::clearSelection() {
    if (scripts != nullptr) {
        scripts->clearSelection();
    }
}

void TypeInspector::dropEnded() noexcept {
    std::erase_if(objects, [](const Watched& watched) { return watched.owner.isEnded(); });
    // clang-format off
    std::erase_if(roots, [](const std::shared_ptr<RootEntry>& entry) {
        if (!entry->owner.isEnded()) {
            return false;
        }

        entry->inspector = nullptr;
        return true;
    });
    // clang-format on
}

Inspector::Root* TypeInspector::findRoot(std::string_view name) const {
    const auto found = std::ranges::find_if(roots, [name](const std::shared_ptr<RootEntry>& entry) { return !entry->blocked && entry->name == name; });
    return found == roots.end() ? nullptr : (*found)->root.get();
}

TypeInspector::Watched& TypeInspector::at(std::string_view name) {
    const auto found = std::ranges::find(objects, name, &Watched::name);
    if (found == objects.end()) {
        throw std::invalid_argument(std::format("The inspector watches no object named \"{}\".", name));
    }

    return *found;
}

Inspector::Provider& TypeInspector::requireScripts(std::span<const std::string> path) const {
    if (scripts == nullptr) {
        throw std::invalid_argument(std::format("The inspector has no root \"{}\". Its root is \"{}\", since none of the code of the app runs as scripts.", path.front(), kRoot));
    }

    return *scripts;
}

// The roots of the scripts come first in their own order, the roots of plugins follow them in the order they were added, and the root of the watched objects comes last.
void TypeInspector::listRoots(std::span<const std::string> path, Inspector::Listing& listing) {
    if (scripts != nullptr) {
        scripts->list(path, listing);
    } else {
        listing.entries.clear();
    }

    listAddedRoots(listing);
    Inspector::Entry& root = listing.entries.emplace_back();
    root.key = kRoot;
    root.type = kRoot;
    root.editable = false;
    root.expandable = true;
    root.value.clear();
    if (objects.empty()) {
        root.value = "Empty";
    } else {
        appendNumber(root.value, objects.size());
        root.value += objects.size() == 1 ? " object" : " objects";
    }
}

// A root of a plugin takes the place of the root of the scripts with its name.
void TypeInspector::listAddedRoots(Inspector::Listing& listing) const {
    std::erase_if(listing.entries, [this](const Inspector::Entry& entry) { return findRoot(entry.key) != nullptr; });
    for (const std::shared_ptr<RootEntry>& added : roots) {
        if (added->blocked) {
            continue;
        }

        Inspector::Entry& entry = listing.entries.emplace_back();
        entry.key = added->name;
        entry.type = added->name;
        entry.editable = false;
        entry.expandable = true;
        entry.metadata.clear();
        entry.value.clear();
        added->root->summarize(entry.value);
    }
}

void TypeInspector::listObjects(Inspector::Listing& listing) const {
    const std::size_t count = std::min(objects.size(), Inspector::kMaxEntries);
    listing.entries.resize(count);
    for (std::size_t index = 0; index < count; ++index) {
        Inspector::Entry& entry = listing.entries[index];
        entry.key = objects[index].name;
        entry.type = objects[index].type->getName();
        entry.value.clear();
        entry.editable = false;
        entry.expandable = true;
        entry.metadata.clear();
    }
}

// The properties of the bases come with those of the type, and a property that the type does not mark with `inspect` stays out. They sort by name before they reach the entries, so each entry holds the same property in every listing and its texts keep their storage.
void TypeInspector::listProperties(const Watched& watched, Inspector::Listing& listing) {
    if (!watched.type->isValid(watched.object)) {
        throw std::invalid_argument(std::format("The object \"{}\" is no longer usable, so the inspector lists nothing of it.", watched.name));
    }

    listed.clear();
    for (const core::TypeDescriptor* type = watched.type; type != nullptr; type = type->getBase()) {
        for (const core::TypeDescriptor::Property& property : type->getProperties()) {
            if (property.getFlags().inspect && listed.size() < Inspector::kMaxEntries) {
                listed.push_back(&property);
            }
        }
    }

    std::ranges::sort(listed, {}, &core::TypeDescriptor::Property::getName);
    listing.entries.resize(listed.size());
    for (std::size_t index = 0; index < listed.size(); ++index) {
        const core::TypeDescriptor::Property& property = *listed[index];
        describe(property, watched.type->read(watched.object, property), listing.entries[index]);
        listing.entries[index].key = property.getName();
    }
}

const core::TypeDescriptor::Property& TypeInspector::findInspected(const Watched& watched, std::string_view name) {
    const core::TypeDescriptor::Property* property = watched.type->findProperty(name);
    if (property == nullptr || !property->getFlags().inspect) {
        throw std::invalid_argument(std::format("The object \"{}\" of the type \"{}\" shows no property \"{}\" in the inspector.", watched.name, watched.type->getName(), name));
    }

    return *property;
}

// A boolean takes the name that the inspector window shows as a check box, and an enum the name of its values.
void TypeInspector::describe(const core::TypeDescriptor::Property& property, const core::Variant& value, Inspector::Entry& entry) {
    if (property.isEnum()) {
        entry.type = "enum";
    } else if (property.getKind() == core::Variant::Kind::Bool) {
        entry.type = "boolean";
    } else {
        entry.type = core::EnumNames<core::Variant::Kind>::name(property.getKind());
    }

    describeValue(property, value, entry.value);
    entry.editable = isEditable(property);
    entry.expandable = false;
    describeMetadata(property, entry.metadata);
}

// The names of an enum are copied into the strings that the entry keeps, so listing the same property again allocates nothing.
void TypeInspector::describeMetadata(const core::TypeDescriptor::Property& property, Inspector::Metadata& metadata) {
    metadata.group.assign(property.getGroup());
    metadata.hint.assign(property.getHint());
    metadata.range = property.getRange();
    metadata.unit.assign(property.getUnit());
    std::size_t count = 0;
    for (std::string_view name = property.getEnumNameAt(0); !name.empty(); name = property.getEnumNameAt(++count)) {
        if (count == metadata.options.size()) {
            metadata.options.emplace_back();
        }

        metadata.options[count].assign(name);
    }

    metadata.options.resize(count);
}

void TypeInspector::describeValue(const core::TypeDescriptor::Property& property, const core::Variant& value, std::string& text) {
    text.clear();
    switch (value.getKind()) {
    case core::Variant::Kind::Null:
        text = "null";
        break;
    case core::Variant::Kind::Bool:
        text = value.getBool() ? "true" : "false";
        break;
    case core::Variant::Kind::Integer:
        if (property.isEnum()) {
            text = property.getEnumName(value.getInteger());
        } else {
            appendNumber(text, value.getInteger());
        }
        break;
    case core::Variant::Kind::Number:
        appendNumber(text, value.getNumber());
        break;
    case core::Variant::Kind::String:
        Inspector::appendText(text, value.getString(), Inspector::kMaxValueText);
        break;
    case core::Variant::Kind::Vec2:
        appendTuple(text, {value.getVec2().x, value.getVec2().y});
        break;
    case core::Variant::Kind::Vec3:
        appendTuple(text, {value.getVec3().x, value.getVec3().y, value.getVec3().z});
        break;
    case core::Variant::Kind::Vec4:
        appendTuple(text, {value.getVec4().x, value.getVec4().y, value.getVec4().z, value.getVec4().w});
        break;
    case core::Variant::Kind::Quat:
        appendTuple(text, {value.getQuat().x, value.getQuat().y, value.getQuat().z, value.getQuat().w});
        break;
    case core::Variant::Kind::Color:
        appendTuple(text, {value.getColor().r, value.getColor().g, value.getColor().b, value.getColor().a});
        break;
    case core::Variant::Kind::Object:
        text = "object";
        break;
    case core::Variant::Kind::List:
        text = "list (";
        appendNumber(text, static_cast<std::int64_t>(value.getList().size()));
        text += ')';
        break;
    case core::Variant::Kind::Map:
        text = "map (";
        appendNumber(text, static_cast<std::int64_t>(value.getKeys().size()));
        text += ')';
        break;
    }
}

// The text is read as the kind of the property: `true` or `false`, a whole number, a number, the name of a value of an enum or the text itself.
core::Variant TypeInspector::readText(const core::TypeDescriptor::Property& property, std::string_view text) {
    const char* last = text.data() + text.size();
    switch (property.getKind()) {
    case core::Variant::Kind::Bool:
        if (text != "true" && text != "false") {
            throw std::invalid_argument(std::format("The property \"{}\" takes \"true\" or \"false\", not \"{}\".", property.getName(), text));
        }

        return core::Variant::fromBool(text == "true");
    case core::Variant::Kind::Integer: {
        if (property.isEnum()) {
            return core::Variant::fromString(std::string(text));
        }

        std::int64_t value = 0;
        const auto [end, error] = std::from_chars(text.data(), last, value);
        if (error != std::errc{} || end != last) {
            throw std::invalid_argument(std::format("The property \"{}\" takes a whole number, not \"{}\".", property.getName(), text));
        }

        return core::Variant::fromInteger(value);
    }
    case core::Variant::Kind::Number: {
        double value = 0.0;
        const auto [end, error] = fast_float::from_chars(text.data(), last, value);
        if (error != std::errc{} || end != last || !std::isfinite(value)) {
            throw std::invalid_argument(std::format("The property \"{}\" takes a number, not \"{}\".", property.getName(), text));
        }

        return core::Variant::fromNumber(value);
    }
    default:
        return core::Variant::fromString(std::string(text));
    }
}

bool TypeInspector::isEditable(const core::TypeDescriptor::Property& property) noexcept {
    if (property.isReadOnly()) {
        return false;
    }

    const core::Variant::Kind kind = property.getKind();
    return kind == core::Variant::Kind::Bool || kind == core::Variant::Kind::Integer || kind == core::Variant::Kind::Number || kind == core::Variant::Kind::String;
}

} // namespace haylen::debug
