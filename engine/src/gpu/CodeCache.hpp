#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>

#include "gpu/CodeStore.hpp"
#include "gpu/PipelineTally.hpp"
#include "haylen/gpu/PipelineFile.hpp"

namespace haylen::core {
class SerialQueue;
}

namespace haylen::gpu {

// The compiled code of a device with the file that keeps it between the runs of the app. The threads that compile share the code itself, so one that runs while the device goes away still has a place for what it made.
class CodeCache final {
  public:
    // The code, and how much of it was compiled and how much an earlier run kept.
    struct Shared {
        explicit Shared(std::span<const std::byte> bytes) : store(bytes) {}

        CodeStore store;
        PipelineTally tally;
    };

    CodeCache(const std::optional<PipelineFile::Location>& location, const PipelineFile::Driver& driver);

    // Whether the code outlives the run, so a device asks its driver for the code of what it compiled only then.
    [[nodiscard]] bool isEnabled() const noexcept {
        return file.isEnabled();
    }

    [[nodiscard]] const std::shared_ptr<Shared>& getShared() const noexcept {
        return shared;
    }

    [[nodiscard]] Device::PipelineCounts getCounts() const noexcept {
        return shared->tally.getCounts();
    }

    // Writes the code into its file on the queue once something was compiled since the last write.
    void keep(core::SerialQueue& queue);

  private:
    PipelineFile file;
    std::shared_ptr<Shared> shared;
    std::uint64_t kept = 0;
};

} // namespace haylen::gpu
