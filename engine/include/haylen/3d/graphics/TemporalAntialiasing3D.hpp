#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/Antialiasing3D.hpp"

namespace haylen::graphics3d {

// The temporal antialiasing of 3D views, which offsets the samples of a view by a different share of a pixel in every frame, along the points of the sequence of Halton in bases 2 and 3, and gathers them in a history of the view, so the edges of surfaces, thin lines and the highlights of normal textures smooth as if each pixel held many samples. The history follows the motion of the G-buffer and is clipped to the spread of the light around each pixel, so a surface that moves or uncovers another leaves no trail, and it starts over after a cut of the camera, a change of the size of the view and an instance that teleports. Blended surfaces write no motion, so they take the motion of the surfaces behind them. The 3D renderer offers one with the default options under the name `temporal`, and an app adds others with options of their own through `Renderer3D::addAntialiasing`.
class TemporalAntialiasing3D final : public Antialiasing3D {
  public:
    // The share of the history that each frame keeps, which smooths more and takes longer to settle as it grows, and how many spreads of the light around a pixel the history may stray from their mean, which keeps more of the history and leaves more of a trail as it grows.
    struct Options {
        float feedback = 0.9F;
        float varianceClip = 1.25F;

        // Throws `std::invalid_argument` for a feedback outside 0 to 1, without 1, or a variance clip that is not a finite number above 0.
        void check() const;
    };

    // The count of the offsets that the jitter of a view at the size of its light runs through before it repeats, which grows with the pixels of the light in a pixel of the view up to `ViewEffect3D::kNoiseFrames`.
    static constexpr std::uint64_t kJitterFrames = 8;

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit TemporalAntialiasing3D(graphics::Device& device);
    TemporalAntialiasing3D(graphics::Device& device, const Options& options);
    ~TemporalAntialiasing3D() override;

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
