#pragma once

#include <cstdint>
#include <optional>

#include "haylen/gpu/Device.hpp"

namespace haylen::graphics3d {

// Picks how many pixels the views of 3D draw from the time that the GPU takes for the frames, so a heavy moment draws fewer pixels instead of dropping frames. The scale multiplies the resolution scale of the cameras. It falls at once when a few frames in a row pass the budget, and it climbs back step by step once many frames in a row show that the larger size fits, so the size of the views never swings between two steps.
class DynamicResolution3D final {
  public:
    struct Options {
        // The seconds of the GPU that a frame may take, or none for `kBudgetShare` of the time between two frames of the app.
        std::optional<float> budget{};

        // The smallest scale, from 0.25 to 1.
        float minimum = 0.5F;

        // Throws `std::invalid_argument` for a budget or a smallest scale that no frame can follow.
        void check() const;
    };

    // The part of the time between two frames that the GPU may take when the options name no budget, which leaves room for a frame that takes longer than the one before.
    static constexpr double kBudgetShare = 0.9;

    // The scales are whole counts of this step, since each new scale makes the images of the views again.
    static constexpr float kStep = 0.05F;

    // Starts to follow the budget from the scale of now, or takes new options.
    void start(const Options& value);

    // Ends with the scale at 1.
    void stop() noexcept;

    // Hears the time of the last frame that the GPU finished, which counts once however many frames of the app it stays the last one, and the seconds between two frames of the app.
    void addFrame(const gpu::Device::GpuFrameTime& time, double interval) noexcept;

    [[nodiscard]] const std::optional<Options>& getOptions() const noexcept {
        return options;
    }

    [[nodiscard]] float getScale() const noexcept {
        return scale;
    }

  private:
    // The frames after the last one heard that the app already drew when the scale changes, whose times tell of the scale before.
    static constexpr std::uint64_t kLateFrames = 4;

    // The frames in a row over the budget that lower the scale, so one slow frame changes nothing, and the frames in a row with room that raise it.
    static constexpr int kSlowFrames = 3;
    static constexpr int kFastFrames = 45;

    // The share of the budget that a new scale aims for.
    static constexpr double kAim = 0.9;

    std::optional<Options> options{};
    float scale = 1.0F;
    double leastLoad = 0.0;
    std::uint64_t heardFrame = 0;
    std::uint64_t staleFrame = 0;
    int slowFrames = 0;
    int fastFrames = 0;

    void change(float value) noexcept;
};

} // namespace haylen::graphics3d
