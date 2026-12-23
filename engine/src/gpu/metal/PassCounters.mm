#include "gpu/metal/PassCounters.hpp"

#include <algorithm>
#include <format>
#include <optional>
#include <stdexcept>

namespace haylen::gpu::metal {

std::unique_ptr<PassCounters> PassCounters::make(id<MTLDevice> device, std::size_t frames) {
    if (!isSupported(device)) {
        return nullptr;
    }

    return std::unique_ptr<PassCounters>(new PassCounters(device, frames));
}

bool PassCounters::isSupported(id<MTLDevice> device) {
    return [device supportsCounterSampling:MTLCounterSamplingPointAtStageBoundary] && findTimestamps(device) != nil;
}

PassCounters::PassCounters(id<MTLDevice> metal, std::size_t frames) : device(metal), samples([NSMutableArray new]), times(frames) {
    MTLCounterSampleBufferDescriptor* described = [MTLCounterSampleBufferDescriptor new];
    described.counterSet = findTimestamps(metal);
    described.storageMode = MTLStorageModeShared;
    described.sampleCount = PassTimes::kMaxPasses * 2U;
    described.label = @"haylen-pass-times";

    for (std::size_t frame = 0; frame < frames; ++frame) {
        NSError* error = nil;
        id<MTLCounterSampleBuffer> made = [metal newCounterSampleBufferWithDescriptor:described error:&error];
        if (made == nil) {
            throw std::runtime_error(std::format("Metal has no room for the times of the passes. {}", error == nil ? "It gave no reason." : error.localizedDescription.UTF8String));
        }

        [samples addObject:made];
    }

    [metal sampleTimestamps:&cpuStart gpuTimestamp:&gpuStart];
}

id<MTLCounterSet> PassCounters::findTimestamps(id<MTLDevice> device) {
    for (id<MTLCounterSet> set in device.counterSets) {
        if ([set.name isEqualToString:MTLCommonCounterSetTimestamp]) {
            return set;
        }
    }

    return nil;
}

void PassCounters::beginFrame(std::size_t slot, std::uint64_t frame, bool failed) {
    if (!failed && times.getPassCount(slot) != 0) {
        collect(slot);
    }

    times.beginFrame(slot, frame);
}

void PassCounters::measure(MTLRenderPassDescriptor* pass, std::size_t slot, std::string_view label) {
    const std::optional<std::size_t> place = times.addPass(slot, label, false);
    MTLRenderPassSampleBufferAttachmentDescriptor* attachment = pass.sampleBufferAttachments[0];
    attachment.sampleBuffer = place ? samples[slot] : nil;
    if (!place) {
        return;
    }

    attachment.startOfVertexSampleIndex = *place * 2U;
    attachment.endOfVertexSampleIndex = MTLCounterDontSample;
    attachment.startOfFragmentSampleIndex = MTLCounterDontSample;
    attachment.endOfFragmentSampleIndex = *place * 2U + 1U;
}

void PassCounters::measure(MTLComputePassDescriptor* pass, std::size_t slot, std::string_view label) {
    const std::optional<std::size_t> place = times.addPass(slot, label, true);
    MTLComputePassSampleBufferAttachmentDescriptor* attachment = pass.sampleBufferAttachments[0];
    attachment.sampleBuffer = place ? samples[slot] : nil;
    if (!place) {
        return;
    }

    attachment.startOfEncoderSampleIndex = *place * 2U;
    attachment.endOfEncoderSampleIndex = *place * 2U + 1U;
}

// The nanoseconds since the device started, counted from 1, or 0 for a sample that the GPU failed to take.
std::uint64_t PassCounters::toNanoseconds(std::uint64_t timestamp, double tick) const noexcept {
    if (timestamp == MTLCounterErrorValue || timestamp < gpuStart) {
        return 0;
    }

    return static_cast<std::uint64_t>(static_cast<double>(timestamp - gpuStart) * tick) + 1U;
}

// The GPU skips a compute pass without a dispatch, whose samples stay 0, so such a pass starts and ends where the pass before it ended.
void PassCounters::collect(std::size_t slot) {
    const std::size_t count = times.getPassCount(slot) * 2U;
    NSData* resolved = [samples[slot] resolveCounterRange:NSMakeRange(0, count)];
    if (resolved.length < count * sizeof(MTLCounterResultTimestamp)) {
        return;
    }

    MTLTimestamp cpuNow = 0;
    MTLTimestamp gpuNow = 0;
    [device sampleTimestamps:&cpuNow gpuTimestamp:&gpuNow];
    const double tick = gpuNow > gpuStart ? static_cast<double>(cpuNow - cpuStart) / static_cast<double>(gpuNow - gpuStart) : 1.0;

    const std::span<const MTLCounterResultTimestamp> read(static_cast<const MTLCounterResultTimestamp*>(resolved.bytes), count);
    std::uint64_t reached = 1;
    for (std::size_t index = 0; index < count; index += 2U) {
        const std::uint64_t begin = read[index].timestamp;
        const std::uint64_t end = read[index + 1U].timestamp;
        if (begin == 0 && end == 0) {
            timestamps[index] = reached;
            timestamps[index + 1U] = reached;
            continue;
        }

        timestamps[index] = toNanoseconds(begin, tick);
        timestamps[index + 1U] = toNanoseconds(end, tick);
        reached = std::max(reached, timestamps[index + 1U]);
    }

    times.finishFrame(slot, std::span<const std::uint64_t>(timestamps).first(count));
}

} // namespace haylen::gpu::metal
