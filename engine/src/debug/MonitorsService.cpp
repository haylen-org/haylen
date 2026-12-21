#include "debug/MonitorsService.hpp"

#include <format>
#include <optional>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/debug/DebugPlugin.hpp"

namespace haylen::debug {

HaylenHandle MonitorsService::add(std::string_view name, MonitorClient monitor, HaylenOwner owner) {
    if (name.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A monitor of the debug statistics needs a name, such as \"enemies\".");
    }

    if (!monitor.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The monitor \"{}\" of the debug statistics needs the object that samples it.", name));
    }

    // clang-format off
    core::Connection connection = plugin.addMonitor(std::string(name), [monitor]() -> std::optional<double> {
        return monitor.sample();
    }, engine->getKernel().getLifetimes().toLifetime(owner));
    // clang-format on

    return handles.add(std::move(connection));
}

void MonitorsService::remove(HaylenHandle monitor) {
    handles.remove(monitor, std::format("The monitor {} of the debug statistics", monitor));
}

} // namespace haylen::debug
