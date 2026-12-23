#include "gpu/d3d11/GpuTimer.hpp"

#include <cstdint>
#include <utility>

#include "gpu/direct3d/HResult.hpp"

namespace haylen::gpu::d3d11 {

GpuTimer::GpuTimer(ID3D11Device& owner) : device(owner) {
    const D3D11_QUERY_DESC disjoint{.Query = D3D11_QUERY_TIMESTAMP_DISJOINT, .MiscFlags = 0};
    for (Slot& slot : slots) {
        direct3d::HResult::check(device.CreateQuery(&disjoint, slot.disjoint.GetAddressOf()), "create a query of the GPU clock");
        slot.start = makeTimestamp();
        slot.finish = makeTimestamp();
    }
}

Microsoft::WRL::ComPtr<ID3D11Query> GpuTimer::makeTimestamp() const {
    const D3D11_QUERY_DESC timestamp{.Query = D3D11_QUERY_TIMESTAMP, .MiscFlags = 0};
    Microsoft::WRL::ComPtr<ID3D11Query> query;
    direct3d::HResult::check(device.CreateQuery(&timestamp, query.GetAddressOf()), "create a timestamp query");
    return query;
}

bool GpuTimer::readTimestamp(ID3D11DeviceContext& context, ID3D11Query& query, UINT64& ticks) {
    return context.GetData(&query, &ticks, sizeof(ticks), D3D11_ASYNC_GETDATA_DONOTFLUSH) == S_OK;
}

void GpuTimer::begin(ID3D11DeviceContext& context) {
    collect(context);
    ++frame;
    Slot& slot = slots[current];
    open = !slot.pending;
    if (!open) {
        return;
    }

    slot.frame = frame;
    passTimes.beginFrame(current, frame);
    context.Begin(slot.disjoint.Get());
    context.End(slot.start.Get());
}

void GpuTimer::beginPass(ID3D11DeviceContext& context, std::string_view label, bool compute) {
    if (!open) {
        return;
    }

    endPass(context);
    openPass = passTimes.addPass(current, label, compute);
    if (!openPass) {
        return;
    }

    std::vector<Microsoft::WRL::ComPtr<ID3D11Query>>& passes = slots[current].passes;
    while (passes.size() < (*openPass + 1) * 2U) {
        passes.push_back(makeTimestamp());
    }

    context.End(passes[*openPass * 2U].Get());
}

void GpuTimer::endPass(ID3D11DeviceContext& context) {
    if (const std::optional<std::size_t> pass = std::exchange(openPass, std::nullopt)) {
        context.End(slots[current].passes[*pass * 2U + 1U].Get());
    }
}

void GpuTimer::end(ID3D11DeviceContext& context) {
    if (!open) {
        return;
    }

    endPass(context);
    Slot& slot = slots[current];
    context.End(slot.finish.Get());
    context.End(slot.disjoint.Get());
    slot.pending = true;
    current = (current + 1) % kSlots;
    open = false;
}

// The slots finish in the order the frames used them, so reading stops at the first one the GPU has not finished.
void GpuTimer::collect(ID3D11DeviceContext& context) {
    while (slots[oldest].pending) {
        Slot& slot = slots[oldest];
        D3D11_QUERY_DATA_TIMESTAMP_DISJOINT clock{};
        if (context.GetData(slot.disjoint.Get(), &clock, sizeof(clock), D3D11_ASYNC_GETDATA_DONOTFLUSH) != S_OK) {
            return;
        }

        // Some GPUs finish the disjoint query before its timestamps, so the slot waits for every one of them before it is used again.
        UINT64 start = 0;
        UINT64 finish = 0;
        if (!readTimestamp(context, *slot.start.Get(), start) || !readTimestamp(context, *slot.finish.Get(), finish)) {
            return;
        }

        const std::size_t count = passTimes.getPassCount(oldest) * 2U;
        std::array<std::uint64_t, PassTimes::kMaxPasses * 2U> times{};
        for (std::size_t index = 0; index < count; ++index) {
            if (!readTimestamp(context, *slot.passes[index].Get(), times[index])) {
                return;
            }
        }

        if (clock.Disjoint == FALSE && clock.Frequency > 0 && finish >= start) {
            time = {.seconds = static_cast<double>(finish - start) / static_cast<double>(clock.Frequency), .frame = slot.frame};
            for (std::uint64_t& ticks : times) {
                ticks = static_cast<std::uint64_t>(static_cast<double>(ticks) * 1e9 / static_cast<double>(clock.Frequency));
            }

            passTimes.finishFrame(oldest, std::span<const std::uint64_t>(times).first(count));
        }

        slot.pending = false;
        oldest = (oldest + 1) % kSlots;
    }
}

} // namespace haylen::gpu::d3d11
