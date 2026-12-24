#include "platform/HostAppService.hpp"

#include <format>
#include <string>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/platform/EmbeddedHostPlugin.hpp"
#include "platform/ContractJson.hpp"

namespace haylen::platform {

HostAppService::HostAppService(EmbeddedHostPlugin& owner) : host(owner), listeners([](const std::shared_ptr<Listener>& listener) { listener->connection.disconnect(); }) {}

void HostAppService::start(core::LifetimesService& owners) noexcept {
    lifetimes = &owners;
}

void HostAppService::stop() {
    listeners.clear();
}

void HostAppService::send(std::string_view name, std::string_view data) {
    host.send(name, ContractJson::parse(data, "The data of a message to the app around this one"));
}

HaylenHandle HostAppService::listen(HaylenCallback listener, HaylenOwner owner) {
    const auto entry = std::make_shared<Listener>();
    entry->callback = core::ContractCallback(listener);
    const core::Lifetime lifetime = lifetimes->toLifetime(owner);

    // clang-format off
    entry->connection = host.messageReceived.connect([heard = std::weak_ptr<Listener>(entry)](std::string_view name, const core::Json& data) {
        // The listener may remove itself while it runs.
        if (const std::shared_ptr<Listener> hearing = heard.lock()) {
            const std::string text = data.dump();
            hearing->callback.invoke(HostAppClient::Message::toC({.name = name, .data = text}).header);
        }
    });
    // clang-format on

    return listeners.add(entry, lifetime);
}

void HostAppService::removeListener(HaylenHandle listener) {
    listeners.remove(listener, std::format("The listener {} to the app around this one", listener));
}

} // namespace haylen::platform
