#pragma once

#include <d3d12.h>
#include <wrl/client.h>

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include <vector>

#include "gpu/PassTimes.hpp"

namespace haylen::gpu::d3d12 {

// Measures the time the GPU takes for each frame from a timestamp at the start of its transfer list, which runs first, or of its commands when it copies nothing, to a timestamp at the end of its commands, which the frame resolves into a buffer that the CPU reads once the fence of the frame passed, so it never waits. While the engine asks for the times of the passes, a timestamp stands before and after each of them too.
class GpuTimer final {
  public:
    GpuTimer(ID3D12Device& device, ID3D12CommandQueue& queue, std::size_t frames);

    void begin(ID3D12GraphicsCommandList& list, std::size_t frame);
    void beginTransfers(ID3D12GraphicsCommandList& list, std::size_t frame);
    void end(ID3D12GraphicsCommandList& list, std::size_t frame);

    // A pass whose recording failed ends with the next one or with the frame.
    void beginPass(ID3D12GraphicsCommandList& list, std::size_t frame, std::string_view label, bool compute);
    void endPass(ID3D12GraphicsCommandList& list, std::size_t frame);

    // Reads the timestamps of the frame, which the GPU finished.
    void collect(std::size_t frame);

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
    // The timestamps of a frame: the start of its transfers, the start of its commands and their end, and after them the start and the end of each pass.
    static constexpr UINT kFrameTimestamps = 3;
    static constexpr UINT kTimestamps = kFrameTimestamps + static_cast<UINT>(PassTimes::kMaxPasses * 2U);

    Microsoft::WRL::ComPtr<ID3D12QueryHeap> queries;
    Microsoft::WRL::ComPtr<ID3D12Resource> results;
    const std::uint64_t* mapped = nullptr;
    double frequency = 0.0;
    std::vector<bool> measured;
    std::vector<bool> transferred;
    std::optional<Device::GpuFrameTime> time;
    std::uint64_t number = 0;
    std::vector<std::uint64_t> numbers;
    PassTimes passTimes;
    std::optional<std::size_t> openPass;
};

} // namespace haylen::gpu::d3d12
