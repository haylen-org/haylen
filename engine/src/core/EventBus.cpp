#include "haylen/core/EventBus.hpp"

#include <algorithm>
#include <format>
#include <stdexcept>

namespace haylen::core {

EventBus::EventBus(const TypeRegistry& registry, FrameQueue& frameQueue) : types(registry), queue(frameQueue), state(std::make_shared<State>()) {}

EventBus::~EventBus() {
    clear();
}

bool EventBus::State::deliver(const TypeDescriptor& type, const void* value, std::string_view channel) {
    Listeners* found = find(type);
    if (found == nullptr) {
        return false;
    }

    ++heard;
    return run(*found, type, value, channel);
}

EventBus::Listeners* EventBus::State::find(const TypeDescriptor& type) const noexcept {
    Listeners* found = type.getId() < listeners.size() ? listeners[type.getId()].get() : nullptr;
    return found == nullptr || found->empty() ? nullptr : found;
}

// An event of the engine, a plugin or the app in C++ or through the contract is a fact, which reaches every listener even when one of them fails. An event that a script declared runs its listeners as the script calls them, so a failure stops the emit and reaches the script.
bool EventBus::State::run(Listeners& found, const TypeDescriptor& type, const void* value, std::string_view channel) {
    Event event(type, channel, value);
    if (type.getOrigin() == TypeDescriptor::Origin::Native) {
        found.emitToAll(event);
    } else {
        found.emit(event);
    }

    return event.isConsumed();
}

void EventBus::requireListener(bool present) {
    if (!present) {
        throw std::invalid_argument("An event listener needs a function.");
    }
}

void EventBus::requireEvent(const TypeDescriptor& type) {
    if (type.getCategory() != TypeDescriptor::Category::Event) {
        throw std::invalid_argument(std::format("The type \"{}\" is not an event.", type.getName()));
    }
}

Connection EventBus::on(const TypeDescriptor& type, Handler handler) {
    return on(type, std::move(handler), Options{});
}

// A once listener disconnects itself after the first event that reaches it, since events of other channels or rejected by the filter do not count. The slot holds its own connection, which only refers back to the slot weakly. A rejected listener leaves no event type behind, so the topics list only events that had listeners.
Connection EventBus::on(const TypeDescriptor& type, Handler handler, Options options) {
    requireListener(static_cast<bool>(handler));
    requireEvent(type);
    if (type.getId() >= state->listeners.size()) {
        state->listeners.resize(type.getId() + 1);
    }

    std::unique_ptr<Listeners>& listeners = state->listeners[type.getId()];
    if (!listeners) {
        listeners = std::make_unique<Listeners>();
    }

    auto connection = std::make_shared<Connection>();
    // clang-format off
    *connection = listeners->connect([handler = std::move(handler), channel = std::move(options.channel), filter = std::move(options.filter), once = options.once, connection](Event& event) {
        if (event.isConsumed() || (!channel.empty() && channel != event.getChannel()) || (filter && !filter(event))) {
            return;
        }

        if (once) {
            connection->disconnect();
        }

        handler(event);
    }, {.priority = options.priority, .owner = std::move(options.owner)});
    // clang-format on

    return *connection;
}

bool EventBus::emit(const TypeDescriptor& type, const void* value, std::string_view channel) {
    return state->deliver(type, value, channel);
}

bool EventBus::ask(const TypeDescriptor& type, const void* value) {
    Listeners* found = state->find(type);
    return found != nullptr && State::run(*found, type, value, {});
}

void EventBus::clear() noexcept {
    for (const std::unique_ptr<Listeners>& listeners : state->listeners) {
        if (listeners) {
            listeners->clear();
        }
    }
}

void EventBus::readTopics(std::vector<Topic>& topics) const {
    const auto count = std::ranges::count_if(state->listeners, [](const std::unique_ptr<Listeners>& listeners) { return listeners != nullptr; });
    topics.resize(static_cast<std::size_t>(count));
    std::size_t index = 0;
    for (std::size_t id = 0; id < state->listeners.size(); ++id) {
        const Listeners* listeners = state->listeners[id].get();
        if (listeners == nullptr) {
            continue;
        }

        Topic& topic = topics[index++];
        topic.name = types.at(static_cast<TypeDescriptor::Id>(id)).getEventName();
        topic.listeners = listeners->size();
        topic.emissions = listeners->getEmissionCount();
        topic.stale = listeners->getStaleCount();
    }
}

} // namespace haylen::core
