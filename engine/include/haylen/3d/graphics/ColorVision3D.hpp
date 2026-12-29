#pragma once

#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/PostEffect3D.hpp"
#include "haylen/graphics/ColorVision.hpp"

namespace haylen::graphics3d {

// The color vision of 3D views, which shows a view as a person with a deficiency of color vision sees it, so a developer checks that the app still reads, or shifts the differences that such an eye cannot see into colors it can. It changes the colors of the display, so a camera names it after the other effects of the display. The 3D renderer offers one with the default options under the name `colorVision`.
class ColorVision3D final : public PostEffect3D {
  public:
    // The deficiency, `Normal` by default, which leaves the view as it is, and whether the effect corrects for it in place of showing what it sees.
    struct Options {
        graphics::ColorVision::Kind vision = graphics::ColorVision::Kind::Normal;
        bool correct = false;

        // Every value of the options is valid.
        void check() const noexcept {}

        friend bool operator==(const Options&, const Options&) = default;
    };

    explicit ColorVision3D(graphics::Device& device);
    ColorVision3D(graphics::Device& device, const Options& options);
    ~ColorVision3D() override;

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
