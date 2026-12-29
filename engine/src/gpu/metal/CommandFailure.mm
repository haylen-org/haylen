#include "gpu/metal/CommandFailure.hpp"

#include <TargetConditionals.h>

#include <algorithm>
#include <array>

namespace haylen::gpu::metal {

// The code `MTLCommandBufferErrorInternal` also covers the work that the system discarded while it reset the GPU, which it calls an innocent victim. It tells the app that hung the GPU the same, so nothing shows whose fault the reset was. Only an Intel Mac can lose its GPU itself, such as an external GPU that was unplugged, so only builds that run on macOS before 27 know that code.
std::span<const CommandFailure::Entry> CommandFailure::getEntries() noexcept {
    static constexpr auto kEntries = std::to_array<Entry>({
        {.code = MTLCommandBufferErrorInternal, .loses = true, .reason = "The driver failed, or the system reset the GPU while the work ran."},
        {.code = MTLCommandBufferErrorTimeout, .loses = true, .reason = "The work took longer than the system allows."},
        {.code = MTLCommandBufferErrorPageFault, .loses = true, .reason = "A shader reached memory outside its buffers and textures."},
        {.code = MTLCommandBufferErrorAccessRevoked, .loses = true, .reason = "The system took the GPU from the app after too many failures."},
        {.code = MTLCommandBufferErrorNotPermitted, .loses = false, .reason = "The system runs no GPU work of an app in the background."},
        {.code = MTLCommandBufferErrorOutOfMemory, .loses = true, .reason = "The GPU had no memory left for the work."},
        {.code = MTLCommandBufferErrorInvalidResource, .loses = true, .reason = "The work used a buffer or a texture that no longer exists."},
        {.code = MTLCommandBufferErrorMemoryless, .loses = true, .reason = "A pass needed more tile memory than the GPU has."},
        {.code = MTLCommandBufferErrorStackOverflow, .loses = true, .reason = "A shader called functions deeper than its stack allows."},
#if TARGET_OS_OSX && __MAC_OS_X_VERSION_MIN_REQUIRED < 270000
        {.code = MTLCommandBufferErrorDeviceRemoved, .loses = true, .reason = "The GPU was removed from the machine."},
#endif
    });
    return kEntries;
}

const CommandFailure::Entry& CommandFailure::find(NSInteger code) noexcept {
    static constexpr Entry kUnknown{.code = MTLCommandBufferErrorNone, .loses = true, .reason = "The system gave no reason that Haylen knows."};
    const std::span<const Entry> entries = getEntries();
    const auto found = std::ranges::find(entries, code, &Entry::code);
    return found == entries.end() ? kUnknown : *found;
}

} // namespace haylen::gpu::metal
