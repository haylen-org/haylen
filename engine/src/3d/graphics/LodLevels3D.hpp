#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include "3d/graphics/LodLimit3D.hpp"
#include "haylen/3d/graphics/MeshData3D.hpp"

namespace haylen::graphics3d {

// The levels of detail that one view shows the instances or the groups of its world at. A change of level takes a while in which both levels draw, each at the points of the noise that the other leaves out, so no level pops in.
class LodLevels3D final {
  public:
    // How many steps a change takes, so the instances that change together share their draws.
    static constexpr int kSteps = 16;

    // The share of a screen size that an instance passes before its level changes, so an instance at the edge of a level never flickers between two.
    static constexpr float kMargin = 0.1F;

    struct Frame {
        std::uint64_t number = 0;

        // Whether the view goes on from its frame before. The levels of a view that starts over change at once.
        bool continues = false;
        float seconds = 0.0F;
        float duration = 0.0F;
    };

    struct Instance {
        std::uint32_t slot = 0;
        std::uint32_t generation = 0;
        std::uint32_t mesh = 0;
    };

    // The level that an instance draws at and the level that it wants, which differ until the renderer changes it. During a change, the step from 1 to `kSteps` - 1 tells how much of the level shows, and the level that leaves shows the rest.
    struct Shown {
        std::uint32_t level = 0;
        std::uint32_t leaving = 0;
        int step = 0;
        std::uint32_t wanted = 0;

        friend bool operator==(const Shown&, const Shown&) = default;
    };

    // How large a view shows a mesh: the share of its narrower side that the sphere of the mesh covers, the pixels of that side and the pixels that the quality gives a triangle.
    struct Sight {
        float share = 0.0F;
        float pixels = 1.0F;
        float trianglePixels = 1.0F;
    };

    // Forgets every level, for a view of another world.
    void reset() noexcept;

    void begin(const Frame& value) noexcept;

    // The level that an instance is at, or the one it starts at when the view never showed it.
    [[nodiscard]] std::uint32_t getLevel(const Instance& instance, std::uint32_t start) const noexcept;

    // Returns what the view shows of an instance that wants a level. An instance that the view did not show in the frame before, or that jumps, takes the level at once.
    [[nodiscard]] Shown choose(const Instance& instance, std::uint32_t wanted, bool jumps);

    // Moves an instance to a level, over the duration or at once.
    Shown change(const Instance& instance, std::uint32_t level, bool fades);

    // Whether a level changes or waits for its programs, so the view needs its next frame.
    [[nodiscard]] bool isChanging() const noexcept;

    // The limits of the levels of a mesh, in their order.
    [[nodiscard]] static std::vector<LodLimit3D> measure(std::span<const MeshData3D::Submesh> submeshes, std::span<const MeshData3D::Lod> lods);

    // The level of an instance in sight: a level draws while the instance is smaller than the limit of the level, with the margin around it. A level that knows its error waits until the triangles before it are smaller than the quality asks for and its own error hides within `kErrorPixels`.
    [[nodiscard]] static std::uint32_t pick(std::span<const LodLimit3D> limits, const Sight& sight, std::uint32_t current) noexcept;
    [[nodiscard]] static std::uint32_t pick(std::span<const float> screenSizes, float share, std::uint32_t current) noexcept;

  private:
    // The pixels that the surface of a level may lie away from that of the mesh, which nobody sees move.
    static constexpr float kErrorPixels = 1.0F;

    // The area of a circle as a share of the square around it. A mesh covers half of its circle on average with the half of its triangles that face the view.
    static constexpr float kCircleShare = 0.785F;

    template <typename Level, typename GetSize> [[nodiscard]] static std::uint32_t pickLevel(std::span<const Level> levels, float share, std::uint32_t current, const GetSize& getSize) noexcept;

    struct State {
        std::uint64_t frame = 0;
        std::uint32_t generation = 0;
        std::uint32_t mesh = 0;
        std::uint32_t level = 0;
        std::uint32_t leaving = 0;
        float left = 0.0F;
    };

    [[nodiscard]] static bool isKnown(const State& state, const Instance& instance) noexcept;
    [[nodiscard]] Shown show(const State& state, std::uint32_t wanted) noexcept;

    Frame frame{};
    std::vector<State> states;
    bool changing = false;
};

} // namespace haylen::graphics3d
