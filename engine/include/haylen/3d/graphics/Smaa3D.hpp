#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Antialiasing3D.hpp"

namespace haylen::graphics3d {

// The subpixel morphological antialiasing of 3D views, which finds the stairs that the edges of one frame show, follows each edge to its ends, tells a stair from a step by the edges that cross its ends, follows the runs of stairs one pixel long that a line close to the diagonal draws to the corners where they bend, and blends each pixel across the edge by how much of it the line through the stair covers, so straight edges come out smooth and sharp while the rest of the image stays as sharp as it drew. It keeps the sharp corners of shapes by a share, and like every method that reads one frame, it cannot rebuild an edge thinner than a pixel. The 3D renderer offers one with the default options under the name `smaa`, and an app adds others with options of their own through `Renderer3D::addAntialiasing`.
class Smaa3D final : public Antialiasing3D {
  public:
    // The change of brightness, from 0 to 1, under which a pixel holds no edge, how many times a change around a pixel may be stronger than its own before its edge goes, so a strong edge does not mark the weak stairs beside it, the most pixels that the search follows an edge each way, the share of the blend that the sharp corner of a shape keeps, 0 for square corners and 1 for corners rounded as any stair, and the most pixels that the search follows a run of stairs one pixel long each way, as a line close to the diagonal draws, 0 for none.
    struct Options {
        float threshold = 0.1F;
        float localContrast = 2.0F;
        int searchSteps = 16;
        float cornerRounding = 0.25F;
        int diagonalSteps = 8;

        // The most pixels that a search follows an edge each way.
        static constexpr int kMaxSearchSteps = 64;

        // The most pixels that a search follows a run of stairs one pixel long each way.
        static constexpr int kMaxDiagonalSteps = 20;

        // Throws `std::invalid_argument` for a threshold or a corner rounding that is not a finite number from 0 to 1, a local contrast that is not a finite number of at least 1, search steps outside 1 to `kMaxSearchSteps` or diagonal steps outside 0 to `kMaxDiagonalSteps`.
        void check() const;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit Smaa3D(graphics::Device& device);
    Smaa3D(graphics::Device& device, const Options& options);
    ~Smaa3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    [[nodiscard]] Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] math::Vec2 getJitter(std::uint64_t frame, float enlargement) const override;
    Result render(const Frame& frame) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach) const override;

  private:
    struct State;

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d
