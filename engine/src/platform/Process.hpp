#pragma once

#include <functional>
#include <optional>
#include <string_view>
#include <vector>

#include "haylen/port/Services.hpp"
#include "platform/EmbeddingService.hpp"
#include "platform/EventQueueService.hpp"
#include "platform/NativeRepliesService.hpp"
#include "platform/RuntimePlugin.hpp"
#include "platform/SystemStateService.hpp"

namespace haylen::platform {

// The start of every process that plays apps, which the entry file of each platform folder and every port run first, in one order: the check of the instructions of the processor, the plugin of the runtime with the services of the capabilities it has, such as the reports of native crashes, and the services of the platform. The platform runtime then prepares what it needs before the plugins of the process, and runs the launch phases at the points of its platform.
class Process final {
  public:
    // What the entry file tells of its runtime: the name of its plugin `haylen.platform.<name>`, the functions that add the services of its capabilities to that plugin before the services of the platform exist, and the function that creates the services of its platform, whose provisions the plugin provides too.
    struct Runtime {
        std::string_view name;
        std::vector<void (*)(RuntimePlugin& runtime)> capabilities;
        std::function<port::Services()> createServices;
    };

    // Starts the process once the processor passed its check, and hands the plugin of the runtime to the plugins of the process, which the first launch phase starts. Returns the sentence that names the instructions that the processor lacks, which the entry shows the person the way its platform shows a failure before any window, and then ends the process with the status 1. Throws `std::invalid_argument` as `port::Player::installServices` describes.
    [[nodiscard]] static std::optional<std::string_view> start(const Runtime& runtime);

    // What the system of the process reported, which the plugin of the runtime provides as `haylen.platform.SystemState` and which the runtime reports into from any thread, from before the plugins of the process start until the process ends.
    [[nodiscard]] static SystemStateService& getSystemState() noexcept;

    // The events that a runtime posts through the contract, which the plugin of the runtime provides as `haylen.platform.EventQueue`.
    [[nodiscard]] static EventQueueService& getEventQueue() noexcept;

    // The player of the process as `haylen.core.Embedding`, which the kernel provides from the start of the process, before the plugins of the process start, so a runtime launches them through it.
    [[nodiscard]] static EmbeddingService& getEmbedding() noexcept;

    // What the native parts of plugins of a port answer, which the plugin of the runtime provides as `haylen.platform.NativeReplies`.
    [[nodiscard]] static NativeRepliesService& getNativeReplies() noexcept;
};

} // namespace haylen::platform
