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

// Picks what the views give up from the time that the GPU takes for the frames and from the heat and the power saving of the device, so a heavy moment draws less instead of dropping frames. The steps lie on a ladder, whose first ones show least. The controller goes down the ladder after a few frames in a row over the budget, of which some came late where the app names no budget, and up one step after many in a row with room, and a step given back that did not fit waits longer before the next try, so the picture never swings between two steps. It moves only between two frames, so every view of a frame, both eyes of a headset included, draws by one step.
class QualityController3D final {
  public:
    // What the last frame drew by the values of the quality, so a step that would change nothing is passed over.
    struct Uses {
        bool clouds = false;
        bool reflectionProbes = false;
        bool localShadows = false;
        bool sunShadows = false;

        // The world of the first view, which nothing reads and which tells a new scene from the one before.
        const void* world = nullptr;
    };

    // Follows the budget of the options from the whole quality, goes on from the step of now where the options are the ones of before, or ends with none.
    void start(const std::optional<Quality3D::Adaptive>& value);

    // Hears how hot the device is and whether it saves power.
    void setHeat(platform::ThermalState state, bool saving) noexcept;

    // Hears the time of the last frame that the GPU finished, which counts once however many frames of the app it stays the last one, the seconds that a frame of the app should fit in and those that passed since the frame before.
    void addFrame(const gpu::Device::GpuFrameTime& time, double interval, double passed, const Uses& uses) noexcept;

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

    // Without a budget of the app, the GPU is too slow once the time of its frames, smoothed over about half a second, fills the interval and frames come a refresh late, two of them within a few seconds. A GPU with room to spare saves power at a lower clock, where a frame takes almost the whole interval whatever it draws and yet comes in time, and a few longer frames while its clock rises prove no load.
    static constexpr double kFullShare = 0.97;
    static constexpr double kSmoothFrames = 30.0;
    static constexpr double kLateShare = 1.25;
    static constexpr int kLateLimit = 2;
    static constexpr int kLateGap = 240;

    // The least part of the time between the slow frames that the GPU works, since frames that wait for the processor come late whatever the views draw, and the most intervals that one frame counts there, so a hitch tells little.
    static constexpr double kBusyShare = 0.8;
    static constexpr double kLongestFrame = 4.0;

    // The frames before the next try of a size that did not fit, where only the pace of the frames tells room, and their bound, which count 15 seconds and two minutes at 60 frames in a second. They double with every size that fails, until one that failed held as long, another world shows or the heat of the device changes.
    static constexpr int kRetryFrames = 900;
    static constexpr int kMostRetryFrames = 7200;

    // The share of the budget that a size which fails gives way to, so the views lose no more pixels than the pace of the frames needs.
    static constexpr double kPacedAim = 1.03;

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
    int lateFrames = 0;
    int lateGap = 0;
    double smoothSeconds = 0.0;
    double busySeconds = 0.0;
    double passedSeconds = 0.0;
    int fastFrames = 0;
    int trialFrames = 0;
    int waitFrames = kFastFrames;
    std::size_t triedFrom = 0;
    std::optional<std::size_t> failedLevel{};
    int retryFrames = kRetryFrames;
    int restFrames = 0;
    const void* world = nullptr;

    // The share of its budget that the heat of the device leaves the GPU, the level of the cool device before, and the highest level that a hot one climbs back to.
    double heatShare = 1.0;
    std::size_t coolLevel = 0;
    std::size_t ceiling = 0;

    void addScales(float from, float to);

    // Follow the budget of the app, or the pace of the frames for an app that names none.
    void followBudget(double load, const Uses& uses) noexcept;
    void followPace(double seconds, double interval, const Uses& uses) noexcept;

    // Takes the size that suits a hotter device at once, before its frames come late, and lets the views grow again as it cools.
    void followShare(double share, const Uses& uses) noexcept;
    void forgetFailures() noexcept;
    void endStreak() noexcept;
    [[nodiscard]] float getScale(std::size_t at) const noexcept;
    [[nodiscard]] double getThermalShare() const noexcept;
    [[nodiscard]] double getPowerShare() const noexcept;
    [[nodiscard]] QualityAdaptation3D::Reason getHeatReason() const noexcept;
    [[nodiscard]] static bool isUsed(const Rung& rung, const Uses& uses) noexcept;
    [[nodiscard]] std::size_t findLower(std::size_t from, double load, const Uses& uses) const noexcept;
    [[nodiscard]] std::size_t findNext(const Uses& uses) const noexcept;
    [[nodiscard]] bool hasRoom(std::size_t next, double load, const Uses& uses) const noexcept;
    void move(std::size_t value, QualityAdaptation3D::Reason cause) noexcept;
};

} // namespace haylen::graphics3d
