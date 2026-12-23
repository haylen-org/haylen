#include "core/kernel/ProfilerService.hpp"

#include <exception>
#include <memory>
#include <stdexcept>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/debug/Profiler.hpp"

namespace haylen::core {

// A plugin opens a zone the way a script does, so closing more zones than it opened never closes a zone of the engine.
void ProfilerService::beginZone(std::string_view name) {
    profiler.beginScriptScope(name);
}

void ProfilerService::endZone() {
    try {
        profiler.endScriptScope();
    } catch (const std::logic_error& failure) {
        throw ContractError(HAYLEN_RESULT_INVALID, failure.what());
    }
}

void ProfilerService::addSink(HaylenCallback sink, const ProfilerClient::SinkOptions& options) {
    const std::shared_ptr<ContractCallback> held = lifetimes.releaseOnEnd(options.owner, ContractCallback(sink));
    const Lifetime owner = lifetimes.toLifetime(options.owner);
    // clang-format off
    profiler.addSink([this, held](const debug::Profiler::Zone& zone) {
        const ProfilerClient::Zone record{.name = zone.name, .depth = zone.depth, .start = zone.start, .seconds = zone.seconds, .next = nullptr};
        const HaylenCoreProfilerZone form = ProfilerClient::Zone::toC(record);
        try {
            held->invoke(form.header);
        } catch (...) {
            jobs.postToFrame([failure = std::current_exception()] { std::rethrow_exception(failure); });
        }
    }, owner);
    // clang-format on
}

} // namespace haylen::core
