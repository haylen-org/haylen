#include "core/kernel/LogService.hpp"

#include <format>
#include <string_view>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::core {

LogService::~LogService() {
    std::unordered_map<std::uint64_t, Sink> remaining;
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
    if (!held->isPresent()) {
        throw ContractError(HAYLEN_RESULT_INVALID, "A sink of the log needs a callback.");
    }

    const Lifetime owner = lifetimes.toLifetime(options.owner);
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
        sinks.emplace(listener, Sink{.callback = std::move(held)});
    }

    // An owner that ended meanwhile already removed the sink.
    ScopedConnection ending(owner.onEnd([this, listener] { removeSink(listener); }));
    const std::scoped_lock lock(mutex);
    if (const auto found = sinks.find(listener); found != sinks.end()) {
        found->second.ending = std::move(ending);
    }
}

void LogService::removeSink(std::uint64_t listener) noexcept {
    Log::removeListener(listener);
    Sink removed;
    {
        const std::scoped_lock lock(mutex);
        const auto found = sinks.find(listener);
        if (found == sinks.end()) {
            return;
        }

        removed = std::move(found->second);
        sinks.erase(found);
    }

    removed.callback->release();
}

} // namespace haylen::core
