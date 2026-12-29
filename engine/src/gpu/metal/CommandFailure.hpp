#pragma once

#import <Metal/Metal.h>

#include <span>
#include <string_view>

namespace haylen::gpu::metal {

// What an error of a command buffer means for the device. Metal stops a failed command buffer at no defined point and never runs it again, so the images and the buffers that it writes hold nothing that the app can go on with, and only a new device brings them back. So every error loses the device, except the one of work that the system never started.
class CommandFailure final {
  public:
    struct Entry {
        NSInteger code;
        bool loses;
        std::string_view reason;
    };

    // Gives what the code means, with a loss for a code that Haylen does not know, such as one that a newer system adds.
    [[nodiscard]] static const Entry& find(NSInteger code) noexcept;

    // Every code that Metal documents.
    [[nodiscard]] static std::span<const Entry> getEntries() noexcept;
};

} // namespace haylen::gpu::metal
