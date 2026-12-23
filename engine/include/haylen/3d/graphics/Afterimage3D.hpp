#pragma once

#include <memory>
#include <string>
#include <vector>

#include "haylen/3d/graphics/PostEffect3D.hpp"

namespace haylen::graphics3d {

// The afterimage of 3D views, the trail that the bright parts of a view leave as they move, such as for a dream, a hit on the head or a light in the dark. Each pixel shows the brighter of its color and of what stays of the frames before. While the person asked the system for less motion, and after a cut of the camera, views show no trail. The 3D renderer offers one with the default options under the name `afterimage`.
class Afterimage3D final : public PostEffect3D {
  public:
    // The seconds that a trail takes to fade to a tenth of its light, at any frame rate.
    struct Options {
        float persistence = 0.4F;

        // Throws `std::invalid_argument` for a persistence that is not above 0 and at most 10.
        void check() const;

        friend bool operator==(const Options&, const Options&) = default;
    };

    // Throws `std::invalid_argument` for options that `Options::check` refuses.
    explicit Afterimage3D(graphics::Device& device);
    Afterimage3D(graphics::Device& device, const Options& options);
    ~Afterimage3D() override;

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
