#include "platform/Process.hpp"

#include <memory>
#include <utility>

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
    for (void (*add)(RuntimePlugin&) : runtime.capabilities) {
        add(*plugin);
    }

    port::Services services = runtime.createServices();
    for (port::Provision& provision : services.provisions) {
        plugin->provide(std::move(provision));
    }

    services.provisions.clear();
    Services::install(std::move(services));
    Player::setRuntime(std::move(plugin));
    return std::nullopt;
}

} // namespace haylen::platform
