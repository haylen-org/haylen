#include "platform/Process.hpp"

#include <memory>
#include <utility>

#include "core/kernel/ServiceRegistry.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/core/Kernel.hpp"
#include "platform/Player.hpp"
#include "platform/ProcessorCheck.hpp"
#include "platform/Services.hpp"

namespace haylen::platform {

// The capabilities come before the services, so the native parts of plugins that the services load find them, such as the handlers of native crashes that a crash reporter of a plugin hands every crash on to.
std::optional<std::string_view> Process::start(const Runtime& runtime) {
    if (const char* missing = ProcessorCheck::describeMissing(ProcessorCheck::readFeatures())) {
        return missing;
    }

    auto plugin = std::make_unique<RuntimePlugin>(runtime.name);
    plugin->provide(getSystemState());
    plugin->provide(getEventQueue());
    plugin->provide(getNativeReplies());
    for (void (*add)(RuntimePlugin&) : runtime.capabilities) {
        add(*plugin);
    }

    // The services are checked whole before the runtime plugin takes their provisions.
    Services::install(runtime.createServices());
    for (port::Provision& provision : Services::takeProvisions()) {
        plugin->provide(std::move(provision));
    }

    Player::setRuntime(std::move(plugin));
    Player::getKernel().getServices().set(core::EmbeddingClient::kName, getEmbedding().getObject());
    return std::nullopt;
}

// Other threads may report until the process ends, so the state is never destroyed.
SystemStateService& Process::getSystemState() noexcept {
    static SystemStateService& state = *new SystemStateService();
    return state;
}

// Other threads may post events until the process ends, so the queue is never destroyed.
EventQueueService& Process::getEventQueue() noexcept {
    static EventQueueService& queue = *new EventQueueService();
    return queue;
}

// The kernel holds the embedding until the process ends, so it is never destroyed.
EmbeddingService& Process::getEmbedding() noexcept {
    static EmbeddingService& embedding = *new EmbeddingService();
    return embedding;
}

// The native parts of plugins may answer until the process ends, so the replies are never destroyed.
NativeRepliesService& Process::getNativeReplies() noexcept {
    static NativeRepliesService& replies = *new NativeRepliesService();
    return replies;
}

} // namespace haylen::platform
