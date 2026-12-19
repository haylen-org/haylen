#include "haylen/port/Process.hpp"

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "core/kernel/ServiceRegistry.hpp"
#include "platform/CrashReportsService.hpp"
#include "platform/Process.hpp"
#include "platform/RuntimePlugin.hpp"

namespace haylen::port {

// A port starts its process in the order of every platform, so it checks the processor and reports native crashes too, through the handlers of its system interface.
void Process::start(Runtime runtime) {
    // clang-format off
    const platform::Process::Runtime process{
        .name = "port",
        .provide = [&runtime](platform::RuntimePlugin& plugin) {
            platform::CrashReportsService::install(plugin);
            for (Provision& provision : runtime.provisions) {
                plugin.provide(std::move(provision));
            }
        },
        .openBundledPackage = std::move(runtime.openBundledPackage),
    };
    // clang-format on
    if (const std::optional<std::string_view> missing = platform::Process::start(process)) {
        throw std::runtime_error(std::string(*missing));
    }
}

HaylenObject Process::findService(std::string_view name) {
    return platform::Process::getCurrent().getKernel().getServices().find(name).value_or(HaylenObject{});
}

} // namespace haylen::port
