#include "support/EventLog.hpp"

#include <format>
#include <stdexcept>

#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::test {

EventLog::EventLog(core::Engine& engine, std::vector<std::string>& lines, std::initializer_list<std::string_view> names) {
    for (const std::string_view name : names) {
        const core::TypeDescriptor* type = engine.getTypes().findEvent(name);
        if (type == nullptr) {
            throw std::invalid_argument(std::format("The engine has no event named \"{}\".", name));
        }

        // clang-format off
        connections.add(engine.getEvents().on(*type, [&lines](core::EventBus::Event& event) {
            const core::Json fields = describe(event.getType(), event.getValue());
            const std::string& eventName = event.getType().getEventName();
            lines.push_back(fields.empty() ? eventName : eventName + " " + fields.dump());
        }));
        // clang-format on
    }
}

core::Json EventLog::describe(const core::TypeDescriptor& type, const void* value) {
    core::Json fields = core::Json::object();
    for (const core::TypeDescriptor* level = &type; level != nullptr; level = level->getBase()) {
        for (const core::TypeDescriptor::Property& property : level->getProperties()) {
            const core::Variant field = type.read(value, property);
            switch (field.getKind()) {
            case core::Variant::Kind::Boolean:
                fields[property.getName()] = field.getBool();
                break;
            case core::Variant::Kind::Integer:
                if (property.isEnum()) {
                    fields[property.getName()] = std::string(property.getEnumName(field.getInteger()));
                } else {
                    fields[property.getName()] = field.getInteger();
                }

                break;
            case core::Variant::Kind::Number:
                fields[property.getName()] = field.getNumber();
                break;
            case core::Variant::Kind::String:
                fields[property.getName()] = field.getString();
                break;
            default:
                break;
            }
        }
    }

    return fields;
}

} // namespace haylen::test
