#include "haylen/core/PropertyTrack.hpp"
#include "haylen/core/SimilarName.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>
#include <utility>

namespace haylen::core {

PropertyTrack::PropertyTrack(Lifetime owner, std::vector<std::string> names, Getter read, Setter write, TweenProperty value) : target(std::move(owner)), fields(std::move(names)), getter(std::move(read)), setter(std::move(write)), property(std::move(value)) {
    if (!getter || !setter) {
        throw std::invalid_argument("A property track needs a getter and a setter.");
    }

    if (!target.hasOwner()) {
        throw std::invalid_argument("A property track needs the lifetime of its target.");
    }
}

std::unique_ptr<PropertyTrack> PropertyTrack::forProperty(const TypeDescriptor& type, void* object, std::string_view name, Lifetime owner, TweenProperty value) {
    Access access = accessProperty(type, object, name);
    return std::make_unique<PropertyTrack>(std::move(owner), std::vector<std::string>{std::string(name)}, std::move(access.read), std::move(access.write), std::move(value));
}

PropertyTrack::Access PropertyTrack::accessProperty(const TypeDescriptor& type, void* object, std::string_view name) {
    const TypeDescriptor::Property* property = type.findProperty(name);
    if (property == nullptr || !property->getFlags().animate) {
        throw std::invalid_argument(std::format("The type \"{}\" has no property \"{}\" that tweens animate. Mark a property with \"animate\" when its type registers.{}", type.getName(), name, SimilarName::ask(name, type.getProperties(), [](const TypeDescriptor::Property& known) { return known.getFlags().animate ? std::string_view(known.getName()) : std::string_view(); })));
    }

    Access access;
    access.read = [&type, object, property] { return type.read(object, *property); };
    // clang-format off
    access.write = [&type, object, property](const Variant& current) {
        if (!type.isValid(object)) {
            return false;
        }

        type.write(object, *property, current);
        return true;
    };
    // clang-format on
    return access;
}

void PropertyTrack::begin() {
    property.begin(getter());
}

void PropertyTrack::render(float progress, int loops) {
    if (!released) {
        reachable = setter(property.evaluate(progress, loops));
    }
}

bool PropertyTrack::isAlive() const {
    return reachable && !target.isEnded();
}

float PropertyTrack::getDistance() const {
    return property.getDistance();
}

std::vector<std::string> PropertyTrack::getFields() const {
    if (released) {
        return {};
    }

    return fields;
}

bool PropertyTrack::release(std::string_view name) {
    if (std::find(fields.begin(), fields.end(), name) != fields.end()) {
        released = true;
    }

    return !released;
}

} // namespace haylen::core
