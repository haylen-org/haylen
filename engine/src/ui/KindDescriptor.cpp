#include "haylen/ui/KindDescriptor.hpp"

#include <utility>

#include "haylen/ui/PropertyReader.hpp"

namespace haylen::ui {

KindDescriptor::Property::Property(std::string propertyName, Options propertyOptions, Reader propertyReader, Writer propertyWriter, const void* propertyContext) : name(std::move(propertyName)), options(std::move(propertyOptions)), readValue(propertyReader), writeValue(propertyWriter), context(propertyContext) {}

KindDescriptor::KindDescriptor(std::string kindName, const KindDescriptor* baseKind) : name(std::move(kindName)), base(baseKind) {}

const KindDescriptor::Property* KindDescriptor::findProperty(std::string_view propertyName) const noexcept {
    for (const KindDescriptor* level = this; level != nullptr; level = level->base) {
        for (const Property& property : level->properties) {
            if (property.getName() == propertyName) {
                return &property;
            }
        }
    }

    return nullptr;
}

void KindDescriptor::read(PropertyReader& reader, Component& component) const {
    if (base != nullptr) {
        base->read(reader, component);
    }

    for (const Property& property : properties) {
        property.read(reader, component);
    }
}

core::Json KindDescriptor::write(const Component& component) const {
    core::Json values = base != nullptr ? base->write(component) : core::Json::object();
    for (const Property& property : properties) {
        property.write(component, values);
    }

    return values;
}

void KindDescriptor::writePlayerValues(const Component& component, core::Json& values) const {
    for (const KindDescriptor* level = this; level != nullptr; level = level->base) {
        for (const Property& property : level->properties) {
            if (property.getOptions().player) {
                property.write(component, values);
            }
        }
    }
}

} // namespace haylen::ui
