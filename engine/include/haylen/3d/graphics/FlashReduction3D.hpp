#pragma once

#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/PostEffect3D.hpp"

namespace haylen::graphics3d {

// The flash reduction of 3D views, which dims light that comes up too fast over a large part of the view, such as lightning, an explosion or a strobe, for people whom flashes make sick or who may have a seizure from them. The view may darken at once, and each part of it brightens by a bounded step in every second, so light that flickers never reaches its brightness while light that stays does. It works while the person asked the system for less motion, or always when the app turns it on, such as from a setting of its own. A cut of the camera shows its light at once. The 3D renderer offers one with the default options under the name `flashReduction`.
class FlashReduction3D final : public PostEffect3D {
  public:
    // How much brighter a part of the view may become in a second, as a share of the white of the display, 0.3 by default, which keeps a light that flickers below the 3 general flashes in a second of the guidelines for accessible content, and whether the effect works while the person did not ask for less motion.
    struct Options {
        float maxRise = 0.3F;
        bool always = false;

        // Throws `std::invalid_argument` for a rise that is not a finite number above 0.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit FlashReduction3D(graphics::Device& device);
    FlashReduction3D(graphics::Device& device, const Options& options);
    ~FlashReduction3D() override;

    [[nodiscard]] const Options& getOptions() const noexcept;
    void setOptions(const Options& value);

    [[nodiscard]] Support getSupport(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Needs getNeeds(Tier3D tier, const gpu::Device::Capabilities& capabilities) const override;
    [[nodiscard]] Stage getStage() const noexcept override;
    void checkSettings(const PostSettings3D& settings) const override;
    Result render(const Frame& frame) override;
    [[nodiscard]] std::vector<std::string> getTileChanges(int reach, const PostSettings3D& settings) const override;

  private:
    struct State;
    std::unique_ptr<State> state;
};

} // namespace haylen::graphics3d
