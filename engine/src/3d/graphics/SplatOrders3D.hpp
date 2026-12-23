#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "3d/graphics/SplatKeys3D.hpp"
#include "3d/graphics/SplatOrder3D.hpp"
#include "3d/graphics/SplatSorter3D.hpp"
#include "haylen/3d/graphics/Splats3D.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics {
class Device;
class FrameComposer;
} // namespace haylen::graphics

namespace haylen::graphics3d {

// The orders in which the clouds of splats of one view draw, one for each instance that draws a cloud, so two views and two instances of one cloud each draw it from the farthest splat to the nearest. An order sorts again only when the view or the instance moved, through `SplatSorter3D` on a device that sorts with compute programs and through `SplatOrder3D` elsewhere, and leaves once a frame draws its instance no more.
class SplatOrders3D final {
  public:
    // The order of an instance: the image that names the splat of each place, the buffers of its sort on the GPU, the places that a draw of the CPU order takes, and where the order saw the cloud from.
    struct Entry {
        std::uint64_t instance = 0;
        Splats3D cloud;
        graphics::Texture image{};
        std::optional<SplatSorter3D::Order> sorted{};
        std::vector<float> places{};
        std::size_t seen = 0;
        std::optional<SplatKeys3D::Sight> sight{};
        bool used = false;

        // Whether the programs of the sort still compile, so the cloud has no order for the sight and does not draw.
        bool waits = false;
    };

    // What sorts the clouds of every view: the sorter of the GPU on a device that has one, and the sort of the CPU.
    struct Sorts {
        graphics::Device& device;
        graphics::FrameComposer& composer;
        core::JobSystem& jobs;
        SplatSorter3D* sorter = nullptr;
        SplatOrder3D& order;
    };

    // Orders the cloud of an instance for the sight, before the passes of the frame.
    void order(const Sorts& sorts, std::uint64_t instance, const Splats3D& cloud, const SplatKeys3D::Sight& sight);

    // The order of an instance that `order` ordered in the frame.
    [[nodiscard]] const Entry& get(std::uint64_t instance) const;

    // Drops the orders of the instances that the frame did not order.
    void endFrame();

  private:
    [[nodiscard]] Entry& take(const Sorts& sorts, std::uint64_t instance, const Splats3D& cloud);

    std::vector<Entry> entries;
};

} // namespace haylen::graphics3d
