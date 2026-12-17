#include "platform/Process.hpp"

#include "platform/CrashGuard.hpp"
#include "platform/ProcessorCheck.hpp"
#include "platform/Services.hpp"

namespace haylen::platform {

// The crash handlers come before the services, so the native parts of plugins that the services load find them and hand every crash on to them.
std::optional<std::string_view> Process::start(const std::function<port::Services()>& createServices) {
    if (const char* missing = ProcessorCheck::describeMissing(ProcessorCheck::readFeatures())) {
        return missing;
    }

    CrashGuard::install();
    Services::install(createServices());
    return std::nullopt;
}

} // namespace haylen::platform
