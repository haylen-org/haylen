#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <vector>

#include "haylen/3d/graphics/Quality3D.hpp"
#include "haylen/3d/graphics/QualityAdaptation3D.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/platform/ThermalState.hpp"

namespace haylen::graphics3d {

// Picks what the views give up from the time that the GPU takes for the frames and from the heat and the power saving of the device, so a heavy moment draws less instead of dropping frames. The steps lie on a ladder, whose first ones show least. The controller goes down the ladder after a few frames in a row over the budget and up one step after many in a row with room, and a step given back that did not fit waits longer before the next try, so the picture never swings between two steps. It moves only between two frames, so every view of a frame, both eyes of a headset included, draws by one step.
class QualityController3D final {
  public:
    // What the last frame drew by the values of the quality, so a step that would change nothing is passed over.
    struct Uses {
        bool clouds = false;
        bool reflectionProbes = false;
        bool localShadows = false;
        bool sunShadows = false;
    };

    // Follows the budget of the options from the whole quality, goes on from the step of now where the options are the ones of before, or ends with none.
    void start(const std::optional<Quality3D::Adaptive>& value);

    // Hears how hot the device is and whether it saves power.
    void setHeat(platform::ThermalState state, bool saving) noexcept;

    // Hears the time of the last frame that the GPU finished, which counts once however many frames of the app it stays the last one, and the seconds between two frames of the app.
    void addFrame(const gpu::Device::GpuFrameTime& time, double interval, const Uses& uses) noexcept;

    // Moves by the heat and the power saving alone, for a device that does not measure the time of the GPU.
    void followHeat() noexcept;

    // What the views give up, with the most faces of the reflection probes that the step leaves to a frame.
    [[nodiscard]] QualityAdaptation3D getAdaptation() const noexcept;

    [[nodiscard]] bool isRunning() const noexcept {
        return options.has_value();
    }

  private:
    // A step of the ladder, with the scale of the views for a step of the resolution.
    struct Rung {
        QualityAdaptation3D::Step step = QualityAdaptation3D::Step::Resolution;
        float scale = 1.0F;
    };

    // The part of the time between two frames that the GPU may take when the options name no budget, which leaves room for a frame that takes longer than the one before.
    static constexpr double kBudgetShare = 0.9;

    // The parts of the budget that a hot device and one that saves power keep.
    static constexpr double kSeriousShare = 0.8;
    static constexpr double kCriticalShare = 0.6;
    static constexpr double kPowerSavingShare = 0.8;

    // The scales are whole counts of this step, since each new scale makes the images of the views again, and the views keep at least the first scale until the steps of the other kinds were taken.
    static constexpr float kStep = 0.05F;
    static constexpr float kFirstScale = 0.8F;

    // The frames after the last one heard that the app already drew when the step changes, whose times tell of the step before.
    static constexpr std::uint64_t kLateFrames = 4;

    // The frames in a row over the budget that take a step, so one slow frame changes nothing, and the frames in a row with room that give one back. Their count doubles up to a bound each time that the step given back is taken again within the frames of its trial.
    static constexpr int kSlowFrames = 3;
    static constexpr int kFastFrames = 45;
    static constexpr int kMostFastFrames = 1440;
    static constexpr int kTrialFrames = 30;

    // The share of the budget that a new scale aims for, and the load under which a step of another kind, whose cost nobody knows before it draws, is given back.
    static constexpr double kAim = 0.9;
    static constexpr double kRoomyLoad = 0.7;

    std::optional<Quality3D::Adaptive> options{};
    std::vector<Rung> ladder{};
    std::size_t level = 0;
    QualityAdaptation3D::Reason reason = QualityAdaptation3D::Reason::None;
    platform::ThermalState thermal = platform::ThermalState::Unknown;
    bool powerSaving = false;
    double leastLoad = 0.0;
    std::uint64_t heardFrame = 0;
    std::uint64_t staleFrame = 0;
    int slowFrames = 0;
    int fastFrames = 0;
    int trialFrames = 0;
    int waitFrames = kFastFrames;

    void addScales(float from, float to);
    [[nodiscard]] float getScale(std::size_t at) const noexcept;
    [[nodiscard]] double getThermalShare() const noexcept;
    [[nodiscard]] double getPowerShare() const noexcept;
    [[nodiscard]] QualityAdaptation3D::Reason getHeatReason() const noexcept;
    [[nodiscard]] static bool isUsed(const Rung& rung, const Uses& uses) noexcept;
    [[nodiscard]] std::size_t findLower(double load, const Uses& uses) const noexcept;
    [[nodiscard]] std::size_t findHigher(double load, const Uses& uses) const noexcept;
    void move(std::size_t value, QualityAdaptation3D::Reason cause) noexcept;
};

} // namespace haylen::graphics3d
