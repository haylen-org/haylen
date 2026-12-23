#pragma once

#include <memory>
#include <string_view>
#include <vector>

#include "haylen/gpu/Device.hpp"

namespace haylen::graphics {

class FrameComposer;

// The images of a device that hold zeros until something draws into them, such as the states of a simulation. A new image holds undefined memory, so each one is owed a clear until a frame drew it, and a frame that is dropped or that fails before leaves it to the next one.
class ImageClears final {
  public:
    // Owes the image a clear. The owner keeps the image, stays until the clear drew and takes the image out of the list when it goes, and the label stays valid as long as it does.
    void add(std::shared_ptr<const void> owner, gpu::Device::Image image, std::string_view label);

    // Owes every image whose owner is still there its clear again, once a device that replaces a lost one made the images again under the handles that they had.
    void restore();

    // Whether the image still waits for its clear.
    [[nodiscard]] bool owes(gpu::Device::Image image) const noexcept;

    // Draws the clears that are owed in passes of the composer, before the other passes of its frame.
    void draw(FrameComposer& composer);

    // Lets go of the owners, before the device that owns their images goes.
    void clear() noexcept;

  private:
    // An image that is owed a clear keeps its owner, so its handle names the same image when the clear draws.
    struct Entry {
        std::weak_ptr<const void> owner;
        std::shared_ptr<const void> owed;
        gpu::Device::Image image{};
        std::string_view label;
    };

    std::vector<Entry> entries;
};

} // namespace haylen::graphics
