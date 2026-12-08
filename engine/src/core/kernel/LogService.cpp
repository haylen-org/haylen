#include "core/kernel/LogService.hpp"

#include <format>
#include <string_view>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::core {

LogService::~LogService() {
    std::unordered_map<std::uint64_t, std::shared_ptr<ContractCallback>> remaining;
    {
        const std::scoped_lock lock(mutex);
        remaining = std::exchange(sinks, {});
    }

    for (const auto& [listener, sink] : remaining) {
        Log::removeListener(listener);
    }
}

void LogService::write(const LogClient::Record& record) {
    const auto* context = ContractChain::find<HaylenCoreLogContext>(record.next, HAYLEN_CORE_LOG_CONTEXT_TYPE);
    const auto level = static_cast<Log::Level>(record.level);
    if (context == nullptr) {
        Log::write(level, record.message);
        return;
    }

    Log::write(level, std::format("[{}] {}", ContractValues::fromC(context->plugin), record.message));
}

// The log hands its lines to the sinks on the thread that writes them, so a sink leaves the log before its callback is released.
void LogService::addSink(HaylenCallback sink, const LogClient::SinkOptions& options) {
    auto held = std::make_shared<ContractCallback>(sink);
    // clang-format off
    const std::uint64_t listener = Log::addListener([this, held](Log::Level level, std::string_view line) {
        const LogClient::Record record{.level = static_cast<LogClient::Level>(level), .message = line, .next = nullptr};
        const HaylenCoreLogRecord form = LogClient::Record::toC(record);
        try {
            held->invoke(form.header);
        } catch (...) {
            report(std::current_exception());
        }
    });
    // clang-format on

    {
        const std::scoped_lock lock(mutex);
        sinks.emplace(listener, std::move(held));
    }

    try {
        lifetimes.onEnd(options.owner, [this, listener] { removeSink(listener); });
    } catch (...) {
        removeSink(listener);
        throw;
    }
}

void LogService::removeSink(std::uint64_t listener) noexcept {
    Log::removeListener(listener);
    std::shared_ptr<ContractCallback> removed;
    {
        const std::scoped_lock lock(mutex);
        const auto found = sinks.find(listener);
        if (found == sinks.end()) {
            return;
        }

        removed = std::move(found->second);
        sinks.erase(found);
    }

    removed->release();
}

} // namespace haylen::core
