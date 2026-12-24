#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/EffectImages3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/GpuObject.hpp"

namespace haylen::graphics {
class Device;
}

namespace haylen::graphics3d {

// Owns the images that the effects of one view asked for, which it finds by the effect and the name of each. A view starts its frame here before its effects run, which lets go of what no effect asked for in the last frames of the view, so an app that stops drawing the view for a while keeps them.
class KeptImages3D final {
  public:
    // The images of a request by the effect and the name that it gave them, one or two that take turns, their shape, the one that this frame draws into, the last frame that asked for them, whether that frame only held them without a turn, and whether the frame before filled the one that it drew into.
    struct Entry {
        EffectImages3D::Kind kind = EffectImages3D::Kind::ViewEffect;
        std::string effect;
        std::size_t place = 0;
        std::string name;
        EffectImages3D::Shape shape{};
        std::array<graphics::GpuObject<gpu::Device::Image>, 2> images{};
        std::size_t count = 0;
        std::size_t current = 0;
        std::uint64_t frame = 0;
        bool held = false;
        bool filled = false;
    };

    void startFrame() noexcept;

    // The images of a name of an effect in this frame, new ones when the view holds none of the shape and the count. The reference holds until the next request. Throws `std::invalid_argument` for a name that this frame already asked for with another shape or count.
    [[nodiscard]] const Entry& take(graphics::Device& device, const EffectImages3D::Owner& owner, std::string_view name, const EffectImages3D::Shape& shape, std::size_t count);

    // The images of a name that hold the frame before, which this frame keeps without a turn, or null when none do.
    [[nodiscard]] const Entry* hold(const EffectImages3D::Owner& owner, std::string_view name, const EffectImages3D::Shape& shape) noexcept;

    [[nodiscard]] const std::vector<Entry>& getEntries() const noexcept {
        return entries;
    }

  private:
    [[nodiscard]] Entry* find(const EffectImages3D::Owner& owner, std::string_view name) noexcept;

    // Makes the images of an entry, whose label names the effect and the image wherever the tools list the memory of the GPU.
    static void make(graphics::Device& device, Entry& entry, const EffectImages3D::Shape& shape, std::size_t count);

    // A view asks for a few images in a frame, so a search through all of them costs less than an index.
    std::vector<Entry> entries;
    std::uint64_t frame = 0;
};

} // namespace haylen::graphics3d
