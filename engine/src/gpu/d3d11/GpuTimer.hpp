#pragma once

#include <d3d11_1.h>
#include <wrl/client.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "gpu/PassTimes.hpp"

namespace haylen::gpu::d3d11 {

// Measures the time the GPU takes for each frame with timestamp queries inside a disjoint query, which says whether the clock of the GPU stayed steady. It reads the queries of earlier frames only once the GPU finished them, so it never waits, and a frame that finds every query still pending goes unmeasured. While the engine asks for the times of the passes, a timestamp stands before and after each of them too.
class GpuTimer final {
  public:
    explicit GpuTimer(ID3D11Device& device);

    void begin(ID3D11DeviceContext& context);
    void end(ID3D11DeviceContext& context);

    // A pass whose recording failed ends with the next one or with the frame.
    void beginPass(ID3D11DeviceContext& context, std::string_view label, bool compute);
    void endPass(ID3D11DeviceContext& context);

    [[nodiscard]] std::optional<Device::GpuFrameTime> getTime() const noexcept {
        return time;
    }

    void setPassTiming(bool enabled) noexcept {
        passTimes.setEnabled(enabled);
    }

    [[nodiscard]] std::span<const Device::PassTime> getPassTimes() const noexcept {
        return passTimes.getTimes();
    }

  private:
    static constexpr std::size_t kSlots = 4;

    struct Slot {
        Microsoft::WRL::ComPtr<ID3D11Query> disjoint;
        Microsoft::WRL::ComPtr<ID3D11Query> start;
        Microsoft::WRL::ComPtr<ID3D11Query> finish;
        // The timestamps at the start and the end of each pass, which grow to the most passes that a measured frame drew.
        std::vector<Microsoft::WRL::ComPtr<ID3D11Query>> passes;
        std::uint64_t frame = 0;
        bool pending = false;
    };

    [[nodiscard]] Microsoft::WRL::ComPtr<ID3D11Query> makeTimestamp() const;
    [[nodiscard]] static bool readTimestamp(ID3D11DeviceContext& context, ID3D11Query& query, UINT64& ticks);
    void collect(ID3D11DeviceContext& context);

    ID3D11Device& device;
    std::array<Slot, kSlots> slots;
    std::size_t current = 0;
    std::size_t oldest = 0;
    bool open = false;
    std::optional<Device::GpuFrameTime> time;
    std::uint64_t frame = 0;
    PassTimes passTimes{kSlots};
    std::optional<std::size_t> openPass;
};

} // namespace haylen::gpu::d3d11
