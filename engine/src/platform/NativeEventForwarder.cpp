#include "platform/NativeEventForwarder.hpp"

#include <algorithm>
#include <utility>
#include <vector>

#include "core/VariantJson.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::platform {

// The listeners that came before the engine are heard at once, and a change of the listeners reaches the engine at the end of its frame.
NativeEventForwarder::NativeEventForwarder(NativeEvents& source, core::EventBus& eventBus, const core::TypeRegistry& registry, core::FrameQueue& frameQueue, NativeCallsClient nativeCalls) : names(source), bus(eventBus), types(registry), queue(frameQueue), calls(nativeCalls) {
    // clang-format off
    started = core::ScopedConnection(bus.on<core::Engine::AppStarted>([this](const core::Engine::AppStarted&, core::EventBus::Event&) {
        appStarted = true;
        follow();
    }));
    names.attach([this, alive = lifetime.getLifetime()] {
        queue.post([this, alive] {
            if (!alive.isEnded()) {
                follow();
            }
        });
    });
    // clang-format on
    follow();
}

NativeEventForwarder::~NativeEventForwarder() {
    names.detach();
}

void NativeEventForwarder::follow() {
    const std::vector<std::string> wanted = names.getNames();
    std::erase_if(heard, [&wanted](const auto& entry) { return std::ranges::find(wanted, entry.first) == wanted.end(); });

    for (const std::string& name : wanted) {
        if (heard.contains(name)) {
            continue;
        }

        const core::TypeDescriptor* type = types.findEvent(name);
        if (type == nullptr) {
            if (appStarted && unknown.insert(name).second) {
                core::Log::warning("A native part of a plugin listens to \"{}\", which no event of the engine or of its plugins is named, so the listener never hears anything.", name);
            }

            continue;
        }

        heard.emplace(name, core::ScopedConnection(bus.on(*type, [this, name](core::EventBus::Event& event) { deliver(name, event); })));
    }
}

// Texts of scripts may hold bytes that are not UTF-8, which reach the platform replaced.
void NativeEventForwarder::deliver(const std::string& name, const core::EventBus::Event& event) const {
    const core::Json payload = encodeFields(event.getType(), event.getValue());
    calls.deliver(name, payload.dump(-1, ' ', false, core::Json::error_handler_t::replace));
}

core::Json NativeEventForwarder::encodeFields(const core::TypeDescriptor& type, const void* object) const {
    core::Json fields = core::Json::object();
    for (const core::TypeDescriptor* level = &type; level != nullptr; level = level->getBase()) {
        for (const core::TypeDescriptor::Property& property : level->getProperties()) {
            const core::Variant value = type.read(object, property);
            if (value.isNil()) {
                continue;
            }

            if (property.isEnum()) {
                fields[property.getName()] = property.getEnumName(value.getInteger());
            } else {
                fields[property.getName()] = encode(value);
            }
        }
    }

    return fields;
}

// An object of a registered type is the object of its fields, whose enums are their names, and an object of another type, which no tool reads, is null.
core::Json NativeEventForwarder::encode(const core::Variant& value) const {
    switch (value.getKind()) {
    case core::Variant::Kind::Object: {
        const core::Variant::Object object = value.getObject();
        const core::TypeDescriptor* type = object.pointer != nullptr && object.type != nullptr ? types.find(*object.type) : nullptr;
        return type != nullptr ? encodeFields(*type, object.pointer) : core::Json(nullptr);
    }
    case core::Variant::Kind::List: {
        core::Json items = core::Json::array();
        for (const core::Variant& item : value.getList()) {
            items.push_back(encode(item));
        }

        return items;
    }
    case core::Variant::Kind::Map: {
        core::Json entries = core::Json::object();
        const std::span<const std::string> keys = value.getKeys();
        const std::span<const core::Variant> values = value.getValues();
        for (std::size_t index = 0; index < keys.size(); ++index) {
            entries[keys[index]] = encode(values[index]);
        }

        return entries;
    }
    default:
        return core::VariantJson::toJson(value);
    }
}

} // namespace haylen::platform
