#pragma once

#include <cstdint>

#include "haylen/gpu/Surface.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/OutputsClient.hpp"
#include "platform/OutputReport.hpp"

namespace haylen::platform {

// Converts the outputs of a platform between the types of the engine and those of `haylen.platform.Outputs`, whose surfaces carry the native handles as numbers and whose endings keep the order of the endings of the engine. What a written value holds borrows the texts of what it was written from.
class ContractOutputs final {
  public:
    [[nodiscard]] static GpuSurface write(const gpu::Surface& surface) noexcept;
    [[nodiscard]] static gpu::Surface read(const GpuSurface& surface) noexcept;
    [[nodiscard]] static OutputsClient::Options write(const Output::Options& options) noexcept;
    [[nodiscard]] static Output::Options read(const OutputsClient::Options& options);
    [[nodiscard]] static OutputsClient::Report write(const OutputReport& report) noexcept;
    [[nodiscard]] static OutputReport read(const OutputsClient::Report& report);

  private:
    [[nodiscard]] static std::uint64_t toHandle(const void* pointer) noexcept;
    [[nodiscard]] static void* toPointer(std::uint64_t handle) noexcept;
};

} // namespace haylen::platform
