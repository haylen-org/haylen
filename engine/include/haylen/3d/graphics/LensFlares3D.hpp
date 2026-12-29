#pragma once

#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// The flares of a lens over 3D views, the glow, rings and spots that a bright light scatters inside a lens along the line from the light through the middle of the view, for each directional, spot or point light of the world that asks for them with `lensFlare`. Each element of a flare lies on that line by its distance, 0 at the light, 1 at the middle of the view and 2 at the mirror of the light, takes the color of the light times its own, as bright as the light that reaches the camera, and fades as surfaces slide in front of the light, by the share of points around the light where the depth of the view sees past it. The 3D renderer offers one with the default elements under the name `lensFlares`, and an app adds others with elements and images of its own through `Renderer3D::addPostEffect`.
class LensFlares3D final : public PostEffect3D {
  public:
    // One element of a flare: its distance along the line from the light through the middle of the view, its size as a share of the height of the view, its color in sRGB, which the light that reaches the camera scales, and its image, or a soft disc without one.
    struct Element {
        float distance = 0.0F;
        float size = 0.1F;
        math::Color color = math::Color::white();
        graphics::Texture image{};

        friend bool operator==(const Element&, const Element&) = default;
    };

    // The share of the light that the flares add to the view, the radius in pixels of the points around a light whose depth tells whether a surface hides it, and the elements of each flare.
    struct Options {
        float intensity = 1.0F;
        float occlusionRadius = 4.0F;
        std::vector<Element> elements = defaultElements();

        // The most elements of a flare.
        static constexpr std::size_t kMaxElements = 16;

        // The glow around the light and the ghosts that a lens of several glasses scatters along the line.
        [[nodiscard]] static std::vector<Element> defaultElements();

        // Throws `std::invalid_argument` for an intensity or an occlusion radius that is not a finite number of at least 0, no elements or more than `kMaxElements`, or an element whose distance, size or color is not finite, whose size is not above 0 or whose image is no flat texture.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit LensFlares3D(graphics::Device& device);
    LensFlares3D(graphics::Device& device, const Options& options);
    ~LensFlares3D() override;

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
