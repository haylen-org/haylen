#include "haylen/2d/tiled/PropertyTypes2D.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <utility>

#include "2d/tiled/MapParser2D.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/io/Path.hpp"

namespace haylen::tiled {

PropertyTypes2D PropertyTypes2D::parse(const core::Json& project, std::string_view file) {
    const core::JsonReader source(project, io::Path::normalizeAsset(file));
    source.requireObject();

    PropertyTypes2D result;
    for (const core::JsonReader& entry : MapParser2D::listItems(source, "propertyTypes")) {
        if (entry.at("type").readText() != "class") {
            continue;
        }

        Class type{.name = readName(entry)};
        for (const core::JsonReader& member : MapParser2D::listItems(entry, "members")) {
            const std::optional<core::JsonReader> value = member.find("value");
            type.members.push_back({.name = readName(member), .type = member.readText("type", "string"), .propertyType = member.readText("propertyType", ""), .value = value ? value->getValue() : core::Json()});
        }

        result.classes.push_back(std::move(type));
    }

    return result;
}

std::string PropertyTypes2D::readName(const core::JsonReader& owner) {
    const core::JsonReader name = owner.at("name");
    std::string text = name.readText();
    if (text.empty()) {
        name.fail("a name");
    }

    return text;
}

const PropertyTypes2D::Class* PropertyTypes2D::findClass(std::string_view name) const noexcept {
    const auto found = std::ranges::find(classes, name, &Class::name);
    return found != classes.end() ? &*found : nullptr;
}

Properties2D PropertyTypes2D::complete(const Properties2D& properties, std::string_view className) const {
    std::vector<Property2D> items = properties.getItems();
    for (Property2D& property : items) {
        if (property.type == "class") {
            property.value = completeValue(property.propertyType, std::move(property.value), 0);
        } else if (property.type == "list") {
            property.value = completeItems(std::move(property.value), 0);
        }
    }

    if (const Class* type = findClass(className)) {
        for (const Member& member : type->members) {
            if (std::ranges::none_of(items, [&member](const Property2D& property) { return property.name == member.name; })) {
                items.push_back({.name = member.name, .type = member.type, .propertyType = member.propertyType, .value = member.type == "class" ? completeValue(member.propertyType, member.value, 0) : member.value});
            }
        }
    }

    return Properties2D(std::move(items));
}

// The items of a list name their own type, so class items complete like class values, and lists nested in lists complete their items too.
core::Json PropertyTypes2D::completeItems(core::Json items, int depth) const {
    if (!items.is_array() || depth >= kMaxDepth) {
        return items;
    }

    for (core::Json& item : items) {
        const std::string type = item.value("type", std::string("string"));
        if (type == "class") {
            item["value"] = completeValue(item.value("propertytype", std::string{}), item.value("value", core::Json()), depth + 1);
        } else if (type == "list") {
            item["value"] = completeItems(item.value("value", core::Json()), depth + 1);
        }
    }

    return items;
}

// A member that is a class holds its own members, so the value completes level by level until no class is left, which a class that holds itself never reaches.
core::Json PropertyTypes2D::completeValue(std::string_view className, core::Json value, int depth) const {
    const Class* type = findClass(className);
    if (type == nullptr) {
        return value;
    }

    if (depth >= kMaxDepth) {
        throw std::invalid_argument("The class \"" + type->name + "\" of the Tiled project holds itself.");
    }

    if (!value.is_object()) {
        value = core::Json::object();
    }

    for (const Member& member : type->members) {
        if (!value.contains(member.name)) {
            value[member.name] = member.type == "class" ? completeValue(member.propertyType, member.value, depth + 1) : member.value;
        } else if (member.type == "class") {
            value[member.name] = completeValue(member.propertyType, std::move(value[member.name]), depth + 1);
        }
    }

    return value;
}

} // namespace haylen::tiled
