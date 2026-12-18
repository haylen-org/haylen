#include "platform/Process.hpp"

#include <memory>
#include <stdexcept>
#include <utility>

#include "core/kernel/ServiceRegistry.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "platform/Player.hpp"
#include "platform/ProcessorCheck.hpp"

namespace haylen::platform {

Process* Process::current = nullptr;

// The capabilities come before the services, so the native parts of plugins that the services load find them, such as the handlers of native crashes that a crash reporter of a plugin hands every crash on to. The services are checked whole before the runtime plugin takes their provisions.
Process::Process(const Runtime& value) : applications(value.createApplication), processPlugins(value.configureProcess) {
    if (current != nullptr) {
        throw std::logic_error("A process of the player runs already. Start one process at a time.");
    }

    auto plugin = std::make_unique<RuntimePlugin>(value.name);
    plugin->provide(systemState);
    plugin->provide(eventQueue);
    plugin->provide(nativeReplies);
    for (void (*add)(RuntimePlugin&) : value.capabilities) {
        add(*plugin);
    }

    services.install(value.createServices());
    for (port::Provision& provision : services.takeProvisions()) {
        plugin->provide(std::move(provision));
    }

    runtimePlugin = std::move(plugin);
    kernel.getServices().set(core::EmbeddingClient::kName, embedding.getObject());
    current = this;
}

// The player ends before the plugins of the process stop, since its app stands on them.
Process::~Process() {
    if (player != nullptr) {
        Player::cleanup();
    }

    kernel.shutdown();
    current = nullptr;
}

// Other threads may report into the process until it exits, so the process of an executable is never destroyed.
std::optional<std::string_view> Process::start(const Runtime& runtime) {
    if (const char* missing = ProcessorCheck::describeMissing(ProcessorCheck::readFeatures())) {
        return missing;
    }

    (void)*new Process(runtime);
    return std::nullopt;
}

Process& Process::getCurrent() {
    if (current == nullptr) {
        throw std::logic_error("No process of the player runs. Start the process before its runtime reaches it.");
    }

    return *current;
}

void Process::setPlayer(std::unique_ptr<Player> value) noexcept {
    player = std::move(value);
}

void Process::postEvent(Event event) {
    const std::scoped_lock lock(postedMutex);
    posted.push_back(std::move(event));
}

void Process::postBack() {
    const std::scoped_lock lock(postedMutex);
    ++backPresses;
}

std::vector<Event> Process::takePostedEvents() {
    const std::scoped_lock lock(postedMutex);
    return std::exchange(posted, {});
}

int Process::takeBackPresses() {
    const std::scoped_lock lock(postedMutex);
    return std::exchange(backPresses, 0);
}

} // namespace haylen::platform
