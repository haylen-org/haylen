#pragma once

#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/graphics/Texture.hpp"

namespace haylen::graphics3d {

// The bloom of 3D views, the glow that bright light spreads around itself as it scatters in a lens and in the eye, so a lamp, the sun on water or an emissive surface far above white glows past its edges. It shrinks the light of the view through a chain of images, each half the size of the one before, and spreads each back over the one before, so the glow reaches far with few lookups and keeps the shape of small lights. With no threshold, as by default, every light glows by the same small share, as a real lens does, so only light far above white glows visibly. A threshold keeps the light under it from glowing, with a soft knee. The glow can also show the dirt of a lens, an image whose bright specks light up where the glow passes. The 3D renderer offers one with the default options under the name `bloom`, and an app adds others with options of their own through `Renderer3D::addPostEffect`.
class Bloom3D final : public PostEffect3D {
  public:
    // The share of the glow that the view adds to its light, the light under which nothing glows, the share of the threshold over which the glow fades in, the spread of each step of the glow in pixels of its image, the count of the images of the chain, the image of the dirt of the lens and the share of the glow that its dirt adds.
    struct Options {
        float intensity = 0.04F;
        float threshold = 0.0F;
        float knee = 0.5F;
        float radius = 1.0F;
        int levels = 6;
        graphics::Texture dirt{};
        float dirtIntensity = 0.0F;

        // The most images of the chain.
        static constexpr int kMaxLevels = 8;

        // Throws `std::invalid_argument` for an intensity, a threshold or a dirt intensity that is not a finite number of at least 0, a knee outside 0 to 1, a radius that is not a finite number above 0, levels outside 1 to `kMaxLevels` or a dirt that is no flat texture.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit Bloom3D(graphics::Device& device);
    Bloom3D(graphics::Device& device, const Options& options);
    ~Bloom3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    [[nodiscard]] Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Stage getStage() const noexcept override;
    void checkSettings(const PostSettings3D& settings) const override;
    [[nodiscard]] bool changesView(const PostSettings3D& settings) const override;
    Result render(const Frame& frame) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach, const PostSettings3D& settings) const override;

  private:
    struct State;

    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d
