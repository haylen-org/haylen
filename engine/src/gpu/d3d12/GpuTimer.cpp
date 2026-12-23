#include "gpu/d3d12/GpuTimer.hpp"

#include <array>
#include <utility>

#include "gpu/d3d12/StateDescriptions.hpp"
#include "gpu/direct3d/HResult.hpp"

namespace haylen::gpu::d3d12 {

GpuTimer::GpuTimer(ID3D12Device& device, ID3D12CommandQueue& queue, std::size_t frames) : measured(frames, false), transferred(frames, false), numbers(frames, 0), passTimes(frames) {
    const D3D12_QUERY_HEAP_DESC heap{.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP, .Count = static_cast<UINT>(frames * kTimestamps), .NodeMask = 0};
    direct3d::HResult::check(device.CreateQueryHeap(&heap, IID_PPV_ARGS(queries.GetAddressOf())), "create the timestamp queries of the frames");

    const D3D12_HEAP_PROPERTIES readback = StateDescriptions::makeHeap(D3D12_HEAP_TYPE_READBACK);
    D3D12_RESOURCE_DESC desc{};
    desc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
    desc.Width = frames * kTimestamps * sizeof(std::uint64_t);
    desc.Height = 1;
    desc.DepthOrArraySize = 1;
    desc.MipLevels = 1;
    desc.SampleDesc.Count = 1;
    desc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
    direct3d::HResult::check(device.CreateCommittedResource(&readback, D3D12_HEAP_FLAG_NONE, &desc, D3D12_RESOURCE_STATE_COPY_DEST, nullptr, IID_PPV_ARGS(results.GetAddressOf())), "create the buffer of the timestamps of the frames");
    results->SetName(L"haylen-timestamps");
    void* data = nullptr;
    direct3d::HResult::check(results->Map(0, nullptr, &data), "map the timestamps of the frames");
    mapped = static_cast<const std::uint64_t*>(data);

    UINT64 ticks = 0;
    queue.GetTimestampFrequency(&ticks);
    frequency = static_cast<double>(ticks);
}

void GpuTimer::begin(ID3D12GraphicsCommandList& list, std::size_t frame) {
    transferred[frame] = false;
    numbers[frame] = ++number;
    passTimes.beginFrame(frame, number);
    list.EndQuery(queries.Get(), D3D12_QUERY_TYPE_TIMESTAMP, static_cast<UINT>(frame * kTimestamps + 1));
}

void GpuTimer::beginTransfers(ID3D12GraphicsCommandList& list, std::size_t frame) {
    transferred[frame] = true;
    list.EndQuery(queries.Get(), D3D12_QUERY_TYPE_TIMESTAMP, static_cast<UINT>(frame * kTimestamps));
}

void GpuTimer::beginPass(ID3D12GraphicsCommandList& list, std::size_t frame, std::string_view label, bool compute) {
    endPass(list, frame);
    openPass = passTimes.addPass(frame, label, compute);
    if (openPass) {
        list.EndQuery(queries.Get(), D3D12_QUERY_TYPE_TIMESTAMP, static_cast<UINT>(frame * kTimestamps + kFrameTimestamps + *openPass * 2U));
    }
}

void GpuTimer::endPass(ID3D12GraphicsCommandList& list, std::size_t frame) {
    if (const std::optional<std::size_t> pass = std::exchange(openPass, std::nullopt)) {
        list.EndQuery(queries.Get(), D3D12_QUERY_TYPE_TIMESTAMP, static_cast<UINT>(frame * kTimestamps + kFrameTimestamps + *pass * 2U + 1U));
    }
}

// The commands run after the transfers on the same queue, so they resolve the timestamps of both lists, and a frame without transfers resolves only its own two.
void GpuTimer::end(ID3D12GraphicsCommandList& list, std::size_t frame) {
    endPass(list, frame);
    const auto first = static_cast<UINT>(frame * kTimestamps);
    const UINT last = first + kFrameTimestamps + static_cast<UINT>(passTimes.getPassCount(frame) * 2U);
    list.EndQuery(queries.Get(), D3D12_QUERY_TYPE_TIMESTAMP, first + 2);
    const UINT resolved = transferred[frame] ? first : first + 1;
    list.ResolveQueryData(queries.Get(), D3D12_QUERY_TYPE_TIMESTAMP, resolved, last - resolved, results.Get(), resolved * sizeof(std::uint64_t));
    measured[frame] = true;
}

void GpuTimer::collect(std::size_t frame) {
    if (!measured[frame] || frequency <= 0.0) {
        return;
    }

    const std::uint64_t start = mapped[frame * kTimestamps + (transferred[frame] ? 0U : 1U)];
    const std::uint64_t finish = mapped[frame * kTimestamps + 2];
    if (finish >= start) {
        time = {.seconds = static_cast<double>(finish - start) / frequency, .frame = numbers[frame]};
    }

    const std::size_t count = passTimes.getPassCount(frame) * 2U;
    std::array<std::uint64_t, PassTimes::kMaxPasses * 2U> times{};
    for (std::size_t index = 0; index < count; ++index) {
        times[index] = static_cast<std::uint64_t>(static_cast<double>(mapped[frame * kTimestamps + kFrameTimestamps + index]) * 1e9 / frequency);
    }

    passTimes.finishFrame(frame, std::span<const std::uint64_t>(times).first(count));
}

} // namespace haylen::gpu::d3d12
