#include "haylen/port/Process.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "core/kernel/ServiceRegistry.hpp"
#include "haylen/core/EmbeddingClient.hpp"
#include "haylen/platform/CrashReportsClient.hpp"
#include "runtime/CrashReportsService.hpp"
#include "runtime/Process.hpp"
#include "runtime/RuntimePlugin.hpp"

namespace haylen::port {

// A port starts its process in the order of every platform, so it checks the processor and reports native crashes too, through the handlers of its system interface unless it brings a service of its own for them.
void Process::start(Runtime runtime) {
    // clang-format off
    const platform::Process::Runtime process{
        .name = "port",
        .provide = [&runtime](platform::RuntimePlugin& plugin) {
            // A port that reports native crashes itself installs its own handlers, so the ones of the engine stay out.
            const bool reportsCrashes = std::ranges::any_of(runtime.provisions, [](const Provision& provision) { return provision.service == platform::CrashReportsClient::kName; });
            if (!reportsCrashes) {
                platform::CrashReportsService::install(plugin);
            }

            for (Provision& provision : runtime.provisions) {
                if (provision.service == core::EmbeddingClient::kName || plugin.provides(provision.service)) {
                    throw std::invalid_argument(std::format("The runtime of the port provides the service \"{}\", which the engine provides or which stands in \"provisions\" twice. Provide each service once, and find those of the engine by their names once the process started.", provision.service));
                }

                plugin.provide(std::move(provision));
            }
        },
        .openBundledPackage = std::move(runtime.openBundledPackage),
        .openNotices = std::move(runtime.openNotices),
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
