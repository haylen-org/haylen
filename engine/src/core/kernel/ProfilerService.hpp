#pragma once

#include "haylen/core/ProfilerProvider.hpp"

namespace haylen::debug {
class Profiler;
}

namespace haylen::core {

class JobSystem;
class LifetimesService;

// The provider of `haylen.core.Profiler`, which opens and closes the zones of plugins in the profiler of the engine and hands every zone that closes to the sinks of plugins until their owners end. A sink runs where a zone closes, where no caller hears its failure, so the failure reaches the frame thread through the event loop.
class ProfilerService final : public ProfilerProvider {
  public:
    ProfilerService(debug::Profiler& engineProfiler, LifetimesService& owners, JobSystem& engineJobs) noexcept : profiler(engineProfiler), lifetimes(owners), jobs(engineJobs) {}

    void beginZone(std::string_view name) override;
    void endZone() override;
    void addSink(HaylenCallback sink, const ProfilerClient::SinkOptions& options) override;

  private:
    debug::Profiler& profiler;
    LifetimesService& lifetimes;
    JobSystem& jobs;
};

} // namespace haylen::core
