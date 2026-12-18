#include "haylen/port/Process.hpp"

#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "core/kernel/ServiceRegistry.hpp"
#include "platform/CrashReportsService.hpp"
#include "platform/Player.hpp"
#include "platform/Process.hpp"

namespace haylen::port {

// A port starts its process in the order of every platform, so it checks the processor and reports native crashes too, through the handlers of its system interface.
void Process::start(Services services) {
    const platform::Process::Runtime runtime{.name = "port", .capabilities = {&platform::CrashReportsService::install}, .createServices = [&services] { return std::move(services); }};
    if (const std::optional<std::string_view> missing = platform::Process::start(runtime)) {
        throw std::runtime_error(std::string(*missing));
    }
}

HaylenObject Process::findService(std::string_view name) {
    return platform::Player::getKernel().getServices().find(name).value_or(HaylenObject{});
}

} // namespace haylen::port
