#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

#include "haylen/gpu/Surface.hpp"
#include "haylen/platform/GpuSurface.hpp"
#include "haylen/platform/Output.hpp"
#include "haylen/platform/OutputsProvider.hpp"
#include "platform/OutputReport.hpp"

namespace haylen::platform {

// Provides `haylen.platform.Outputs` for a platform of the engine from the functions that open, close and report its outputs. The function `open` returns the sentence that says why the platform cannot show an output, or an empty text, and a platform whose GPU device draws into the surface of a display of a plugin as it is gives no `prepare` and no `release`. A platform whose external displays connect to every app gives no `externalDisplays`.
class OutputsService final : public OutputsProvider {
  public:
    struct Functions {
        std::function<std::string(std::uint32_t number, std::string_view display, const Output::Options& options)> open;
        std::function<void(std::uint32_t number)> close;
        std::function<OutputReport(std::uint32_t number)> report;
        std::function<gpu::Surface(std::uint32_t number, const gpu::Surface& native)> prepare{};
        std::function<void(std::uint32_t number)> release{};
        std::function<void(bool value)> externalDisplays{};
    };

    explicit OutputsService(Functions value);

    [[nodiscard]] std::string_view open(std::uint32_t number, std::string_view display, const OutputsClient::Options& options) override;
    void close(std::uint32_t number) noexcept override;
    [[nodiscard]] OutputsClient::Report getReport(std::uint32_t number) noexcept override;
    [[nodiscard]] GpuSurface prepareSurface(std::uint32_t number, const GpuSurface& native) override;
    void releaseSurface(std::uint32_t number) noexcept override;
    void setExternalDisplays(bool value) noexcept override;

  private:
    Functions functions;
    std::string refusal;
    OutputReport report;
};

} // namespace haylen::platform
