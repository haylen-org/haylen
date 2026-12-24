#include "NativeDemoGpuFrames.hpp"

#include <string>

#include "Contract.hpp"

namespace native_demo_plugin {

NativeDemoGpuFrames::NativeDemoGpuFrames(std::uint64_t adapter, std::uint32_t width, std::uint32_t height) : pool(std::make_shared<Pool>()) {
    pool->native = open(adapter, width, height);
}

bool NativeDemoGpuFrames::push(HaylenObject stream, std::span<const std::uint8_t> pixels, double timestamp) {
    std::size_t index = 0;
    while (index < kBuffers && pool->held[index].exchange(true)) {
        ++index;
    }

    if (index == kBuffers) {
        return false;
    }

    HaylenGpuPlatformFrame frame{};
    frame.header.type = HAYLEN_GPU_PLATFORM_FRAME_TYPE;
    frame.kind = getKind();
    frame.format = HAYLEN_GPU_FRAME_FORMAT_BGRA8;
    frame.chromaHandle = -1;
    frame.fence = -1;
    try {
        fill(*pool->native, index, pixels, frame);
    } catch (...) {
        pool->held[index].store(false);
        throw;
    }

    // The engine runs the callback once it let go of the buffer, or at once when it refuses the frame, and then releases it.
    auto* hold = new Hold{.pool = pool, .index = index};
    const HaylenCallback callback{.invoke = &NativeDemoGpuFrames::released, .user = hold, .release = &NativeDemoGpuFrames::forget};
    std::string message;
    HaylenError error = Contract::into(message);
    Contract::require(static_cast<const HaylenPlatformVideoStreamTable*>(stream.table)->pushGpuFrame(stream.self, &frame, timestamp, callback, &error), message);
    return true;
}

HaylenResult NativeDemoGpuFrames::released(void* user, const HaylenStruct*, HaylenError*) {
    const auto* hold = static_cast<Hold*>(user);
    hold->pool->held[hold->index].store(false);
    return HAYLEN_RESULT_OK;
}

void NativeDemoGpuFrames::forget(void* user) {
    delete static_cast<Hold*>(user);
}

} // namespace native_demo_plugin
