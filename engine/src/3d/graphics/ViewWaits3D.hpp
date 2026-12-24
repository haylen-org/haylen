#pragma once

#include <cstddef>
#include <cstdint>

namespace haylen::graphics {
class PipelineWaits;
}

namespace haylen::graphics3d {

// What a view leaves out of a frame. Each part of the renderer adds its wait at the place where it leaves something out, so one place answers whether the view is whole.
class ViewWaits3D final {
  public:
    enum class Part : std::uint8_t {
        // The draws of the view, whose pipelines still compile.
        Draws,

        // The casters of the shadows that the view reads, whichever view draws them.
        Shadows,

        // The sky of the view, whose shader compiles or whose ambient light is on its way.
        Sky,

        // The first light of the probes and of the volume of voxels.
        Probes,

        // The instances of the world that wait for their pipelines before they show.
        Arrivals,
    };

    // Starts the passes of the view, whose draws the waits of the pipelines count from here.
    void begin(const graphics::PipelineWaits& pipelines) noexcept;
    void add(Part part) noexcept;

    // Adds the draws once a pass left one out since the view began.
    void takeDraws(const graphics::PipelineWaits& pipelines) noexcept;

    // Adds what another view waits for, whose picture the view shows a part of.
    void follow(const ViewWaits3D& other) noexcept;
    [[nodiscard]] bool has(Part part) const noexcept;
    [[nodiscard]] bool isEmpty() const noexcept;

    // Whether the picture lacks a surface or a shadow, so the view shows nothing. The others leave a picture whole that the frames after it bring the rest of the light to.
    [[nodiscard]] bool isBlank() const noexcept;

  private:
    std::size_t before = 0;
    std::uint8_t parts = 0;
};

} // namespace haylen::graphics3d
