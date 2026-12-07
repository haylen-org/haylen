#include "core/kernel/LogService.hpp"

#include "haylen/core/Log.hpp"

namespace haylen::core {

// A record that does not fit in memory cannot reach the log, and a function of the log without errors drops it.
void LogService::write(const LogClient::Record& record) noexcept {
    try {
        Log::write(static_cast<Log::Level>(record.level), record.message);
    } catch (...) {
        return;
    }
}

} // namespace haylen::core
